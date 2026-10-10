# MySQL 进阶：Linux、InnoDB 与 C++ 后端实践

本文以[黑马程序员 MySQL 课程大纲](../reference/heima-mysql-course-outline.md)的
进阶篇为基准，补充 Linux/WSL 下 C++ 后端实际需要的客户端编程、资源管理、
并发、故障恢复、测试与安全内容。

示例默认使用 MySQL 8.x、C++17 和 MySQL C API。密码只通过
`MYSQL_PASSWORD` 或本地忽略的配置提供，不写入源码。

## 0. 进阶所需基础回顾

本章只放后续章节直接依赖的基础内容，使进阶篇可以独立阅读。完整 SQL 用法见
[MySQL 简单用法](../fundamentals/mysql-basic-usage.md)。

### 0.1 从 C++ 到 InnoDB 的路径

```text
C++ 业务代码
→ MySQL 客户端库
→ TCP 或 Unix Socket
→ MySQL 连接层
→ 解析器、优化器和执行器
→ InnoDB
→ Buffer Pool、日志和数据文件
```

排查性能时应先区分连接等待、SQL 执行、锁等待和磁盘访问，不能只凭接口慢就
认定 SQL 语法有问题。

### 0.2 事务、隔离级别与并发问题

事务具有 ACID：原子性、一致性、隔离性和持久性。

```sql
START TRANSACTION;
UPDATE accounts SET balance = balance - 100 WHERE id = 1;
UPDATE accounts SET balance = balance + 100 WHERE id = 2;
COMMIT;
```

任一步失败都应 `ROLLBACK`。DDL 可能隐式提交，不应假设所有语句都能回滚。

| 隔离级别 | 脏读 | 不可重复读 | 幻读 |
| --- | --- | --- | --- |
| `READ UNCOMMITTED` | 可能 | 可能 | 可能 |
| `READ COMMITTED` | 避免 | 可能 | 可能 |
| `REPEATABLE READ` | 避免 | 避免 | 标准定义中可能 |
| `SERIALIZABLE` | 避免 | 避免 | 避免 |

InnoDB 默认使用 `REPEATABLE READ`。具体行为还取决于快照读、当前读、索引和
锁范围；这些内容在第 7、8 章展开。

### 0.3 MySQL C API 生命周期

```text
mysql_init
→ mysql_real_connect
→ mysql_query 或 MYSQL_STMT
→ 获取并读取结果
→ 释放结果
→ mysql_close
```

每个成功取得的资源都必须有明确且唯一的释放责任。第 11 章使用 RAII 固化该
规则。

### 0.4 进入进阶篇前的检查

开始后续实验前，应能独立完成：

```bash
sudo service mysql status
mysql -u learner -p mysql_learning
```

```sql
SELECT VERSION(), CURRENT_USER(), DATABASE();
SHOW TABLES;
SHOW CREATE TABLE users;
```

实验最好准备 `users`、`accounts` 和 `orders` 三张小表，并至少插入数百条分布
不同的数据。索引、优化器和锁的行为与数据分布有关，只有几行数据时，优化器
选择全表扫描并不一定是错误。

需要同时打开两个 MySQL 会话，后续用它们分别表示事务 A 和事务 B。每次锁实验
结束后都执行：

```sql
ROLLBACK;
SET autocommit = 1;
```

避免未结束事务持续占锁，影响后续现象。

## 1. MySQL 体系结构与存储引擎

MySQL 可分为客户端与连接层、Server 层、存储引擎接口和存储引擎。Server 层
负责解析、优化和执行，InnoDB 负责索引、数据页、事务、锁与恢复。

```sql
SELECT VERSION();
SHOW ENGINES;
SHOW TABLE STATUS FROM mysql_learning;
SHOW VARIABLES LIKE 'datadir';
SHOW FULL PROCESSLIST;
```

| 引擎 | 事务 | 锁粒度 | 适用范围 |
| --- | --- | --- | --- |
| InnoDB | 支持 | 行锁为主 | 默认业务表 |
| MyISAM | 不支持 | 表锁 | 了解旧系统，不建议新事务业务使用 |
| Memory | 不支持 | 表锁 | 可丢失的临时数据 |

业务表默认选择 InnoDB。Ubuntu/WSL 中使用以下命令确认服务和开发库：

```bash
sudo service mysql status
mysql --version
mysql_config --cflags --libs
```

配置文件和日志位置应通过服务器变量确认，不要直接编辑 InnoDB 数据文件。

### 1.1 一条 SQL 如何执行

以 `SELECT * FROM users WHERE id = 1` 为例：

1. 连接层完成认证并找到对应会话；
2. 解析器检查语法并构造语法树；
3. 预处理阶段解析表、字段和权限；
4. 优化器比较访问路径并选择索引与连接顺序；
5. 执行器通过存储引擎接口读取记录；
6. InnoDB 从 Buffer Pool 或磁盘取得数据页；
7. Server 层将结果按客户端协议返回。

Prepared Statement 只表示 SQL 模板和数据分离，不能保证永远复用同一个最佳执行
计划。表结构和统计信息变化后仍要重新观察执行计划。

### 1.2 会话变量与全局变量

```sql
SHOW SESSION VARIABLES LIKE 'transaction_isolation';
SHOW GLOBAL VARIABLES LIKE 'max_connections';
SELECT @@session.autocommit, @@global.max_connections;
```

会话变量只影响当前连接；全局变量通常影响之后建立的连接。修改全局变量需要
管理权限，而且重启后是否保留取决于设置方式和配置文件，学习环境也不要随意
照搬生产参数。

### 1.3 存储引擎选择原则

选择引擎时逐项确认：

- 是否需要事务和崩溃恢复；
- 并发写入时是否需要行级并发控制；
- 是否依赖外键；
- 数据是否允许服务重启后消失；
- 备份、复制和监控工具是否支持该引擎。

修改引擎会重建表，不能当作无成本元数据操作：

```sql
ALTER TABLE example_table ENGINE = InnoDB;
```

在大表上执行前必须评估磁盘空间、锁和执行时间。

## 2. 索引原理与使用

InnoDB 使用 B+Tree 组织常规索引。聚簇索引叶子节点保存完整行，二级索引叶子
节点保存索引列和主键值。通过二级索引取得非索引列时需要回表。

```sql
CREATE INDEX idx_users_status_name ON users(status, username);

SELECT username
FROM users
WHERE status = 1
ORDER BY username;
```

查询只需要索引中的列时可能形成覆盖索引。联合索引遵循键的排序顺序：

```sql
CREATE INDEX idx_users_status_created_id
ON users(status, created_at, id);
```

常见索引收益下降场景：

- 对索引列做函数、计算或隐式类型转换；
- `LIKE '%word'` 使用前导通配符；
- 联合索引跳过左侧列；
- 查询返回表中大部分数据；
- 排序或分组顺序与索引不匹配。

还应掌握前缀索引、单列与联合索引、覆盖索引、回表和 SQL Hint。Hint 只用于
经过验证的特殊情况，不能代替索引设计和执行计划检查。

### 2.1 为什么使用 B+Tree

数据库索引需要减少磁盘页访问，并支持范围查询。B+Tree 具有以下特点：

- 分支数量多，树高通常较低；
- 非叶子节点主要保存导航键，可容纳更多分支；
- 叶子节点按键排序并形成链表，便于范围扫描；
- 从根到叶的访问路径稳定。

Hash 索引适合等值定位，但不自然支持范围、前缀顺序和排序，因此不能替代
InnoDB 的常规 B+Tree 索引。

#### 2.1.1 B-Tree 与 B+Tree

| 对比项 | B-Tree | B+Tree |
| --- | --- | --- |
| 数据位置 | 内部节点和叶子节点都可保存记录 | 内部节点主要保存导航键，记录集中在叶子节点 |
| 范围扫描 | 需要在树中多次跳转 | 叶子节点有序连接，适合连续扫描 |
| 扇出和树高 | 内部节点携带数据时扇出较小 | 内部节点更紧凑，通常能保持更低树高 |
| MySQL 场景 | 用于理解通用树结构 | InnoDB 常规索引的核心结构 |

“B+Tree 一定只有固定层数”并不成立，树高取决于页大小、键宽度和数据量。分析
索引时应关注真实页访问、扫描行数与数据分布，而不是只背树高估算。

### 2.2 查看索引定义

```sql
SHOW INDEX FROM users;

SELECT index_name, seq_in_index, column_name, cardinality
FROM information_schema.statistics
WHERE table_schema = 'mysql_learning'
  AND table_name = 'users'
ORDER BY index_name, seq_in_index;
```

`Cardinality` 是不同值数量的估算，不保证精确。统计信息过旧可能让优化器误判
成本，可在确认需要时使用：

```sql
ANALYZE TABLE users;
```

### 2.3 联合索引的范围边界

对索引 `(status, created_at, id)`：

```sql
-- 可先按 status 定位，再按 created_at 做范围扫描
SELECT id FROM users
WHERE status = 1 AND created_at >= '2026-01-01';

-- 跳过 status，通常不能使用该索引完成有效定位
SELECT id FROM users
WHERE created_at >= '2026-01-01';
```

出现范围条件后，右侧列是否还能参与过滤、排序或索引下推，要以 MySQL 版本和
执行计划为准，不能简单理解为“后面的列完全无效”。

### 2.4 索引设计练习

为下面查询设计索引并用 `EXPLAIN` 验证：

```sql
SELECT id, created_at
FROM orders
WHERE user_id = 42 AND status = 'paid'
ORDER BY created_at DESC
LIMIT 20;
```

候选索引应从等值条件、排序和返回列综合考虑。创建前记录基线，创建后比较扫描
行数和耗时，最后再决定是否保留；不要只因为 `possible_keys` 出现了索引就认为
优化完成。

### 2.5 执行频次、慢查询与会话分析

先判断主要压力来自读还是写：

```sql
SHOW GLOBAL STATUS LIKE 'Com_select';
SHOW GLOBAL STATUS LIKE 'Com_insert';
SHOW GLOBAL STATUS LIKE 'Com_update';
SHOW GLOBAL STATUS LIKE 'Com_delete';
```

这些是实例启动以来的累计值。排查某个时间窗口时应记录开始值和结束值再计算
差值，不能把累计值直接当作每秒请求量。

慢查询日志相关配置先只读检查：

