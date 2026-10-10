# MySQL 运维：日志、复制、分库分表与读写分离

本文对应课程运维篇 P153–P195，面向 Linux/WSL 上的 MySQL 8.x 与 C++ MySQL
C API 项目。主线是：用日志定位问题，用复制提高可用性和读能力，有明确容量
证据后再考虑分片，最后在定义一致性边界后实施读写分离。

> 示例中的主机名、账号和路径都要按实验环境替换。不要把真实密码写入 SQL、
> C++ 源码、配置仓库或 shell 历史。生产变更前先备份，并在隔离环境演练。

## 0. 实验拓扑与检查基线

最小实验准备两台 MySQL 8.x 实例；必须使用不同的数据目录、端口和
`server_id`。

| 角色 | 示例地址 | 端口 | `server_id` | 用途 |
| --- | --- | --- | --- | --- |
| source | `mysql-source` | 3306 | 101 | 接收写入并产生 binlog |
| replica | `mysql-replica` | 3306 | 102 | 拉取并重放事务，承担读请求 |

```sql
SELECT VERSION();
SHOW VARIABLES WHERE Variable_name IN
  ('server_id', 'log_bin', 'binlog_format', 'gtid_mode',
   'enforce_gtid_consistency', 'read_only', 'super_read_only');
```

Ubuntu/WSL 的配置文件通常位于 `/etc/mysql/mysql.conf.d/mysqld.cnf`；实际加载
路径以 `mysqld --verbose --help` 输出为准。修改静态参数后执行：

```bash
sudo systemctl restart mysql
sudo systemctl status mysql --no-pager
```

WSL 未启用 systemd 时使用 `sudo service mysql restart`。每次实验至少保留
配置副本、时间、变更命令、验证 SQL 和恢复步骤。复制和分片不能替代备份。

## 1. MySQL 日志

### 1.1 四类常用日志

| 日志 | 主要内容 | 典型用途 | 使用边界 |
| --- | --- | --- | --- |
| 错误日志 | 启停、崩溃、权限和复制错误 | 服务异常、复制失败 | 首先查看，但不是审计日志 |
| 二进制日志 | 改变数据的事件 | 复制、按时间点恢复 | 需配合基础备份 |
| 通用查询日志 | 连接及收到的语句 | 短时复现客户端行为 | 开销和敏感信息风险高 |
| 慢查询日志 | 超过阈值的语句 | 找慢 SQL | 需结合锁、连接池和主机负载 |

```sql
SHOW VARIABLES LIKE 'log_error';
SHOW VARIABLES LIKE 'log_bin';
SHOW VARIABLES LIKE 'general_log%';
SHOW VARIABLES LIKE 'slow_query_log%';
SHOW VARIABLES LIKE 'long_query_time';
SHOW VARIABLES LIKE 'log_output';
```

### 1.2 错误日志

```bash
sudo journalctl -u mysql --since '30 minutes ago' --no-pager
sudo tail -n 200 /var/log/mysql/error.log
```

先检查磁盘空间、inode、文件权限，再找失败前第一条 `ERROR`，并检查端口冲突、
配置拼写、证书和 InnoDB 恢复信息。复制故障同时查看
`SHOW REPLICA STATUS\G`。不要直接删除正在使用的日志；使用发行版的日志轮转。

### 1.3 二进制日志

```ini
[mysqld]
server-id=101
log-bin=mysql-bin
binlog-format=ROW
binlog-expire-logs-seconds=604800
sync-binlog=1
innodb-flush-log-at-trx-commit=1
```

`ROW` 的复制结果更可预测；两个值都为 `1` 偏向持久性，但写开销更高，应按
RPO 和压测结果选择。

```sql
SHOW BINARY LOGS;
SHOW MASTER STATUS;
```

```bash
mysqlbinlog --base64-output=DECODE-ROWS -vv /var/lib/mysql/mysql-bin.000001
```

清理必须使用 MySQL 命令，不能直接 `rm`：

```sql
PURGE BINARY LOGS BEFORE (NOW() - INTERVAL 7 DAY);
```

执行前确认所有副本已读取目标日志，且恢复链不再依赖它。按时间点恢复是“恢复
全量备份，再重放 binlog”；仅有 binlog 不能还原完整数据库。

### 1.4 通用查询日志

只在短时诊断窗口打开，复现后立即关闭：

```sql
SET GLOBAL log_output = 'FILE';
SET GLOBAL general_log = ON;
-- 复现问题
SET GLOBAL general_log = OFF;
```

