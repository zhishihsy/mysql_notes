# 将正在运行的 MySQL 项目迁移到新服务器

本节使用以下占位环境：

- 旧 MySQL 服务器：`192.168.1.10`
- 新 MySQL 服务器：`192.168.1.20`
- 数据库名：`mywebserver`
- 应用程序：`WebServer`

## 1. `init.sql` 不能代替数据备份

`init.sql` 通常只包含 `CREATE DATABASE`、`CREATE TABLE` 等初始化语句，只能在新环境中创建一个**空数据库**。它不会自动包含旧服务器中已有的用户和业务记录。

迁移正在运行的项目时，应使用 `mysqldump` 导出表结构和已有数据。只在新服务器执行 `init.sql`，会得到有表但没有旧数据的空库。

## 2. 迁移前短暂停止 WebServer

先确认新服务器已经安装并启动 MySQL、新旧版本兼容、磁盘空间足够，并记下 WebServer 当前的数据库连接配置。

推荐选择业务较少的时间窗口，**短暂停止 WebServer**。如果导出之后旧库仍有新增写入，这些数据不会出现在备份文件中，切换后就可能丢失。

如果 WebServer 由 systemd 管理，可以执行：

```bash
sudo systemctl stop webserver
```

如果程序是手动运行的，应正常结束进程，避免强制终止正在处理的请求。

## 3. 从旧服务器导出数据库

先登录旧数据库服务器 `192.168.1.10`。使用能够读取 `mywebserver` 的账号执行：

```bash
mysqldump -u root -p --single-transaction --quick --databases mywebserver > mywebserver_backup.sql
```

如果当前登录用户和默认配置已经指定，也可以使用简洁形式：

```bash
mysqldump --single-transaction --quick --databases mywebserver > mywebserver_backup.sql
```

参数含义：

- `--single-transaction`：对 InnoDB 表生成一致性快照，减少锁表影响。
- `--quick`：逐行读取并写出，避免大表一次占用过多内存。
- `--databases mywebserver`：同时导出创建、选择数据库的语句。

不要把 MySQL 密码写进源码或命令。让 `-p` 提示输入，或使用 `MYSQL_PASSWORD`、本地忽略的 `.env`。

检查备份文件确实存在且不为空：

```bash
ls -lh mywebserver_backup.sql
```

然后把备份文件安全复制到能够连接新服务器的机器。

## 4. 导入到新服务器

将备份导入新 MySQL 服务器 `192.168.1.20`：

```bash
mysql -h 192.168.1.20 -u root -p < mywebserver_backup.sql
```

因为导出时使用了 `--databases mywebserver`，备份中通常已包含 `CREATE DATABASE` 和 `USE mywebserver`，不需要预先执行 `init.sql`。

如果新服务器已有同名数据库，应先确认其中是否有需要保留的数据，不要在没有备份时直接覆盖或删除。

## 5. 对比验证旧库和新库

导入成功不代表迁移一定完整。切换 WebServer 前，分别连接旧库和新库：

```bash
mysql -h 192.168.1.10 -u root -p mywebserver
mysql -h 192.168.1.20 -u root -p mywebserver
```

在两边执行相同的检查。下面以 `users` 表为例，实际使用时替换为项目中的关键表：

```sql
SELECT COUNT(*) FROM users;
SHOW CREATE TABLE users;
SHOW INDEX FROM users;
```

项目有多张关键表时，应逐张执行 `COUNT(*)`，并对比表结构、索引、字符集、外键以及最新业务记录。

## 6. 为 WebServer 创建最小权限用户

不要让 WebServer 使用 `root`。下方密码是教学占位符，不是真实密码；执行时应换成强密码，并通过 `MYSQL_PASSWORD` 或本地忽略的 `.env` 提供给应用。

#### WebServer 与 MySQL 在同一台机器

在新数据库服务器执行：

```sql
CREATE USER 'webserver'@'localhost'
IDENTIFIED BY 'ReplaceWithStrongPassword';

GRANT SELECT, INSERT
ON mywebserver.*
TO 'webserver'@'localhost';

SHOW GRANTS FOR 'webserver'@'localhost';
```

`localhost` 表示只允许新服务器本机的 WebServer 登录。

#### WebServer 与 MySQL 在不同机器

假设远程 WebServer 的 IP 是 `192.168.1.30`，在新数据库服务器执行：

```sql
CREATE USER 'webserver'@'192.168.1.30'
IDENTIFIED BY 'ReplaceWithStrongPassword';

GRANT SELECT, INSERT
ON mywebserver.*
TO 'webserver'@'192.168.1.30';

SHOW GRANTS FOR 'webserver'@'192.168.1.30';
```

优先填写 WebServer 的准确 IP，不要随意使用 `'%'` 开放给所有来源。如果应用确实需要修改或删除数据，再确认后增加 `UPDATE`、`DELETE` 权限。

## 7. 修改环境变量并重启

把 WebServer 的连接配置切换到新服务器：

```bash
export MYSQL_HOST=192.168.1.20
export MYSQL_PORT=3306
export MYSQL_DATABASE=mywebserver
export MYSQL_USER=webserver
export MYSQL_PASSWORD
```

`MYSQL_PASSWORD` 应从安全环境或本地忽略的 `.env` 注入，不要把真实密码写入源码或提交到 Git。

修改后重启并检查状态：

```bash
sudo systemctl restart webserver
sudo systemctl status webserver
```

同时查看日志，确认没有连接被拒绝、用户无权限或数据库不存在等错误。

## 8. 验证应用和新数据库

1. 使用迁移前已有的旧用户登录，确认旧账户和原有数据可用。
2. 注册一个新用户，确认 WebServer 能向新库执行 `INSERT`。
3. 直接连接新数据库，确认新用户已经写入。

```sql
USE mywebserver;

SELECT id, username, created_at
FROM users
ORDER BY id DESC
LIMIT 5;
```

还应测试项目的核心页面或接口，并再次核对关键表的记录数。

## 9. 保留旧库和回滚风险

迁移完成后不要立即删除、清空或改造旧库。先保留一段观察期，并确保 WebServer 不再向旧库写入。

如果新库出现问题，可以把 `MYSQL_HOST` 改回 `192.168.1.10` 并重启 WebServer，但必须注意：

- 切换到新库后产生的新数据不会自动回到旧库。
- 新库已经接受注册等写入时，直接回滚会丢失这些新数据。
- 回滚前应停止 WebServer，评估并同步新库新增的数据。
- 新旧数据库不能同时接受业务写入，否则数据会分叉且难以合并。

所以，保留旧库只是提供恢复入口，并不代表能够无风险地随时切回。

## 10. 真正不停服迁移

真正不停服迁移通常需要 MySQL 主从复制、GTID 复制或其他增量同步方案，让新库持续接收旧库的变更；确认同步追平后，再短暂冻结写入并切换连接。这还涉及复制账号、网络安全、版本兼容、监控和回滚等工作。

对于学习项目，优先采用“停止 WebServer → 导出 → 导入 → 验证 → 切换 → 重启”的短暂停服方案，步骤更简单，也更容易保证数据一致。