```sql
SHOW VARIABLES LIKE 'slow_query_log';
SHOW VARIABLES LIKE 'long_query_time';
SHOW VARIABLES LIKE 'slow_query_log_file';
SHOW VARIABLES LIKE 'log_queries_not_using_indexes';
```

生产环境开启或调整日志前要评估磁盘、日志轮转和敏感参数风险。没有使用索引的
查询不一定慢，使用索引的查询也不一定快，因此不能只依赖
`log_queries_not_using_indexes`。

课程中的旧式会话分析方法如下：

```sql
SET SESSION profiling = 1;
SELECT id, username FROM users WHERE status = 1;
SHOW PROFILES;
SHOW PROFILE CPU, BLOCK IO FOR QUERY 1;
```

`SHOW PROFILE` 和 `SHOW PROFILES` 已弃用，只用于理解旧课程和维护旧环境。MySQL
8 新项目优先使用 `EXPLAIN ANALYZE`、Performance Schema 和 `sys`：

```sql
SELECT query, exec_count, total_latency, avg_latency, rows_examined
FROM sys.statement_analysis
ORDER BY total_latency DESC
LIMIT 10;
```

### 2.6 验证索引效率和常见失效场景

为优化前后的同一 SQL 保存执行计划，并至少比较 `key`、`key_len`、`rows`、
`filtered` 和 `Extra`：

```sql
EXPLAIN SELECT id, username FROM users WHERE status = 1;
ANALYZE TABLE users;
EXPLAIN ANALYZE SELECT id, username FROM users WHERE status = 1;
```

`ANALYZE TABLE` 会更新统计信息，`EXPLAIN ANALYZE` 会实际执行查询；二者都应在
可控环境评估后使用。

常见问题应通过执行计划验证：

```sql
-- 对索引列计算，通常不能直接按原索引键定位
EXPLAIN SELECT * FROM users WHERE YEAR(created_at) = 2026;

-- 改成范围条件
EXPLAIN SELECT * FROM users
WHERE created_at >= '2026-01-01' AND created_at < '2027-01-01';

-- 前导通配符通常不能使用 B+Tree 前缀定位
EXPLAIN SELECT * FROM users WHERE username LIKE '%ming';

-- 前缀固定时可能使用索引范围
EXPLAIN SELECT * FROM users WHERE username LIKE 'ming%';
```

还要检查以下情况：

- 字符串列与数字常量比较可能触发隐式转换，应让参数类型与列类型一致；
- 联合索引跳过最左列时，通常不能按该索引完成有效定位；
- 范围条件后的列能否继续参与索引过滤，要看执行计划，不能简单断言全部失效；
- `OR` 可能选择 Index Merge，也可能全表扫描，应分别检查两侧条件和整体计划；
- `IS NULL`、`IS NOT NULL`、`IN` 和 `NOT IN` 并非天然不能使用索引，选择性和
  `NULL` 语义会影响优化器决策；
- 返回大部分数据时，全表扫描可能比二级索引加大量回表更便宜。

### 2.7 覆盖索引、前缀索引和索引选择

二级索引叶子节点保存索引列和主键。查询所需列全部来自索引时，可以避免回表：

```sql
CREATE INDEX idx_users_status_name_id ON users(status, username, id);

EXPLAIN SELECT id, username
FROM users
WHERE status = 1
ORDER BY username;
```

执行计划中的 `Using index` 通常表示覆盖索引，但仍要检查扫描行数。不要为了覆盖
`SELECT *` 而创建包含所有列的超宽索引。

长字符串可以评估前缀索引：

```sql
SELECT
    COUNT(DISTINCT LEFT(email, 8)) / COUNT(*) AS selectivity_8,
    COUNT(DISTINCT LEFT(email, 16)) / COUNT(*) AS selectivity_16,
    COUNT(DISTINCT email) / COUNT(*) AS selectivity_full
FROM users;

CREATE INDEX idx_users_email_prefix ON users(email(16));
```

前缀索引节省空间，但不能完整覆盖原字符串，也可能降低选择性。长度应根据真实
数据测量，而不是固定照抄。

对同时出现的条件优先设计能够服务完整访问路径的联合索引：

```sql
CREATE INDEX idx_users_status_created_id
ON users(status, created_at, id);
```

多个单列索引不等同于一个联合索引。添加联合索引后还要检查是否出现冗余前缀
索引，例如 `(status)` 可能已被 `(status, created_at, id)` 覆盖；删除前仍须核对
其他查询、唯一约束和写入成本。

只有在优化器持续选错且已完成数据分布验证时才考虑 Hint：

```sql
SELECT id FROM users USE INDEX (idx_users_status_created_id)
WHERE status = 1;

SELECT id FROM users FORCE INDEX (idx_users_status_created_id)
WHERE status = 1;

SELECT id FROM users IGNORE INDEX (idx_users_status_created_id)
WHERE status = 1;
```

Hint 会把当前数据分布和索引名称写进 SQL，数据或版本变化后可能变差。上线前后
都要比较无 Hint 的计划，并把 Hint 当作最后手段。

## 3. 执行计划、慢查询与 SQL 优化

```sql
SHOW GLOBAL STATUS LIKE 'Com_select';
SHOW VARIABLES LIKE 'slow_query_log';
SHOW VARIABLES LIKE 'long_query_time';

EXPLAIN
SELECT id, username
FROM users
WHERE status = 1
ORDER BY id
LIMIT 20;
```

重点查看 `type`、`key`、`rows`、`filtered` 和 `Extra`。`EXPLAIN ANALYZE`
会实际执行查询，只能用于安全、可控的语句。

优化主题包括：

- 多值批量插入和受控批量事务；
- 主键设计，避免无意义的宽主键和随机写放大；
- `ORDER BY`、`GROUP BY` 与索引顺序；
- `COUNT(*)` 与 `COUNT(column)` 的语义区别；
- 通过索引缩小 `UPDATE` 的扫描和锁范围；
- 避免 N+1 查询，使用批量查询。

深分页会扫描并丢弃大量记录：

```sql
SELECT id, username FROM users ORDER BY id LIMIT 100000, 20;
```

连续翻页优先使用游标分页：

```sql
SELECT id, username
FROM users
WHERE id > ?
ORDER BY id
LIMIT ?;
```

非唯一排序列应追加主键，保证翻页顺序稳定。

### 3.1 EXPLAIN 关键字段

| 字段 | 含义 | 检查重点 |
| --- | --- | --- |
| `id` | 查询块编号 | 子查询和 UNION 的执行层次 |
| `select_type` | 查询块类型 | SIMPLE、PRIMARY、SUBQUERY 等 |
| `table` | 当前访问对象 | 表、派生表或子查询结果 |
| `type` | 访问类型 | `const`、`ref`、`range`、`index`、`ALL` 等 |
| `possible_keys` | 候选索引 | 为空不一定错误，但应解释原因 |
| `key` | 实际索引 | 与预期不同时检查成本和数据分布 |
| `key_len` | 使用键长度 | 可辅助判断联合索引使用范围 |
| `rows` | 预计扫描行数 | 是估算值，不是实际行数 |
| `filtered` | 预计保留比例 | 与 `rows` 一起理解过滤成本 |
| `Extra` | 补充信息 | 临时表、文件排序、覆盖索引等 |

`type=ALL` 不等于一定错误。小表全表扫描可能比走索引更便宜；问题在于它是否
发生在大表、高频查询或锁敏感写操作上。

### 3.2 EXPLAIN ANALYZE

```sql
EXPLAIN ANALYZE
SELECT id, username
FROM users
WHERE status = 1
ORDER BY id
LIMIT 20;
```

输出会显示每个执行节点的估算成本、实际耗时、返回行数和循环次数。若估算行数
与实际差异很大，应检查统计信息、数据倾斜和条件相关性。

### 3.3 慢查询分析流程

```text
确认具体接口和时间范围
→ 找到 SQL 模板和参数特征
→ 查看慢查询或应用耗时
→ 取得执行计划
→ 检查扫描行数、排序、临时表和锁等待
→ 设计最小修改
→ 用相同数据和参数复测
```

不要直接在生产环境执行未经评估的 `SET GLOBAL`。学习环境可以先查看当前值：

```sql
SHOW VARIABLES LIKE 'slow_query_log';
SHOW VARIABLES LIKE 'long_query_time';
SHOW VARIABLES LIKE 'log_queries_not_using_indexes';
```

### 3.4 批量写入的边界

```sql
START TRANSACTION;
INSERT INTO users(username, email, status) VALUES
    ('u101', 'u101@example.com', 1),
    ('u102', 'u102@example.com', 1),
    ('u103', 'u103@example.com', 1);
COMMIT;
```

批量越大并非越快。单批过大会增加报文大小、内存、Redo、锁持有时间和失败重试
成本。程序应让批大小可配置，并记录每批行数与耗时。

### 3.5 使用 LOAD DATA 导入大文件

对于结构稳定的 CSV 或分隔文本，`LOAD DATA` 通常比应用逐行执行 `INSERT` 更
合适。先准备 `/tmp/users.csv`：

```csv
id,username,email,status
101,u101,u101@example.com,1
102,u102,u102@example.com,1
```

在 WSL 客户端读取文件并发送给服务器：

```sql
LOAD DATA LOCAL INFILE '/tmp/users.csv'
INTO TABLE users
CHARACTER SET utf8mb4
FIELDS TERMINATED BY ',' OPTIONALLY ENCLOSED BY '"'
LINES TERMINATED BY '\n'
IGNORE 1 LINES
(id, username, email, status);
```

如果文件来自 Windows 并保留 CRLF，可将行结束符改为 `LINES TERMINATED BY
'\r\n'`。正式导入前，先用少量数据核对列顺序、字符集、日期、`NULL` 表示法和
重复键处理；不要把未经检查的用户上传文件直接导入业务表。

`LOCAL` 与非 `LOCAL` 的读取位置和权限不同：

| 写法 | 文件读取位置 | 主要限制 |
| --- | --- | --- |
| `LOAD DATA INFILE` | MySQL 服务器主机 | `FILE` 权限、服务端文件权限和 `secure_file_priv` |
| `LOAD DATA LOCAL INFILE` | C++ 程序或 mysql 客户端所在主机 | 服务端 `local_infile` 和客户端 LOCAL 能力都要允许 |