日志可能包含个人数据或遗留系统传来的明文凭据。长期审计应使用专门审计能力。

### 1.5 慢查询日志

```sql
SET GLOBAL slow_query_log = ON;
SET GLOBAL long_query_time = 1.0;
SET GLOBAL log_queries_not_using_indexes = OFF;
```

```bash
sudo mysqldumpslow -s at -t 20 /var/log/mysql/mysql-slow.log
```

`log_queries_not_using_indexes` 可能产生大量噪声。得到样本后使用 `EXPLAIN`；
`EXPLAIN ANALYZE` 会真正执行查询，只在安全环境使用。还要检查锁等待、连接池
等待和主机 I/O，不能只凭耗时添加索引。

### 1.6 C++ 日志关联

C++ 应用至少记录操作名、耗时、错误码、SQLSTATE、受影响行数和请求 ID；不记录
密码、完整连接串或未脱敏参数。指标应区分等待连接、网络往返和服务器执行。

## 2. 主从复制

MySQL 8 文档使用 source/replica（源/副本）。旧课程的 master/slave 分别对应
source/replica；新环境优先使用 `CHANGE REPLICATION SOURCE TO`、
`START REPLICA` 和 `SHOW REPLICA STATUS`。

### 2.1 原理与能力边界

1. source 提交事务并写入 binlog。
2. replica 接收线程拉取事件并写入 relay log。
3. replica 应用线程重放 relay log，更新本地数据。

异步复制通常在 source 提交后才传播，所以“写成功”不代表 replica 已经可见。
复制不会自动完成故障判定、流量切换、旧 source 隔离或数据冲突修复。

### 2.2 使用 GTID 配置 source

```ini
[mysqld]
server-id=101
log-bin=mysql-bin
binlog-format=ROW
gtid-mode=ON
enforce-gtid-consistency=ON
sync-binlog=1
innodb-flush-log-at-trx-commit=1
```

重启后创建专用复制账户。收窄允许网段，并通过安全渠道设置密码：

```sql
CREATE USER 'repl'@'10.0.0.%' IDENTIFIED BY '<从安全渠道设置的密码>';
GRANT REPLICATION SLAVE ON *.* TO 'repl'@'10.0.0.%';
```

网络层仅允许 replica 访问 source 的 MySQL 端口。跨不可信网络要验证 TLS。

### 2.3 初始化 replica

新的 replica 必须先获得与 source 一致的快照，再追增量；不能把空实例直接接到
已有数据的 source。可用经验证的物理备份、MySQL Clone，或小型实验库的逻辑
备份。恢复后配置：

```ini
[mysqld]
server-id=102
relay-log=relay-bin
gtid-mode=ON
enforce-gtid-consistency=ON
read-only=ON
super-read-only=ON
skip-replica-start=ON
```

重启并确认 `server_id` 唯一。在 replica 上配置连接；不要保存真实密码：

```sql
CHANGE REPLICATION SOURCE TO
  SOURCE_HOST = 'mysql-source',
  SOURCE_PORT = 3306,
  SOURCE_USER = 'repl',
  SOURCE_PASSWORD = '<从安全渠道输入>',
  SOURCE_AUTO_POSITION = 1,
  SOURCE_SSL = 1;

START REPLICA;
SHOW REPLICA STATUS\G
```

实验环境没有 TLS 时可暂时调整 `SOURCE_SSL`，但这不是生产基线。已有复制通道
改变自动定位等关键选项前要先 `STOP REPLICA`。

### 2.4 验证复制

`SHOW REPLICA STATUS\G` 至少检查：

- `Replica_IO_Running` 与 `Replica_SQL_Running` 都为 `Yes`；
- `Last_IO_Error`、`Last_SQL_Error` 为空；
- `Auto_Position` 为 `1`；
- `Seconds_Behind_Source` 只能作参考，不能独自证明“没有延迟”。

```sql
-- 在 source
CREATE DATABASE IF NOT EXISTS ops_lab;
CREATE TABLE IF NOT EXISTS ops_lab.replication_probe (
  id BIGINT PRIMARY KEY,
  created_at TIMESTAMP(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6)
);
INSERT INTO ops_lab.replication_probe(id) VALUES (1001);

-- 在 replica
SELECT * FROM ops_lab.replication_probe WHERE id = 1001;
```

应用层可写入带时间戳的心跳行，测量业务表的实际可见延迟。