先只读检查服务器配置：

```sql
SHOW GLOBAL VARIABLES LIKE 'local_infile';
SHOW VARIABLES LIKE 'secure_file_priv';
```

命令行客户端需显式启用时，可使用：

```bash
mysql --local-infile=1 -h 127.0.0.1 -u app_user -p learning_db
```

不要为了导入而长期放宽全局配置或授予宽泛的 `FILE` 权限。`LOCAL` 会让服务端
向客户端请求文件，只连接可信服务器，并在跨主机连接时配置 TLS。导入结束后
保留行数、失败行和耗时记录，并用约束或校验查询确认结果。

#### 3.5.1 从 C++ 启用并执行 LOCAL 导入

`MYSQL_OPT_LOCAL_INFILE` 必须在 `mysql_init()` 之后、
`mysql_real_connect()` 之前设置：

```cpp
#include <cstdlib>
#include <iostream>
#include <mysql/mysql.h>

int main() {
    const char* password = std::getenv("MYSQL_PASSWORD");
    if (password == nullptr) {
        std::cerr << "MYSQL_PASSWORD is not set\n";
        return 1;
    }

    MYSQL* conn = mysql_init(nullptr);
    if (conn == nullptr) {
        std::cerr << "mysql_init failed\n";
        return 1;
    }

    unsigned int enable_local = 1;
    if (mysql_options(conn, MYSQL_OPT_LOCAL_INFILE, &enable_local) != 0 ||
        mysql_real_connect(conn, "127.0.0.1", "app_user", password,
                           "learning_db", 3306, nullptr, 0) == nullptr) {
        std::cerr << mysql_error(conn) << '\n';
        mysql_close(conn);
        return 1;
    }

    constexpr char sql[] = R"SQL(
LOAD DATA LOCAL INFILE '/tmp/users.csv'
INTO TABLE users
CHARACTER SET utf8mb4
FIELDS TERMINATED BY ',' OPTIONALLY ENCLOSED BY '"'
LINES TERMINATED BY '\n'
IGNORE 1 LINES
(id, username, email, status)
)SQL";

    if (mysql_real_query(conn, sql, sizeof(sql) - 1) != 0) {
        std::cerr << mysql_error(conn) << '\n';
        mysql_close(conn);
        return 1;
    }

    std::cout << "loaded rows: " << mysql_affected_rows(conn) << '\n';
    mysql_close(conn);
}
```

在项目根目录编译，临时二进制放到 `/tmp`：

```bash
g++ -std=c++17 load_csv.cpp -o /tmp/load_csv $(mysql_config --cflags --libs)
MYSQL_PASSWORD='your-local-password' /tmp/load_csv
```

示例使用固定、受信任的文件路径。若路径来自配置或外部输入，必须限制到允许的
目录并安全转义，不能直接拼接任意用户输入。大文件导入应在测试数据上比较
`LOAD DATA`、多值 `INSERT` 和分批事务的总耗时、锁影响及失败恢复成本。

### 3.6 主键优化

InnoDB 的主键是聚簇索引，完整行数据按主键组织；每个二级索引叶子节点还会
保存主键值。因此主键会同时影响数据页写入、二级索引大小和回表成本。

主键设计原则：

- 保持短小、非空、唯一和稳定，业务含义变化时不要修改主键；
- 常规 OLTP 表优先考虑递增整数，减少随机插入导致的页分裂和碎片；
- 不要使用很长的字符串作为 InnoDB 主键，否则所有二级索引都会携带宽主键；
- 必须使用 UUID 时，评估有序 UUID、二进制存储和写入热点之间的取舍；
- 不要把自然增长的主键当作连续业务序号，回滚、删除和并发都会产生空洞。

检查主键和索引宽度：

```sql
SHOW CREATE TABLE users;
SHOW INDEX FROM users;

SELECT table_name, data_length, index_length
FROM information_schema.tables
WHERE table_schema = 'mysql_learning' AND table_name = 'users';
```

改变主键通常需要重建整表及全部二级索引。生产大表不能仅为了“看起来更整齐”
就修改主键。

### 3.7 ORDER BY 优化

索引键本身有序。当过滤条件固定联合索引左侧列，后续列顺序与 `ORDER BY`
一致时，MySQL 可能直接按索引顺序返回：

```sql
CREATE INDEX idx_users_status_created_id
ON users(status, created_at DESC, id DESC);

EXPLAIN SELECT id, username, created_at
FROM users
WHERE status = 1
ORDER BY created_at DESC, id DESC
LIMIT 20;
```

重点检查 `key`、`key_len` 和 `Extra`。`Using filesort` 表示需要额外排序算法，
名字不代表一定写磁盘；数据量和缓冲区决定是否产生磁盘归并。

常见注意点：

- 排序列顺序、方向和联合索引不兼容时，可能无法利用索引顺序；
- 非唯一排序列后追加主键，避免分页结果在并列值之间漂移；
- `SELECT *` 可能导致大量回表，使优化器放弃只为排序设计的索引；
- 不要先调大 `sort_buffer_size`；先确认索引、过滤行数和返回列是否合理。

### 3.8 GROUP BY 优化

没有合适索引时，分组可能扫描大量数据并使用内部临时表。分组列来自同一个有序
索引且满足左前缀条件时，MySQL 有机会通过索引完成分组：

```sql
CREATE INDEX idx_users_status_created ON users(status, created_at);

EXPLAIN SELECT status, COUNT(*)
FROM users
GROUP BY status;
```

执行计划中关注 `Using temporary`、`Using filesort` 和
`Using index for group-by`。优化顺序通常是：

1. 把普通行过滤写在 `WHERE`，减少进入分组的数据；
2. 只把聚合结果条件写在 `HAVING`；
3. 让分组列匹配联合索引左前缀；
4. 避免查询不需要的宽列和无意义排序；
5. 用真实数据比较临时表、扫描行数和耗时。

### 3.9 LIMIT 深分页优化

`LIMIT 100000, 20` 仍需找到并丢弃前面的记录。连续翻页优先使用上一页最后一个
排序键作为游标：

```sql
SELECT id, username, created_at
FROM users
WHERE (created_at, id) < (?, ?)
ORDER BY created_at DESC, id DESC
LIMIT 20;
```

若业务必须跳到任意页，可先在窄覆盖索引中取得主键，再延迟关联完整行：

```sql
SELECT u.id, u.username, u.email, u.created_at
FROM users AS u
JOIN (
    SELECT id
    FROM users
    ORDER BY id
    LIMIT 100000, 20
) AS page_ids ON page_ids.id = u.id
ORDER BY u.id;
```

延迟关联仍要扫描偏移量，只是减少扫描阶段的宽行和回表成本。页数极深或数据持续
变化时，应优先改为游标分页，并通过 `(排序列, 主键)` 保证唯一稳定顺序。

### 3.10 COUNT 优化

不同写法先区分语义：

| 写法 | 统计内容 |
| --- | --- |
| `COUNT(*)` | 结果中的行数，不忽略整行 |
| `COUNT(1)` | 常量 `1` 非空，因此也统计结果行数 |
| `COUNT(column)` | 只统计该列不为 `NULL` 的行 |
| `COUNT(DISTINCT column)` | 统计非空不同值数量 |

InnoDB 不维护可直接返回的精确总行数，精确 `COUNT(*)` 通常仍需扫描索引。优化器
可能选择较小的二级索引；不要假设 `COUNT(1)` 必然比 `COUNT(*)` 快。

```sql
EXPLAIN SELECT COUNT(*) FROM users WHERE status = 1;
EXPLAIN SELECT COUNT(email) FROM users WHERE status = 1;
```

优化重点是让过滤条件使用合适索引。若大表需要高频展示近似数量或业务计数，可
评估缓存、汇总表或异步计数，但必须明确一致性、重算和故障恢复策略，不能用一个
容易丢更新的应用变量代替数据库事实。

### 3.11 UPDATE 与锁范围优化

InnoDB 通常不会因为行锁数量多就自动“升级”为表锁。没有有效索引时，执行器
可能扫描并锁定更多记录，现象看起来像整表被阻塞，但根因是访问路径和锁范围。

更新前先检查等价查询的执行计划：

```sql
EXPLAIN SELECT id FROM users WHERE email = 'u101@example.com';

UPDATE users
SET status = 0
WHERE email = 'u101@example.com';
```

生产更新应遵循：

- 优先使用主键或唯一索引精确定位；
- 让条件列类型与参数类型一致，避免隐式转换扩大扫描；
- 大批量更新按稳定主键分批，每批独立提交并记录进度；
- 多表或多行更新保持一致的资源访问顺序，降低死锁概率；
- 事务中不要执行网络请求或等待用户输入，尽快提交或回滚；
- 检查受影响行数，避免条件错误造成静默的大范围修改。

范围更新还要考虑 RR 隔离级别下的间隙锁和临键锁。用两个测试会话复现锁等待，
并通过 `performance_schema.data_locks`、`data_lock_waits` 或
`SHOW ENGINE INNODB STATUS` 验证实际锁对象。

## 4. 视图

```sql
CREATE VIEW active_users AS
SELECT id, username, email
FROM users
WHERE status = 1;

SELECT * FROM active_users ORDER BY id;
SHOW CREATE VIEW active_users;
DROP VIEW active_users;
```

视图保存查询定义，不默认保存查询结果。需要掌握 `CASCADED` 与 `LOCAL`
检查选项、可更新视图的限制，以及用视图限制可见列的方式。C++ 查询视图与查询
普通表的调用相同，但写入前必须确认视图可更新。

### 4.1 修改和查看视图

```sql
CREATE OR REPLACE VIEW active_users AS
SELECT id, username, email, created_at
FROM users
WHERE status = 1;

SHOW CREATE VIEW active_users;
SHOW FULL TABLES WHERE Table_type = 'VIEW';
```

视图依赖底层字段。重命名或删除字段前要检查视图依赖，否则应用可能在运行时才
发现错误。

### 4.2 CHECK OPTION

```sql
CREATE OR REPLACE VIEW active_users AS
SELECT id, username, status
FROM users
WHERE status = 1
WITH CASCADED CHECK OPTION;
```

通过该视图插入或更新数据时，结果必须仍满足 `status = 1`。`LOCAL` 只检查当前
视图条件，`CASCADED` 还检查底层依赖视图的条件。

### 4.3 可更新限制

包含以下结构的视图通常不能直接更新或存在严格限制：

- 聚合函数、`GROUP BY` 或 `HAVING`；
- `DISTINCT`；
- `UNION`；
- 某些子查询和多表组合；
- 计算后无法映射回单一基础列的表达式。

```sql
CREATE VIEW user_statistics AS
SELECT status, COUNT(*) AS total
FROM users
GROUP BY status;
```

该视图适合查询，不应作为写入接口。视图也不是安全边界的全部，还要配合独立
账号和列级、表级权限。

### 4.4 C++ 调用注意事项

Repository 可以把只读视图当作查询源，但模型名称应表达它是投影结果，而不是
可持久化实体。视图定义变化可能改变返回列，Prepared Statement 的绑定代码要
同步更新并经过集成测试。

## 5. 存储过程与存储函数

```sql
DELIMITER //
CREATE PROCEDURE count_active_users(OUT total BIGINT)
BEGIN
    SELECT COUNT(*) INTO total FROM users WHERE status = 1;
END//
DELIMITER ;

CALL count_active_users(@total);
SELECT @total;
```

需要掌握系统变量、用户变量、局部变量，`IF`、`CASE`，`IN`、`OUT`、
`INOUT` 参数，循环、游标和 `HANDLER`。集合 SQL 通常优于逐行游标。

复杂、快速变化且需要单元测试的业务规则优先放在 C++ Service 层；存储过程适合
边界稳定、强依赖数据库原子性的受控操作。

### 5.1 变量和参数

```sql
SET @user_id = 1;
SELECT username INTO @user_name FROM users WHERE id = @user_id;
SELECT @user_name;
```

用户变量属于当前会话；局部变量只在存储程序的 `BEGIN ... END` 内有效。参数
方向含义：

| 参数 | 调用方传入 | 过程返回 |
| --- | --- | --- |
| `IN` | 是 | 否 |
| `OUT` | 否 | 是 |
| `INOUT` | 是 | 是 |

### 5.2 条件和循环

```sql
DELIMITER //
CREATE PROCEDURE create_demo_users(IN amount INT)
BEGIN
    DECLARE current_no INT DEFAULT 1;

    WHILE current_no <= amount DO
        INSERT INTO users(username, email, status)
        VALUES (
            CONCAT('demo_', current_no),
            CONCAT('demo_', current_no, '@example.com'),
            1
        );
        SET current_no = current_no + 1;
    END WHILE;
END//
DELIMITER ;
```

循环示例用于理解语法，大批量数据优先使用集合操作或专用数据生成工具。

### 5.3 游标和 HANDLER

```sql
DECLARE finished BOOLEAN DEFAULT FALSE;
DECLARE current_id BIGINT;
DECLARE user_cursor CURSOR FOR SELECT id FROM users WHERE status = 0;
DECLARE CONTINUE HANDLER FOR NOT FOUND SET finished = TRUE;
```

声明顺序通常是局部变量、游标、Handler。游标逐行处理期间仍受事务和锁影响，
应避免一次处理无限数据。

### 5.4 存储函数

```sql
DELIMITER //
CREATE FUNCTION user_state_label(state_value TINYINT)
RETURNS VARCHAR(16)
DETERMINISTIC
BEGIN
    RETURN CASE state_value
        WHEN 1 THEN 'enabled'
        WHEN 0 THEN 'disabled'
        ELSE 'unknown'
    END;
END//
DELIMITER ;
```

函数可以出现在表达式中，因此可能对结果的每一行执行。不要把高开销查询隐藏在
频繁调用的函数里。

### 5.5 查看和删除

```sql
SHOW PROCEDURE STATUS WHERE Db = 'mysql_learning';
SHOW FUNCTION STATUS WHERE Db = 'mysql_learning';
SHOW CREATE PROCEDURE count_active_users;
DROP PROCEDURE IF EXISTS count_active_users;
DROP FUNCTION IF EXISTS user_state_label;
```

## 6. 触发器

```sql
CREATE TRIGGER trg_users_status_audit
AFTER UPDATE ON users
FOR EACH ROW
INSERT INTO user_audit(user_id, old_status, new_status)
SELECT NEW.id, OLD.status, NEW.status
WHERE NOT (OLD.status <=> NEW.status);
```

应理解 INSERT、UPDATE、DELETE 触发器以及 `OLD`、`NEW`。触发器会隐藏额外
写入和锁，必须记录、测试其副作用，避免把复杂业务流程堆入触发器。

### 6.1 OLD 和 NEW 的可用范围

| 事件 | `OLD` | `NEW` |
| --- | --- | --- |
| INSERT | 不可用 | 可用 |
| UPDATE | 可用 | 可用 |
| DELETE | 可用 | 不可用 |

`BEFORE` 触发器可在写入前校验或调整 `NEW`，`AFTER` 触发器适合记录已经成功
发生的变化。不要用触发器替代可表达为约束的规则。

### 6.2 查看和删除触发器

```sql
SHOW TRIGGERS FROM mysql_learning;
SHOW CREATE TRIGGER trg_users_status_audit;
DROP TRIGGER IF EXISTS trg_users_status_audit;
```

### 6.3 审计表设计

审计记录通常包含：

- 原记录主键；
- 操作类型；
- 旧值和新值；
- 数据库时间；
- 能够取得时的应用用户或请求标识。

触发器只知道数据库会话，未必知道 HTTP 用户。应用上下文可由 C++ 显式写入，
不要假设 `CURRENT_USER()` 等于业务登录用户。

### 6.4 常见风险

- 一条业务 SQL 实际产生多次隐藏写入；
- 触发器之间形成难以追踪的级联；
- 锁范围和事务耗时增大；
- 数据迁移或批量修复意外触发业务副作用；
- 测试只检查主表，没有检查审计表。

## 7. MySQL 锁

需要区分全局锁、表锁、元数据锁、意向锁和 InnoDB 行锁。所谓行锁依赖索引
访问；缺少有效索引可能扫描和锁定更多记录。

```sql
START TRANSACTION;
SELECT balance FROM accounts WHERE id = 1 FOR UPDATE;
UPDATE accounts SET balance = balance - 100 WHERE id = 1;
COMMIT;
```

还应掌握记录锁、间隙锁和临键锁。实际锁范围取决于隔离级别、查询条件、使用的
索引以及目标记录是否存在。

```sql
SHOW ENGINE INNODB STATUS;
SHOW FULL PROCESSLIST;
```

减少死锁的方法包括统一资源访问顺序、使用索引、缩短事务、事务内不等待网络，
以及对幂等事务做有限重试。

### 7.1 两会话复现行锁

会话 A：

```sql
START TRANSACTION;
UPDATE accounts SET balance = balance - 10 WHERE id = 1;
-- 暂不提交
```

会话 B：

```sql
START TRANSACTION;
UPDATE accounts SET balance = balance + 10 WHERE id = 1;
```

会话 B 会等待 A 释放相关锁。此时可在第三个管理连接查看
`performance_schema.data_locks` 和 `data_lock_waits`。实验结束后在两个会话都
执行 `ROLLBACK`。

### 7.2 表锁、元数据锁和意向锁

显式表锁：

```sql
LOCK TABLES users READ;
UNLOCK TABLES;
```

元数据锁自动保护正在使用的表结构。一个未结束事务读取了表时，另一个会话的
`ALTER TABLE` 可能等待元数据锁，因此“忘记提交的只读事务”也可能阻塞发布。

意向锁表示事务准备在表中某些记录上持有共享锁或排他锁，使表锁无需逐行检查。
它是 InnoDB 内部协调机制，通常不由应用直接操作。

### 7.3 快照读与当前读

```sql
-- 通常为快照读
SELECT * FROM users WHERE id = 1;

-- 当前读并申请锁
SELECT * FROM users WHERE id = 1 FOR SHARE;
SELECT * FROM users WHERE id = 1 FOR UPDATE;
```

`UPDATE`、`DELETE` 和 `INSERT` 也执行当前读。不能把普通 `SELECT` 在 RR 下
看到的结果直接套用到锁定读。

### 7.4 间隙锁实验注意事项

使用非唯一范围条件时，InnoDB 在 RR 下可能锁定索引记录之间的间隙，阻止其他
事务向该范围插入。实验前必须确认实际使用的索引：

```sql
EXPLAIN SELECT * FROM users
WHERE age BETWEEN 20 AND 30
FOR UPDATE;
```

没有索引时扫描范围会明显扩大。不同隔离级别和唯一等值条件的锁行为也不同。

### 7.5 构造死锁

```text
事务 A：先锁 id=1，再请求 id=2
事务 B：先锁 id=2，再请求 id=1
```

InnoDB 会检测循环等待并回滚其中一个事务。应用收到死锁错误后，应回滚本地状态，
再由事务最外层决定是否重试，不能只重发最后一条 SQL。

## 8. InnoDB 引擎原理

InnoDB 以页为基本读写单位，页组成区，区归入段和表空间。Buffer Pool 缓存
数据页和索引页，因此性能实验要区分冷缓存与热缓存。

```sql
SHOW VARIABLES LIKE 'innodb_buffer_pool_size';
SHOW GLOBAL STATUS LIKE 'Innodb_buffer_pool_read%';
```

- Redo Log：记录页修改，用于崩溃恢复和持久性；
- Undo Log：保存旧版本，用于回滚和 MVCC；
- Binlog：位于 Server 层，用于复制和时间点恢复。

MVCC 通过隐藏字段、Undo 版本链和 Read View 判断可见性。普通 `SELECT` 通常
是快照读，`SELECT ... FOR UPDATE`、`UPDATE` 和 `DELETE` 属于当前读。
`READ COMMITTED` 与 `REPEATABLE READ` 创建 Read View 的时机不同。

### 8.1 页、区、段和表空间

页是 InnoDB 的基本 I/O 单位；连续页组成区；段管理某类页集合；表空间承载表、
索引和内部结构。行很短也不会让磁盘每次只读一行，而是以页为单位进入缓存。

```sql
SHOW VARIABLES LIKE 'innodb_page_size';
SELECT name, space_type
FROM information_schema.innodb_tablespaces
ORDER BY name;
```

### 8.2 Buffer Pool 中有什么