### 2.5 故障与恢复原则

| 现象 | 先查什么 | 正确方向 |
| --- | --- | --- |
| 接收线程停止 | 网络、DNS、账号、TLS、source binlog | 修复连接条件 |
| 应用线程停止 | `Last_SQL_Error`、表结构、重复键 | 找数据分叉原因 |
| 延迟持续增长 | 慢 SQL、大事务、磁盘、并行应用 | 消除瓶颈或重建副本 |
| relay log 暴涨 | 应用线程、长事务、清理策略 | 恢复应用，不手删日志 |
| source 故障 | 最完整副本、GTID、旧 source 状态 | 隔离旧 source 后再提升 |

不要把跳过事务当作默认修复，否则可能造成静默不一致。应急跳过需记录事务、业务
影响、审批和后续数据校验。

### 2.6 切换与回切

计划内切换：停止写入，等待候选 replica 追平，记录 GTID，隔离旧 source，提升
新 source，切换写连接并验证，再把旧 source 以新快照重新加入。非计划故障还要
依据 RPO 判断能否接受未复制事务丢失。

自动切换必须防止脑裂：同一时刻只能有一个可写 source，并需要仲裁、隔离
（fencing）、拓扑元数据和可回滚路由。仅配置复制不等于高可用。

## 3. 分库分表与 MyCat

### 3.1 何时拆分

先用慢查询治理、索引、归档、分区表、硬件与读副本解决问题。只有单实例容量、
写吞吐、维护窗口或故障域已有测量证据成为瓶颈，才进入分片设计。分片会增加
跨分片 JOIN、排序、分页、聚合、事务、一致性、扩容和故障处理成本。

| 方式 | 含义 | 适合场景 | 主要风险 |
| --- | --- | --- | --- |
| 垂直分库 | 按业务域拆库 | 用户、订单、库存边界清晰 | 跨库事务与 JOIN |
| 垂直分表 | 宽表低频大字段拆出 | 热行过宽、冷热字段明显 | 读取要二次查询 |
| 水平分表 | 同结构数据按键分散 | 单表行数/写入量过大 | 路由、扩容、热点 |
| 水平分库 | 水平分片分布到多实例 | 单机容量或写能力到顶 | 运维复杂度最高 |

### 3.2 MyCat 位置与版本边界

MyCat 位于应用和后端 MySQL 之间，对 C++ 暴露 MySQL 协议入口，再按逻辑库、
逻辑表和分片规则路由到数据节点。课程中的 MyCat 1.x 与 MyCat 2 配置模型不同；
安装前必须锁定版本并阅读对应文档，不能把 `schema.xml`、`rule.xml` 等 1.x
示例直接套到 MyCat 2。

生产部署前检查 Java/MyCat/MySQL 兼容矩阵和发行包校验值；使用独立账户和最小
权限；管理端口不暴露到业务网络；连接池上限符合所有代理与后端节点的总连接
预算；配置有版本控制、灰度验证和回滚副本，但不包含密码。

### 3.3 核心概念与路由

无论版本如何命名，都要能回答：

- 应用连接哪个逻辑库/逻辑表？
- 分片键是什么，SQL 是否携带它？
- 规则把该键映射到哪个后端节点？
- 没有分片键、跨分片或规则计算失败时会发生什么？

若 `orders` 按 `user_id` 取模，`WHERE user_id = ?` 可准确路由；只按
`order_id` 查询可能广播所有分片。分片键会进入表结构、API、消息和归档流程，
后改成本很高。

### 3.4 分片算法

| 算法 | 优点 | 风险/用途 |
| --- | --- | --- |
| 范围 | 易理解、范围查询友好 | 新区间热点，扩容需迁移 |
| 取模 | 分布通常均匀 | 改变节点数会大范围重映射 |
| 一致性 Hash | 增减节点迁移较少 | 虚拟节点和倾斜需验证 |
| 枚举 | 地区/租户路由可控 | 未知值和表项维护 |
| 应用指定 | 利用业务上下文 | 应用与规则强耦合 |
| 固定 Hash | 可控制扩容影响 | 配置复杂，需按实现验证 |
| 字符串 Hash | 适合复合业务编号 | 截取错误会严重倾斜 |
| 按天/自然月 | 时间查询和归档直观 | 当前热点、跨周期查询 |

上线前用生产分布的脱敏样本离线计算每节点行数、字节数、QPS 和最大租户占比，
并覆盖边界日期、负数、空值、非法枚举值和字符编码。