Buffer Pool 不只缓存查询结果，而是缓存数据页、索引页及相关管理结构。脏页是
内存中已修改、尚未写回数据文件的页；后台线程会按检查点和压力逐步刷盘。

命中率高不等于 SQL 一定健康。一次扫描大量无用页面的查询也可能主要命中内存，
却仍消耗 CPU 并驱逐热点页。

### 8.3 Redo、Undo 和 Binlog 的写入关系

事务修改记录时，会产生 Undo 以支持回滚和旧版本读取，并产生 Redo 保护页修改。
提交过程还要协调 Server 层 Binlog。学习时应分别回答：

- Undo 能否用于时间点恢复：不能，它服务事务回滚和 MVCC；
- Redo 能否代替备份：不能，它服务实例崩溃恢复；
- Binlog 是否包含完整数据文件：不包含，它记录逻辑或行变化事件；
- 提交成功后数据页是否必须已写回：不必，Redo 保证之后可恢复。

### 8.4 隐藏字段和版本链

InnoDB 记录包含用于事务和回滚指针的隐藏信息。更新一行时，旧版本通过 Undo
形成版本链。Read View 根据创建视图时的活跃事务集合判断哪个版本可见。

可见性判断的核心不是简单比较“事务 ID 大小”，还要考虑：

- 版本是否由当前事务产生；
- 生成版本的事务在 Read View 创建时是否活跃；
- 事务 ID 是否位于视图定义的可见范围；
- 需要沿 Undo 链查找多少个旧版本。

### 8.5 RC 与 RR 对比实验

会话 A 开启事务并连续查询同一行；会话 B 在两次查询之间更新并提交。

```sql
SET SESSION TRANSACTION ISOLATION LEVEL READ COMMITTED;
START TRANSACTION;
SELECT balance FROM accounts WHERE id = 1;
-- 等待会话 B 更新并提交
SELECT balance FROM accounts WHERE id = 1;
ROLLBACK;
```

在 RC 下两次快照读通常可以看到不同已提交版本；改为 RR 后，事务中的一致性读
通常保持第一次 Read View。再把第二次查询改为 `FOR UPDATE`，观察当前读与
快照读的差异。

### 8.6 长事务的影响

长事务不仅长时间持锁，还会阻止旧 Undo 版本及时清理，使历史链增长并增加存储
压力。应用必须设置事务边界、超时和监控，不能通过“最终总会提交”接受无限长
事务。

## 9. MySQL 管理

| 系统数据库 | 用途 |
| --- | --- |
| `mysql` | 用户、权限和服务器元数据 |
| `information_schema` | 数据库对象元数据 |
| `performance_schema` | 运行期性能事件 |
| `sys` | 易读的性能视图 |

```sql
SHOW FULL PROCESSLIST;
SHOW GLOBAL STATUS LIKE 'Threads%';

SELECT table_schema, table_name, table_rows, data_length, index_length
FROM information_schema.tables
WHERE table_schema = 'mysql_learning';
```

终止线程、修改全局变量和刷新日志属于有影响的操作，执行前必须确认目标和权限。

### 9.1 PROCESSLIST 字段

`SHOW FULL PROCESSLIST` 中重点关注：

| 字段 | 含义 |
| --- | --- |
| `Id` | 连接或线程 ID |
| `User`、`Host` | 账号和来源 |
| `db` | 当前数据库 |
| `Command` | Sleep、Query 等状态 |
| `Time` | 当前状态持续秒数 |
| `State` | 执行阶段或等待原因 |
| `Info` | 当前 SQL，FULL 可避免过早截断 |

大量长时间 `Sleep` 可能来自过大的连接池或连接泄漏；长时间 `Query` 还要区分
CPU 执行、磁盘访问和锁等待。

### 9.2 performance_schema 和 sys

```sql
SELECT *
FROM sys.statement_analysis
ORDER BY total_latency DESC
LIMIT 10;

SELECT *
FROM sys.innodb_lock_waits;
```

不同 MySQL 版本和发行版的视图可能有差异，使用前先 `DESC`。采集性能事件也有
成本，不应在不了解消费者和采集器时一次打开全部 instrumentation。

### 9.3 连接数和容量

```sql
SHOW GLOBAL STATUS LIKE 'Threads_connected';
SHOW GLOBAL STATUS LIKE 'Threads_running';
SHOW GLOBAL STATUS LIKE 'Max_used_connections';
SHOW VARIABLES LIKE 'max_connections';
```

`max_connections` 不是越大越安全。过多活跃查询可能耗尽内存、CPU 和磁盘能力。
连接池应限流，数据库还要给管理员和迁移任务保留余量。

### 9.4 配置变更的三种范围

```sql
-- 当前会话
SET SESSION sort_buffer_size = 262144;

-- 当前实例运行期，通常需要管理权限
SET GLOBAL slow_query_log = ON;

-- 支持时持久化到重启后
SET PERSIST max_connections = 200;
```

变更前记录原值、目标、原因和回滚命令。`SET GLOBAL` 不会自动改变已经存在连接
的对应会话变量。

### 9.5 管理练习

完成一次只读巡检并记录：版本、运行时间、连接数、最大已用连接、数据目录、
错误日志、慢查询状态、最大表、最长运行查询和锁等待。巡检应先读后写，不把
“查看状态”变成未经授权的配置修改。

### 9.6 Linux 常用 MySQL 工具

先确认当前安装实际提供哪些程序：

```bash
command -v mysql mysqladmin mysqlcheck mysqldump mysqlimport mysqlshow mysqlbinlog mysqlslap
mysql --version
mysql_config --cflags --libs
```

不同发行版可能把客户端、开发头文件和服务器拆成不同软件包。项目编译依赖
`mysql_config` 时，应以当前 WSL 发行版的输出为准。

常用只读管理命令：

```bash
mysqladmin -h 127.0.0.1 -u app_user -p ping
mysqladmin -h 127.0.0.1 -u app_user -p status
mysqladmin -h 127.0.0.1 -u app_user -p processlist
mysqlshow -h 127.0.0.1 -u app_user -p
mysqlshow -h 127.0.0.1 -u app_user -p mysql_learning
```

`mysqladmin` 也能执行关闭服务、删除数据库等高影响操作，不要从示例列表中推断
这些操作已获授权。

逻辑备份与恢复：

```bash
mysqldump -h 127.0.0.1 -u backup_user -p \
  --single-transaction --routines --triggers --events \
  mysql_learning > /tmp/mysql_learning.sql

mysql -h 127.0.0.1 -u restore_user -p \
  mysql_learning < /tmp/mysql_learning.sql
```

`--single-transaction` 适用于 InnoDB 一致性快照，但不能让 MyISAM 等非事务表
获得相同保证。恢复前必须确认目标库、备份版本、字符集和可用磁盘空间。

表检查和批量文本导入：

```bash
mysqlcheck -h 127.0.0.1 -u app_user -p --check mysql_learning
mysqlimport --local -h 127.0.0.1 -u app_user -p \
  --fields-terminated-by=',' --ignore-lines=1 \
  mysql_learning /tmp/users.csv
```

`mysqlimport` 是 `LOAD DATA` 的命令行封装，默认由文件名推导目标表名。使用前
先检查映射、列顺序和 LOCAL 文件安全限制。不要在未验证的生产表上直接使用
`mysqlcheck --repair`。

查看 Binlog：

```bash
mysqlbinlog --base64-output=DECODE-ROWS -vv /path/to/binlog.000001
mysqlbinlog --start-datetime='2026-10-04 10:00:00' \
  --stop-datetime='2026-10-04 10:05:00' /path/to/binlog.000001
```

Binlog 可能包含业务数据，输出文件应按敏感数据保护。将 `mysqlbinlog` 输出重新
执行会修改数据库，恢复前必须在隔离环境核对时间、位置和目标实例。

`mysqlslap` 可在隔离测试库生成并发负载：

```bash
mysqlslap -h 127.0.0.1 -u bench_user -p \
  --concurrency=4 --iterations=3 \
  --query='SELECT id FROM users WHERE status = 1 LIMIT 20' \
  --create-schema=mysql_learning
```

压测账号使用最小权限，数据集、并发数、预热和每轮耗时都要记录。不要把
`mysqlslap` 指向生产实例。所有示例都使用 `-p` 交互输入密码，不把密码写进
命令历史。

## 10. C++ Prepared Statement

用户输入不能通过字符串拼接进入 SQL。预处理语句把 SQL 结构与数据分开：

```cpp
MYSQL_STMT* stmt = mysql_stmt_init(connection);
const char* sql =
    "SELECT id, username FROM users WHERE email = ? AND status = ?";

if (stmt == nullptr ||
    mysql_stmt_prepare(stmt, sql, std::strlen(sql)) != 0) {
    // 保存错误码和脱敏后的消息，然后释放资源
}
```

应完整处理 `mysql_stmt_bind_param`、`mysql_stmt_bind_result`、字符串长度、
`is_null`、结果截断、自增 ID、受影响行数和 statement 生命周期。

表名、列名和排序方向不能使用 `?` 绑定，必须来自程序内枚举白名单，不能直接
拼接请求参数。

### 10.1 绑定输入参数

下面只展示绑定的核心结构，正式代码还应使用 RAII 关闭 statement：

```cpp
std::string email = "alice@example.com";
int status = 1;
unsigned long emailLength =
    static_cast<unsigned long>(email.size());

MYSQL_BIND parameters[2]{};

parameters[0].buffer_type = MYSQL_TYPE_STRING;
parameters[0].buffer = email.data();
parameters[0].buffer_length = emailLength;
parameters[0].length = &emailLength;

parameters[1].buffer_type = MYSQL_TYPE_LONG;
parameters[1].buffer = &status;
parameters[1].is_unsigned = false;

if (mysql_stmt_bind_param(stmt, parameters) != 0) {
    throw MysqlError::fromStatement(stmt, "bind user query parameters");
}

if (mysql_stmt_execute(stmt) != 0) {
    throw MysqlError::fromStatement(stmt, "execute user query");
}
```

绑定使用的变量必须至少存活到执行完成。不能绑定临时字符串的悬空地址，也不能
在执行前让 `std::vector` 扩容导致缓冲区移动。

### 10.2 绑定查询结果