### 3.5 实施步骤

1. 明确源表、目标表、主键/分片键、唯一约束和跨库依赖。
2. 建目标结构，校验字符集、排序规则、时区和 `sql_mode`。
3. 全量迁移，记录校验和、行数和高水位。
4. 用 binlog/变更数据捕获追增量，处理幂等与顺序。
5. 灰度双读比对；若双写，定义失败补偿和唯一写入权。
6. 小流量切读，再切写，监控错误率、延迟和数据差异。
7. 保留回滚窗口，旧数据只读保留到审计和备份要求满足。

全局 ID 不能依赖每个分片各自从 1 自增。可使用经容量设计的集中号段、时间
有序分布式 ID 或含分片信息的 ID，同时评估碰撞、时钟回拨和索引局部性。

### 3.6 SQL、事务与监控

用真实 SQL 清单验证 MyCat 版本对跨分片 JOIN、子查询、聚合、`ORDER BY`、深
分页、存储过程、触发器、临时表、Prepared Statement 和多语句的支持。优先把
事务限制在单分片；跨分片流程显式设计幂等、状态机、重试和补偿。

至少监控前后端连接池、获取连接等待、各节点 QPS/错误率/P99、广播与跨分片
SQL、JVM 堆与 GC、后端复制延迟和分片热点。MyCat 管理命令随版本变化，应使用
所选版本的管理端说明。

## 4. 读写分离

### 4.1 一主一从路由规则

所有写入、事务、锁定读和要求“读己之写”的查询走 source；只有允许短暂陈旧的
只读查询才走 replica。

| 操作 | 默认路由 | 原因 |
| --- | --- | --- |
| `INSERT/UPDATE/DELETE/DDL` | source | replica 通常只读 |
| 显式事务中的全部 SQL | source | 避免跨连接破坏事务 |
| `SELECT ... FOR UPDATE` | source | 需在权威数据上加锁 |
| 修改后立即读取 | source | 需要 read-after-write |
| 报表、列表、搜索 | replica | 可在业务范围内容忍延迟 |

复制延迟不能靠固定 `sleep` 解决。可以在写后一段会话窗口粘到 source；让关键
查询始终走 source；记录提交 GTID 并等待 replica；或向用户展示“同步中”。选择
必须写入接口的一致性契约。

### 4.2 C++ 双连接示例

以下示例显式区分读写连接。它演示路由边界，不是完整连接池；生产代码还要加入
超时、TLS、Prepared Statement、重连策略和指标。密码只从环境变量读取。

```cpp
#include <mysql/mysql.h>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

class Connection {
public:
    Connection(const char* host, const char* user, const char* password) {
        handle_ = mysql_init(nullptr);
        if (!handle_) throw std::runtime_error("mysql_init failed");
        unsigned int timeout = 3;
        mysql_options(handle_, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
        if (!mysql_real_connect(handle_, host, user, password, "mysql_learning",
                                3306, nullptr, 0)) {
            std::string message = mysql_error(handle_);
            mysql_close(handle_);
            handle_ = nullptr;
            throw std::runtime_error(message);
        }
    }
    ~Connection() { if (handle_) mysql_close(handle_); }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    MYSQL* get() const { return handle_; }
private:
    MYSQL* handle_{};
};

const char* required_env(const char* name) {
    const char* value = std::getenv(name);
    if (!value || !*value) throw std::runtime_error(std::string("missing ") + name);
    return value;
}

void run(MYSQL* db, const char* sql) {
    if (mysql_query(db, sql) != 0) throw std::runtime_error(mysql_error(db));
    MYSQL_RES* result = mysql_store_result(db);
    if (result) {
        mysql_free_result(result);
    } else if (mysql_field_count(db) != 0) {
        throw std::runtime_error(mysql_error(db));
    }
}

int main() {
    try {
        const char* user = required_env("MYSQL_USER");
        const char* password = required_env("MYSQL_PASSWORD");
        Connection writer(required_env("MYSQL_WRITE_HOST"), user, password);
        Connection reader(required_env("MYSQL_READ_HOST"), user, password);

        run(writer.get(),
            "INSERT INTO users(username, email, status) "
            "VALUES('ops_probe', 'ops_probe@example.com', 1)");
        run(writer.get(), "SELECT LAST_INSERT_ID()"); // 读己之写
        run(reader.get(), "SELECT id, username FROM users ORDER BY id DESC LIMIT 10");
    } catch (const std::exception& e) {
        std::cerr << "database error: " << e.what() << '\n';
        return 1;
    }
}
```