```cpp
std::uint64_t id = 0;
char username[64]{};
unsigned long usernameLength = 0;
bool usernameIsNull = false;
bool usernameError = false;

MYSQL_BIND results[2]{};
results[0].buffer_type = MYSQL_TYPE_LONGLONG;
results[0].buffer = &id;
results[0].is_unsigned = true;

results[1].buffer_type = MYSQL_TYPE_STRING;
results[1].buffer = username;
results[1].buffer_length = sizeof(username);
results[1].length = &usernameLength;
results[1].is_null = &usernameIsNull;
results[1].error = &usernameError;

if (mysql_stmt_bind_result(stmt, results) != 0) {
    throw MysqlError::fromStatement(stmt, "bind user query result");
}

if (mysql_stmt_store_result(stmt) != 0) {
    throw MysqlError::fromStatement(stmt, "buffer user query result");
}
```

循环调用 `mysql_stmt_fetch`。返回 `MYSQL_NO_DATA` 表示读取结束；
`MYSQL_DATA_TRUNCATED` 表示至少一个结果缓冲区不足，应根据 `length` 扩容并
使用 `mysql_stmt_fetch_column` 补取，不能把截断结果当成完整数据。

### 10.3 NULL 与空字符串

SQL `NULL`、空字符串和数值零是三个不同状态。可空参数通过 `is_null` 绑定，
查询结果也必须检查对应标志。Repository 映射为 C++ 时，可使用：

```cpp
struct UserRow {
    std::uint64_t id;
    std::string username;
    std::optional<std::string> email;
};
```

不要用空字符串代替数据库中的未知值，否则无法区分“明确为空”和“没有值”。

### 10.4 写操作结果

```cpp
const auto affected = mysql_stmt_affected_rows(stmt);
const auto insertedId = mysql_stmt_insert_id(stmt);
```

`affected=0` 不一定表示错误：更新后的值与原值相同、条件未匹配或客户端标志差异
都可能影响含义。业务代码应结合操作契约判断。

### 10.5 Statement 重用

同一个模板可重复绑定和执行，但每轮都要更新长度、NULL 状态和缓冲区。出现错误
后先判断 statement 是否仍可用。跨连接不能共享 `MYSQL_STMT*`。

## 11. C++ RAII 数据库封装

建议形成以下拥有类型：

```text
MysqlConnection
PreparedStatement
ResultSet
Transaction
ConnectionLease
```

每个类型负责释放一种资源，禁止复制并支持安全移动。析构函数只释放资源，不得
抛异常。

统一错误模型至少包含客户端错误码、SQLSTATE、脱敏消息、操作名称和是否可重试。
禁止记录密码、完整连接串、Token 或含敏感参数的完整 SQL。

“没有查询到记录”和“数据库查询失败”是不同状态，可以用 `std::optional<T>`
配合异常，或用项目支持的结果类型表达。

### 11.1 连接拥有类型

```cpp
class MysqlConnection {
public:
    MysqlConnection() : handle_(mysql_init(nullptr)) {
        if (handle_ == nullptr) {
            throw std::runtime_error("mysql_init failed");
        }
    }

    ~MysqlConnection() {
        if (handle_ != nullptr) {
            mysql_close(handle_);
        }
    }

    MysqlConnection(const MysqlConnection&) = delete;
    MysqlConnection& operator=(const MysqlConnection&) = delete;

    MysqlConnection(MysqlConnection&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}

    MYSQL* get() noexcept { return handle_; }

private:
    MYSQL* handle_ = nullptr;
};
```

移动赋值还要先释放当前对象已经拥有的句柄，并处理自移动。若项目不需要移动赋值，
可以只提供移动构造以缩小实现面。

### 11.2 Statement 拥有类型

```cpp
class PreparedStatement {
public:
    explicit PreparedStatement(MYSQL* connection)
        : stmt_(mysql_stmt_init(connection)) {
        if (stmt_ == nullptr) {
            throw std::runtime_error("mysql_stmt_init failed");
        }
    }

    ~PreparedStatement() {
        if (stmt_ != nullptr) {
            mysql_stmt_close(stmt_);
        }
    }

    PreparedStatement(const PreparedStatement&) = delete;
    PreparedStatement& operator=(const PreparedStatement&) = delete;

    MYSQL_STMT* get() noexcept { return stmt_; }

private:
    MYSQL_STMT* stmt_ = nullptr;
};
```

ResultSet 也应以拥有类型包装 `MYSQL_RES*`，析构时调用 `mysql_free_result`。

### 11.3 错误对象

```cpp
struct MysqlErrorInfo {
    unsigned int code;
    std::string sqlState;
    std::string operation;
    std::string message;
    bool retryable;
};
```

错误应在原始句柄仍有效时复制出来，不能保存 `mysql_error` 返回的内部字符指针
供以后使用。日志记录模板名或操作名，不记录完整敏感参数。

### 11.4 分层职责

```text
MysqlConnection：连接生命周期和客户端选项
PreparedStatement：prepare、绑定和执行
ResultSet：结果缓冲区和行读取
Repository：SQL 与行到领域对象的映射
Service：事务边界和业务规则
Controller：HTTP 输入输出，不直接写 SQL
```

RAII 只解决资源释放，不自动解决线程安全、业务事务边界或重试幂等性。

### 11.5 异常安全检查

至少验证这些路径：连接失败、prepare 失败、绑定失败、执行失败、结果读取中途
失败、对象移动、Repository 映射抛异常。每条路径都不能泄漏连接、结果集或
statement。

## 12. C++ 事务与死锁重试

RAII 事务在构造时开始，`commit()` 成功后标记完成；对象析构时若尚未完成则
回滚。析构中的回滚失败只能记录，不能抛出异常。

事务边界应由掌握完整业务动作的 Service 层控制，而不是每个 Repository 方法
自行提交。事务期间不要等待 HTTP、文件上传或其他远程服务。

只有满足以下条件才重试：

- 错误明确属于死锁或可重试锁问题；
- 整个事务能从头执行；
- 操作幂等或由唯一键保护；
- 次数、退避和总耗时有上限。

连接断开后不能在新连接上继续旧事务。

### 12.1 Transaction 示例骨架

```cpp
class Transaction {
public:
    explicit Transaction(MYSQL* connection) : connection_(connection) {
        if (mysql_query(connection_, "START TRANSACTION") != 0) {
            throw MysqlError::fromConnection(connection_, "begin transaction");
        }
    }

    ~Transaction() noexcept {
        if (!finished_) {
            if (mysql_rollback(connection_) != 0) {
                // 只能记录，析构函数不得抛异常
            }
        }
    }

    void commit() {
        if (finished_) {
            throw std::logic_error("transaction already finished");
        }
        if (mysql_commit(connection_) != 0) {
            throw MysqlError::fromConnection(connection_, "commit transaction");
        }
        finished_ = true;
    }

    void rollback() {
        if (!finished_ && mysql_rollback(connection_) != 0) {
            throw MysqlError::fromConnection(connection_, "rollback transaction");
        }
        finished_ = true;
    }

private:
    MYSQL* connection_;
    bool finished_ = false;
};
```

Transaction 的生命周期必须短于 ConnectionLease，否则可能先把仍处于事务中的
连接归还连接池。

### 12.2 关闭自动提交

C API 可以使用：

```cpp
if (mysql_autocommit(connection, false) != 0) {
    throw MysqlError::fromConnection(connection, "disable autocommit");
}
```

提交或回滚后要按连接池契约恢复自动提交、隔离级别、字符集和其他会话状态。
脏会话不能直接归还池中。

### 12.3 Savepoint

```sql
SAVEPOINT before_optional_step;
-- 可失败的次要操作
ROLLBACK TO SAVEPOINT before_optional_step;
RELEASE SAVEPOINT before_optional_step;
```

保存点只能撤销部分修改，不会释放所有事务资源，也不能替代清晰的事务边界。

### 12.4 完整事务重试

```cpp
for (int attempt = 1; attempt <= maxAttempts; ++attempt) {
    try {
        auto lease = pool.acquire(timeout);
        Transaction transaction(lease.get());
        repository.debit(lease.get(), fromId, amount);
        repository.credit(lease.get(), toId, amount);
        transaction.commit();
        return;
    } catch (const MysqlError& error) {
        if (!error.isDeadlock() || attempt == maxAttempts) {
            throw;
        }
        boundedBackoff(attempt);
    }
}
```

重试循环必须包住取得新连接后的整个事务。若业务同时发送消息、写文件或调用
外部接口，需要额外的幂等或 Outbox 设计，数据库重试本身不足以保证一致性。

### 12.5 提交结果不确定

网络可能在客户端发送 COMMIT 后断开，此时客户端不知道服务端是否已经提交。
不能简单重试非幂等操作。常用方法是业务唯一请求号、唯一约束和可查询的操作
记录，让客户端能够确认最终结果。

## 13. 多线程与连接池

多个业务线程不能同时操作同一个 `MYSQL*`。每个借用者在持有期独占连接。
连接池至少需要：

- 空闲连接队列、总数和最大数；
- `mutex` 与 `condition_variable`；
- 获取连接超时；
- RAII 连接租约；
- 健康检查、失效连接淘汰和优雅关闭。

```text
请求连接
→ 有健康空闲连接：借出
→ 未达上限：创建后借出
→ 已达上限：等待
→ 超时：返回明确错误
```

```sql
SHOW VARIABLES LIKE 'wait_timeout';
SHOW VARIABLES LIKE 'max_connections';
```

池大小要结合数据库连接上限、应用实例数、查询耗时和目标并发估算，并为管理和
故障处理保留连接余量。

### 13.1 ConnectionLease

```cpp
class ConnectionLease {
public:
    ConnectionLease(ConnectionPool* pool, MysqlConnection* connection)
        : pool_(pool), connection_(connection) {}

    ~ConnectionLease() {
        if (connection_ != nullptr) {
            pool_->release(connection_);
        }
    }

    ConnectionLease(const ConnectionLease&) = delete;
    ConnectionLease& operator=(const ConnectionLease&) = delete;

    MYSQL* get() noexcept { return connection_->get(); }

private:
    ConnectionPool* pool_;
    MysqlConnection* connection_;
};
```

真实实现还需要安全移动，保证移动后旧对象不再归还连接。Lease 不应比 Pool 活得
更久，关闭流程必须先停止新请求，再等待或取消现有租约。

### 13.2 获取连接的条件变量循环

等待条件必须放在循环或带谓词的 `wait_until` 中，以处理虚假唤醒：