```bash
g++ -std=c++17 -Wall -Wextra -pedantic read_write_demo.cpp \
    -o /tmp/read_write_demo $(mysql_config --cflags --libs)
```

真实业务值必须用 Prepared Statement 绑定，不能拼接 SQL。读池和写池分别设置
容量；事务对象只能持有 writer 连接，不能在事务中途按 SQL 类型重新路由。

### 4.3 代理读写分离

代理能隐藏多个地址并集中健康检查，但应用仍要理解一致性。接入时验证：写语句、
事务和锁定读是否始终到 source；replica 延迟或故障时是回退、拒绝还是继续读旧
数据；会话状态、临时表、用户变量和 Prepared Statement 是否因后端切换失效；
代理自身的高可用、超时和故障摘除是否可观测。

### 4.4 双主双从

双主双从更适合“一个 source 写入、另一个候选 source 待命”，不应无约束双写。
若确需双写，必须解决行冲突、自增键冲突、循环复制、DDL 顺序、唯一约束和脑裂；
不同自增步长不能解决业务冲突。

每个实例要有唯一 `server_id`，候选 source 要写自身 binlog，并明确复制通道和
切换方向。验收覆盖 replica 故障、当前/候选 source 故障、代理故障、网络分区、
延迟扩大和旧 source 恢复后的隔离。

## 5. 生产运维清单

### 5.1 上线前

- 验证全量备份、binlog 连续性和实际恢复时间（RTO）。
- source/replica 时间同步，实例 ID、主机名和监控标签唯一。
- C++ 配置来自环境或密钥服务，并启用最小权限和 TLS。
- 写入、事务、读己之写、陈旧读取的路由契约有自动化测试。
- 复制延迟、线程停止、磁盘、连接数、错误率和 P99 有告警。
- 变更、切换、回切和重新提供 replica 都有演练记录。

### 5.2 日常巡检

```sql
SHOW REPLICA STATUS\G
SHOW BINARY LOGS;
SHOW GLOBAL STATUS LIKE 'Threads_connected';
SHOW GLOBAL STATUS LIKE 'Aborted_connects';
SELECT * FROM sys.schema_table_lock_waits;
SELECT * FROM sys.innodb_lock_waits;
```

检查备份的“恢复验证”而不只是任务退出码。容量趋势要覆盖数据库、binlog、relay
log、慢日志、代理日志和备份空间。

### 5.3 事故处理

1. 先保护数据并限制影响，必要时停止写入或隔离故障节点。
2. 记录时间线、拓扑、GTID、错误日志和监控快照。
3. 使用演练过的恢复/切换步骤，不在事故中临时发明拓扑。
4. 端到端验证写入、读取、复制和关键业务不变量。
5. 恢复后再做根因分析，补监控、测试和运行手册。

## 6. 学习顺序与课程对应

| 本文章节 | 课程范围 | 验收产物 |
| --- | --- | --- |
| 1. MySQL 日志 | P153–P157 | 定位四类日志并分析慢 SQL 样本 |
| 2. 主从复制 | P158–P162 | GTID 一主一从、状态与复制验证 |
| 3. 分库分表与 MyCat | P163–P187 | 分片设计、路由测试和监控清单 |
| 4. 读写分离 | P188–P195 | 路由契约、C++ 双连接实验、故障演练 |

先在两个临时实例完成日志和复制，再用可丢弃数据验证读写分离。分库分表最后学习，
因为它依赖建模、容量评估、复制、迁移、监控和故障处理能力。

## 参考资料

- [MySQL 8.4 Reference Manual: MySQL Server Logs](https://dev.mysql.com/doc/refman/8.4/en/server-logs.html)
- [MySQL 8.4 Reference Manual: Setting Up Replication Using GTIDs](https://dev.mysql.com/doc/refman/8.4/en/replication-gtids-howto.html)
- [MySQL 8.4 Reference Manual: CHANGE REPLICATION SOURCE TO](https://dev.mysql.com/doc/refman/8.4/en/change-replication-source-to.html)
- [MySQL 8.4 Reference Manual: Replication Source Configuration](https://dev.mysql.com/doc/refman/8.4/en/replication-howto-masterbaseconfig.html)
- [MyCat 官方文档站](https://www.mycat.org.cn/)