```cpp
const bool ready = condition_.wait_until(lock, deadline, [&] {
    return shuttingDown_ || !idle_.empty() || total_ < maximum_;
});

if (!ready) {
    throw PoolTimeout{};
}
if (shuttingDown_) {
    throw PoolClosed{};
}
```

创建新连接可能耗时，不能长时间持有池互斥锁进行网络连接。需要预留创建名额，
释放锁后创建，失败时再正确归还名额并通知等待者。

### 13.3 归还前重置会话

归还连接前至少确认：

- 没有未提交事务；
- 自动提交恢复为池默认值；
- 隔离级别没有泄漏；
- 临时表和会话变量没有污染下一请求；
- 连接仍然可用。

无法可靠重置的连接应关闭并重建。

### 13.4 客户端库线程要求

程序启动时先初始化 MySQL 客户端库，停止新线程并回收连接后再做全局清理。不要
在仍有数据库线程运行时调用全局结束函数。具体线程初始化要求以项目所用客户端
库版本文档为准。

### 13.5 连接池容量估算

初始值可以从 Little's Law 的直觉出发：

```text
并发占用连接数 ≈ 数据库请求到达率 × 单次占用连接时间
```

还需考虑事务峰值、多个应用实例以及数据库实际承载能力。通过压测逐步增加池大小；
当数据库 CPU、锁等待或延迟已经恶化时，继续增加连接只会扩大拥塞。

### 13.6 必备指标

| 指标 | 用途 |
| --- | --- |
| 空闲/使用中/总连接 | 判断容量和泄漏 |
| 获取等待时间 | 判断池是否成为瓶颈 |
| 获取超时次数 | 判断请求是否被连接池拒绝 |
| 创建/重建失败 | 判断数据库或网络故障 |
| 每条连接空闲时长 | 决定健康检查策略 |
| 未归还租约数 | 发现连接泄漏 |

### 13.7 优雅关闭顺序

```text
停止接收新请求
→ 阻止新的 acquire
→ 等待正在执行的请求到达期限
→ 回收或标记现有租约
→ 关闭空闲连接
→ 清理客户端库
```

## 14. 超时、断线与错误恢复

连接前设置超时：

```cpp
unsigned int seconds = 5;
mysql_options(mysql, MYSQL_OPT_CONNECT_TIMEOUT, &seconds);
mysql_options(mysql, MYSQL_OPT_READ_TIMEOUT, &seconds);
mysql_options(mysql, MYSQL_OPT_WRITE_TIMEOUT, &seconds);
```

自动重连可能丢失事务、临时表和会话状态。连接池应显式淘汰失效连接，由业务层
决定完整请求能否重试。

错误应分类为配置/认证错误、语法/约束错误、瞬时连接错误、死锁和资源耗尽。
不要通过英文错误字符串判断类型，应使用稳定错误码和 SQLSTATE。

### 14.1 超时的不同层次

| 超时 | 控制对象 | 失败后的问题 |
| --- | --- | --- |
| 连接超时 | 建立 TCP 和认证 | 是否切换节点或快速失败 |
| 读取超时 | 等待服务器响应 | 服务端 SQL 是否仍在执行 |
| 写入超时 | 向服务器发送请求 | 请求是否完整到达 |
| 获取连接超时 | 等待连接池 | 应用是否过载 |
| 请求总期限 | 整个业务请求 | 各子步骤如何共享预算 |

某一层超时不一定会取消另一层操作。客户端读取超时后，服务端查询可能仍在运行，
应配合服务端执行时间限制、连接关闭策略和可观测性。

### 14.2 连接建立选项

```cpp
mysql_options(mysql, MYSQL_SET_CHARSET_NAME, "utf8mb4");

bool reconnect = false;
mysql_options(mysql, MYSQL_OPT_RECONNECT, &reconnect);
```

显式关闭透明重连能避免事务和会话状态在不知情时丢失。连接成功后仍可执行一次
受控初始化 SQL，统一时区、字符集和隔离级别。

### 14.3 错误分类表

| 类型 | 示例 | 默认处理 |
| --- | --- | --- |
| 配置/认证 | 账号、密码、主机错误 | 停止重试并报警 |
| 语法/对象 | SQL 错误、表不存在 | 修复代码或迁移 |
| 约束冲突 | 重复键、外键失败 | 映射为业务冲突 |
| 并发冲突 | 死锁、锁等待超时 | 判断幂等后有限重试 |
| 连接故障 | 服务重启、网络中断 | 淘汰连接，重新执行完整操作 |
| 资源耗尽 | 连接池满、连接数超限 | 限流、快速失败并报警 |

锁等待超时与死锁不是完全相同的错误，重试策略和事务状态要分别确认。

### 14.4 健康检查

```cpp
if (mysql_ping(connection) != 0) {
    // 淘汰该连接，由连接池在容量允许时补建
}
```

不要在每条 SQL 前无条件 ping，这会增加往返。可以根据连接空闲时间或上一次错误
决定是否检查。

### 14.5 故障恢复流程

```text
记录操作名和错误码
→ 标记当前连接不可复用
→ 回滚本地事务对象
→ 归还时由池淘汰连接
→ 根据幂等性决定是否重试完整业务
→ 超过总期限后返回明确错误
```

业务错误与基础设施错误要分开。例如重复用户名应返回冲突，而数据库不可达应返回
暂时不可用，二者不能统一成“注册失败”。

## 15. MySQL 8 现代功能

```sql
WITH active_users AS (
    SELECT id, username, created_at FROM users WHERE status = 1
)
SELECT id, username,
       ROW_NUMBER() OVER (ORDER BY created_at, id) AS row_no
FROM active_users;
```

进阶内容还应包括递归 CTE、窗口函数、JSON、生成列、不可见索引和
`EXPLAIN ANALYZE`。CTE 提高可读性，但不保证自动更快。

经常筛选、关联或约束的稳定字段应优先建模为普通列，不要把全部业务结构塞入
JSON。

### 15.1 递归 CTE

```sql
WITH RECURSIVE sequence AS (
    SELECT 1 AS number
    UNION ALL
    SELECT number + 1
    FROM sequence
    WHERE number < 10
)
SELECT number FROM sequence;
```

递归 CTE 由锚点查询和递归查询组成，必须有可达的终止条件，并注意递归深度和
中间结果规模。

### 15.2 窗口函数

```sql
SELECT user_id, id, total_amount,
       ROW_NUMBER() OVER (
           PARTITION BY user_id
           ORDER BY created_at DESC, id DESC
       ) AS order_no,
       SUM(total_amount) OVER (
           PARTITION BY user_id
           ORDER BY created_at, id
       ) AS running_total
FROM orders;
```

窗口函数不会像 `GROUP BY` 那样把多行合并成一行，适合排名、累计和同组比较。
窗口内部排序仍可能产生较高成本，应查看执行计划。

### 15.3 JSON

```sql
CREATE TABLE events (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    payload JSON NOT NULL,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
);

INSERT INTO events(payload)
VALUES (JSON_OBJECT('type', 'login', 'user_id', 42));

SELECT payload->>'$.type' AS event_type
FROM events
WHERE JSON_EXTRACT(payload, '$.user_id') = 42;
```

直接对 JSON 路径过滤不一定高效。稳定路径可映射为生成列并建立索引：

```sql
ALTER TABLE events
ADD COLUMN event_type VARCHAR(32)
    GENERATED ALWAYS AS (payload->>'$.type') STORED,
ADD INDEX idx_events_type(event_type);
```

### 15.4 不可见索引

```sql
ALTER TABLE users ALTER INDEX idx_users_status_name INVISIBLE;
ALTER TABLE users ALTER INDEX idx_users_status_name VISIBLE;
```

不可见索引默认不参与优化器选择，但仍占空间并承担写维护成本。它适合在删除前
验证关键查询是否依赖该索引，不能代替完整回归测试。

### 15.5 通用表表达式的边界

CTE 主要改善结构和复用表达，不保证比子查询快。优化器可能合并或物化中间结果。
同一 SQL 改写前后必须使用真实数据执行 `EXPLAIN ANALYZE`。

## 16. C++ 性能测试与可观测性

测试必须记录数据规模、分布、MySQL 版本、配置、缓存状态、SQL、参数、执行
计划、并发数和连接池大小。结果至少包含平均值、P95、P99 和错误率。

必做对比实验：

1. 单条插入与多值批量插入；
2. 自动提交与受控批量事务；
3. 有无索引、回表与覆盖索引；
4. OFFSET 与游标分页；
5. 不同连接池大小；
6. 普通查询与锁等待查询。

C++ 服务应记录连接等待时间、池内连接状态、SQL 耗时、超时、死锁、重试、
返回行数和连接重建次数。

### 16.1 测量单次操作

```cpp
const auto started = std::chrono::steady_clock::now();
try {
    repository.findUserById(userId);
    metrics.recordSuccess(
        std::chrono::steady_clock::now() - started);
} catch (...) {
    metrics.recordFailure(
        std::chrono::steady_clock::now() - started);
    throw;
}
```

使用 `steady_clock` 测量耗时，避免系统时间调整影响。不要在热路径同步写大量日志，
否则测到的可能是日志 I/O。

### 16.2 百分位数

平均值会掩盖尾部延迟。假设 99 次查询 1 ms、1 次查询 1 s，平均值约 11 ms，
但用户仍会遇到明显卡顿。至少记录 P50、P95、P99、最大值和错误率。

### 16.3 区分连接等待与 SQL 耗时

```text
请求总耗时
├── 获取连接等待
├── SQL 发送与服务端执行
├── 结果传输和行映射
└── 业务计算
```

只记录 Repository 总耗时无法判断是否该增加索引、调整池大小或优化映射。

### 16.4 基准测试步骤

1. 固定代码版本、配置和硬件；
2. 生成足够规模、接近真实分布的数据；
3. 预热客户端、连接池和 Buffer Pool；
4. 运行多轮并丢弃明显的启动异常值；
5. 记录吞吐、延迟、错误和数据库指标；
6. 每次只修改一个主要变量；
7. 恢复基线并复测，确认结果可重复。

### 16.5 慢查询关联

应用日志应包含请求 ID、操作名、SQL 模板标识、耗时和错误码，但不记录敏感参数。
数据库侧通过 digest 聚合相同模板，再结合时间窗口定位问题。

```sql
SELECT digest_text, count_star, avg_timer_wait, max_timer_wait
FROM performance_schema.events_statements_summary_by_digest
ORDER BY sum_timer_wait DESC
LIMIT 10;
```

### 16.6 连接池压测判读

逐步增加并发时观察：

- 吞吐是否继续增长；
- 获取连接等待是否上升；
- 数据库 `Threads_running` 是否持续过高；
- 锁等待和死锁是否增加；
- P99 是否在吞吐停止增长前就恶化。

最佳池大小通常位于吞吐接近平台、尾延迟尚未失控的位置，而不是允许的最大连接数。

## 17. 安全配置

应用不使用 root。迁移账户可以拥有 DDL 权限，运行账户只保留必要的 DML 权限。

```sql
CREATE USER 'learning_app'@'localhost'
IDENTIFIED BY 'ReplaceWithStrongPassword';

GRANT SELECT, INSERT, UPDATE, DELETE
ON mysql_learning.*
TO 'learning_app'@'localhost';
```

实际密码不能照搬示例，也不能写入源码。远程连接应使用 TLS 并验证证书。值使用
Prepared Statement；标识符使用枚举白名单；分页、批量和查询范围都设置上限。

### 17.1 从环境变量读取密码

```cpp
const char* password = std::getenv("MYSQL_PASSWORD");
if (password == nullptr || *password == '\0') {
    throw std::runtime_error("MYSQL_PASSWORD is not set");
}
```

错误信息只说明变量缺失，不能输出变量内容。本地 `.env` 必须被 `.gitignore`
忽略；生产环境使用部署平台的秘密管理能力。

### 17.2 分离迁移账户和运行账户

```text
migration_user：CREATE、ALTER、INDEX 等受控 DDL
learning_app：SELECT、INSERT、UPDATE、DELETE
monitor_user：读取必要的状态和性能视图
```

应用进程被攻破时，运行账户没有 DROP、ALTER 和用户管理权限，可缩小影响范围。

### 17.3 TLS 配置思路

远程连接应配置 CA，并启用服务器身份校验。客户端选项必须在连接前设置。证书、
私钥和密码都不能提交到仓库。部署后应通过会话状态确认实际使用了加密，而不是
只确认“配置项没有报错”。

```sql
SHOW SESSION STATUS LIKE 'Ssl_cipher';
```

### 17.4 动态 SQL 白名单

```cpp
enum class SortField { Id, CreatedAt, Username };

std::string_view toSql(SortField field) {
    switch (field) {
    case SortField::Id: return "id";
    case SortField::CreatedAt: return "created_at";
    case SortField::Username: return "username";
    }
    throw std::logic_error("unknown sort field");
}
```

排序方向也使用枚举。不能通过删除引号或正则替换把任意用户输入“清洗”成标识符。

### 17.5 资源限制

对以下输入设置上限：

- 页大小和最大翻页深度；
- 批量插入条数；
- 搜索字符串长度；
- 可选择的排序字段；
- 导出行数；
- 单请求允许执行的数据库操作数量。

参数化只能防注入，不能防止合法但昂贵的查询。

### 17.6 日志脱敏

不得记录密码、认证 Token、完整身份证号、银行卡号和完整连接串。必要时只记录
哈希、长度、末尾少量字符或内部对象 ID，并保证这些信息确实有排障价值。

### 17.7 权限复核

```sql
SHOW GRANTS FOR 'learning_app'@'localhost';
SELECT user, host FROM mysql.user ORDER BY user, host;
```

定期删除不用的账户和宽泛主机来源。修改权限后用实际应用账户重新连接验证，
不要只看管理员会话中的 `GRANT` 输出。

## 18. 集成测试与故障实验

测试使用独立数据库和最小权限账户，通过迁移创建结构，通过 fixture 或 seed
生成数据，不依赖开发者机器上的旧数据。

必须验证：

- Prepared Statement 的正常值、`NULL`、超长值和攻击输入；
- 唯一键、外键及业务约束冲突；
- 事务成功、失败和异常回滚；
- 并发更新、锁等待、死锁和有限重试；
- 连接池耗尽和获取超时；
- MySQL 重启后的连接淘汰与恢复；
- 深分页、大结果集和慢查询优化；
- 迁移成功、失败和恢复。

推荐验收顺序：

```text
编译告警检查
→ 单元测试
→ MySQL 集成测试
→ 并发测试
→ 故障注入
→ 性能基线
→ 安全检查
→ 文档复核
```

### 18.1 测试数据库准备

```bash
mysql -u root -p -e \
  "CREATE DATABASE mysql_learning_test CHARACTER SET utf8mb4"
mysql -u root -p mysql_learning_test \
  < sql/migrations/V001__create_users.sql
mysql -u root -p mysql_learning_test \
  < sql/migrations/V002__add_user_status.sql
```

测试账户只获得测试库权限。命令中的 `-p` 不直接跟密码，避免进入历史和进程列表。

### 18.2 事务回滚测试

测试先读取两个余额，执行转账并在第二步故意制造约束错误，随后断言两个余额都
没有变化。只检查函数抛异常不够，还要检查数据库最终状态。

```text
Arrange：创建两个账户并记录余额
Act：扣款成功，入账失败
Assert：事务回滚，余额和日志均符合契约
```

### 18.3 并发测试

使用两个独立连接和同步屏障控制执行顺序，不能依赖 `sleep` 猜测并发时机：

```text
线程 A 开启事务并锁定 id=1
线程 B 等待屏障后尝试更新 id=1
主测试确认 B 正在等待
A 提交或回滚
确认 B 的结果和耗时
```

### 18.4 死锁测试

两个线程按相反顺序锁定两行，并用屏障保证都取得第一把锁后再请求第二把锁。
断言其中一个事务收到死锁错误，重试策略最终成功或在次数耗尽后明确失败。

### 18.5 连接池耗尽

池大小设为 2，同时借出两条连接且暂不归还，第三次获取使用很短的测试超时。
断言：

- 第三次获取在期限附近失败；
- 错误类型是 PoolTimeout；
- 归还一条连接后可以再次获取；
- 指标中的超时计数增加；
- 没有额外创建超过上限的连接。

### 18.6 服务重启实验

仅在本地测试环境：

```bash
sudo service mysql stop
sudo service mysql start
```

观察旧连接首次使用时的错误、连接池是否淘汰、后续请求是否取得新连接。不要把
该命令用于共享或生产数据库。

### 18.7 SQL 注入测试

把以下字符串作为普通参数绑定，而不是作为 SQL 运行：

```text
' OR 1=1 --
alice@example.com' UNION SELECT ...
```

断言它们只作为字面值匹配不到记录，表结构和其他数据没有变化。还要测试动态排序
字段拒绝白名单外输入。

### 18.8 性能回归测试

为关键 Repository 操作保存测试数据规模、并发数和可接受阈值。阈值留出环境
波动空间，关注数量级回退，避免把不稳定的微秒差异变成持续误报。

### 18.9 清理策略

每个测试可以在事务中运行并回滚，但涉及 DDL、连接中断或多连接可见性的场景
需要独立清理。测试失败后也必须能够删除临时数据，且不能误删开发库。

### 18.10 验收清单

- 编译使用 `-Wall -Wextra -pedantic`；
- AddressSanitizer 或 Valgrind 未发现资源泄漏；
- 错误日志中没有密码和敏感参数；
- 所有连接最终归还或关闭；
- 事务失败路径验证了数据库状态；
- 故障恢复没有无限重试；
- 性能结论附带数据规模和执行计划。

## 19. 推荐学习顺序

| 阶段 | 章节 | 学习成果 |
| --- | --- | --- |
| 数据库原理 | 0～3、7～9 | 能解释计划、索引、锁和 InnoDB |
| 数据库对象 | 4～6、15 | 能维护视图、存储程序、触发器和 MySQL 8 查询 |
| C++ 工程化 | 10～14 | 能安全封装 Statement、事务和连接池 |
| 生产验证 | 16～18 | 能测量性能、落实安全并验证故障恢复 |

先完成 Prepared Statement 和 RAII，再实现事务包装，最后进入连接池。不要在
资源生命周期和错误模型尚未稳定时过早增加并发。

### 阶段练习一：数据库原理

1. 为订单列表设计联合索引；
2. 使用 `EXPLAIN ANALYZE` 比较优化前后；
3. 用两会话复现行锁等待；
4. 对比 RC 和 RR 下的快照读；
5. 解释 Redo、Undo 和 Binlog 的职责。

完成标准：能够根据证据解释“为什么慢”和“为什么被阻塞”，而不是只给出口诀。

### 阶段练习二：数据库对象

1. 创建只读统计视图；
2. 编写带 IN/OUT 参数的存储过程；
3. 创建并验证审计触发器；
4. 使用窗口函数生成用户内订单排名；
5. 为 JSON 稳定路径设计生成列索引。

完成标准：明确哪些逻辑适合数据库，哪些应留在 C++。

### 阶段练习三：C++ 工程化

1. 封装连接、Statement 和 ResultSet；
2. 使用 Prepared Statement 完成 CRUD；
3. 实现 Transaction 和有限死锁重试；
4. 实现有界连接池与 ConnectionLease；
5. 验证超时、断线和会话重置。

完成标准：所有资源路径无泄漏，错误分类稳定，连接不会带着未提交事务归还池中。

### 阶段练习四：生产验证

1. 建立性能基线；
2. 暴露连接池和 SQL 指标；
3. 创建最小权限运行账户；
4. 完成并发、死锁、断线和注入测试；
5. 编写故障记录和恢复结论。

完成标准：每个“已经优化”或“能够恢复”的结论都有可重复验证步骤。

## 20. 与黑马进阶篇的对应关系

| 黑马进阶篇 | 本文对应章节 |
| --- | --- |
| 体系结构与存储引擎 | 第 1 章 |
| 索引原理与使用 | 第 2 章 |
| SQL 优化 | 第 3、16 章 |
| 视图 | 第 4 章 |
| 存储过程与存储函数 | 第 5 章 |
| 触发器 | 第 6 章 |
| MySQL 锁 | 第 7、12 章 |
| InnoDB 引擎原理 | 第 8 章 |
| MySQL 管理 | 第 9 章 |

第 10～18 章是针对 Linux/C++ 后端开发补充的工程内容。
