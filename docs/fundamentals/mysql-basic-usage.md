# MySQL 简单用法

本文整理 MySQL 的常用基础操作，适合作为入门笔记和日常速查。

> 示例中的数据库名、表名和用户名可按实际情况修改。执行 `UPDATE`、`DELETE`、`DROP` 前，请先确认操作范围并做好备份。

## 1. MySQL 基础概念

- **数据库（Database）**：按照一定结构组织和保存数据的集合。
- **表（Table）**：保存数据的基本单位，由行和列组成。
- **字段（Column）**：表中的一列，描述数据的某项属性。
- **记录（Row）**：表中的一行，表示一条完整数据。
- **主键（Primary Key）**：唯一标识一条记录，不能重复或为 `NULL`。
- **外键（Foreign Key）**：用于建立两张表之间的关联。
- **索引（Index）**：用于提高查询速度的数据结构。

| 分类 | 作用 | 常见命令 |
| --- | --- | --- |
| DDL | 定义数据库和表结构 | `CREATE`、`ALTER`、`DROP` |
| DML | 新增、修改和删除数据 | `INSERT`、`UPDATE`、`DELETE` |
| DQL | 查询数据 | `SELECT` |
| DCL | 管理用户和权限 | `GRANT`、`REVOKE` |
| TCL | 管理事务 | `COMMIT`、`ROLLBACK` |

### 1.1 关系型数据库的数据模型

关系型数据库使用二维表保存数据：列描述实体的属性，行表示一条实体记录。
表之间通过键建立联系：

- **一对一**：一条用户记录对应一条用户详情，可让两张表使用相同主键，或在外键上增加唯一约束。
- **一对多**：一个部门对应多名员工，在“多”的一方保存部门外键。
- **多对多**：学生可以选多门课程，课程也可被多名学生选择，需要使用中间表保存两边的主键。

关系模型通常还包括以下概念：

- **候选键**：能够唯一标识记录的一个或一组字段。
- **主键**：从候选键中选出的主要标识，不允许为 `NULL`。
- **外键**：引用另一张表的主键或唯一键，用于维护引用完整性。
- **域**：某一列允许出现的值的集合，由数据类型、长度和约束共同决定。

### 1.2 SQL 通用语法

- SQL 关键字不区分大小写，示例统一使用大写关键字以提高可读性。
- 语句通常以分号 `;` 结束；空格和换行可用于排版。
- 数据库名、表名和字段名需要避免与关键字冲突，必要时使用反引号，例如 `` `order` ``。
- 字符串和日期字面量使用单引号，例如 `'Alice'`、`'2026-10-02'`。
- 单行注释可以使用 `-- ` 或 `#`，多行注释使用 `/* ... */`。
- MySQL 默认在字符串比较中是否区分大小写取决于所用字符集和排序规则。

## 2. 连接与退出 MySQL

### 2.1 安装、启动与服务状态

在 Ubuntu/WSL 中安装服务器和客户端：

```bash
sudo apt update
sudo apt install mysql-server mysql-client
```

启动、停止、重启并查看服务状态：

```bash
sudo service mysql start
sudo service mysql stop
sudo service mysql restart
sudo service mysql status
```

不同发行版也可能使用 `systemctl status mysql`。确认客户端版本：

```bash
mysql --version
```

首次安装后应完成管理员账号配置，并按实际部署方式执行安全加固。不要把密码
写入脚本或源码；本项目的程序通过 `MYSQL_PASSWORD` 环境变量读取密码。

### 2.2 命令行连接

登录 MySQL：

```bash
mysql -u root -p
```

指定主机、端口和数据库：

```bash
mysql -h 127.0.0.1 -P 3306 -u root -p database_name
```

为了避免密码出现在命令历史中，不建议直接把密码写在 `-p` 后面。

查看连接、用户和当前数据库：

```sql
STATUS;
SELECT USER(), CURRENT_USER(), DATABASE();
```

退出 MySQL：

```sql
EXIT;
```

也可以使用 `QUIT;`。

### 2.3 使用 DataGrip 等图形化客户端

新建 MySQL 数据源时，至少需要填写主机、端口、用户名、密码和默认数据库。
本机常见配置是 `127.0.0.1:3306`。首次连接时客户端可能提示下载 MySQL
驱动；连接测试成功后再保存数据源。使用图形化工具仍应注意：

- 在执行 SQL 前确认当前数据源和数据库，避免误操作其他环境。
- 不要把生产密码提交到项目配置文件。
- 更新或删除数据前，先用相同 `WHERE` 条件查询影响范围。
- 客户端展示的表格只是查询结果，最终执行的仍是 SQL 语句。

## 3. 数据库操作

```sql
-- 查看数据库
SHOW DATABASES;

-- 创建数据库
CREATE DATABASE IF NOT EXISTS learning_db
CHARACTER SET utf8mb4
COLLATE utf8mb4_unicode_ci;

-- 选择数据库
USE learning_db;

-- 查看当前数据库
SELECT DATABASE();

-- 删除数据库
DROP DATABASE IF EXISTS learning_db;
```

> 删除数据库会同时删除其中的表和数据，一般无法直接恢复。

## 4. 表结构操作

查看数据表：

```sql
SHOW TABLES;
```

创建表：

```sql
CREATE TABLE users (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(50) NOT NULL,
    email VARCHAR(100) UNIQUE,
    age INT UNSIGNED,
    status TINYINT NOT NULL DEFAULT 1,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
);
```

常用字段类型：

| 类型 | 用途示例 | 说明 |
| --- | --- | --- |
| `TINYINT`、`INT`、`BIGINT` | 状态、数量、编号 | 可配合 `UNSIGNED` 表示非负数 |
| `DECIMAL(10,2)` | 金额等精确小数 | 总位数 10，小数位数 2 |
| `FLOAT`、`DOUBLE` | 允许近似值的科学计算 | 不适合精确金额 |
| `CHAR(n)` | 固定长度编码 | 长度固定，不足时补齐 |
| `VARCHAR(n)` | 用户名等变长字符串 | `n` 是允许的最大字符数 |
| `TEXT` | 较长文本 | 适合较长的非结构化内容 |
| `DATE` | 日期 | 格式通常为 `YYYY-MM-DD` |
| `TIME` | 时间或时长 | 格式通常为 `HH:MM:SS` |
| `DATETIME` | 日期和时间 | 不随会话时区自动转换 |
| `TIMESTAMP` | 时间戳 | 存储和读取会受会话时区影响 |
| `JSON` | JSON 文档 | MySQL 会校验 JSON 格式 |

字段类型应按实际范围和业务语义选择。电话号码、证件号即使只包含数字，通常
也应使用字符串类型，因为它们不参与算术运算，并且可能包含前导零。

查看表结构：

```sql
DESC users;
SHOW CREATE TABLE users;
```

修改表：

```sql
-- 添加字段
ALTER TABLE users ADD COLUMN phone VARCHAR(20);

-- 修改字段类型
ALTER TABLE users MODIFY COLUMN phone VARCHAR(30);

-- 修改字段名称和类型
ALTER TABLE users CHANGE COLUMN phone mobile VARCHAR(30);

-- 删除字段
ALTER TABLE users DROP COLUMN mobile;

-- 修改表名
RENAME TABLE users TO app_users;
```

清空或删除表：

```sql
TRUNCATE TABLE users;
DROP TABLE IF EXISTS users;
```

## 5. 数据增删改查

### 5.1 新增数据

插入一条记录：

```sql
INSERT INTO users (username, email, age)
VALUES ('张三', 'zhangsan@example.com', 20);
```

批量插入：

```sql
INSERT INTO users (username, email, age)
VALUES
    ('李四', 'lisi@example.com', 22),
    ('王五', 'wangwu@example.com', 25);
```

建议明确写出字段名，避免字段顺序或数量不匹配。

### 5.2 查询数据

```sql
-- 查询全部字段
SELECT * FROM users;

-- 查询指定字段
SELECT id, username, email FROM users;

-- 条件查询
SELECT * FROM users WHERE age >= 20 AND status = 1;

-- 排序：ASC 升序，DESC 降序
SELECT * FROM users ORDER BY age DESC, id ASC;

-- 分页：从第 0 条开始，取 10 条
SELECT * FROM users ORDER BY id LIMIT 10 OFFSET 0;

-- 去重
SELECT DISTINCT age FROM users;

-- 模糊查询
SELECT * FROM users WHERE username LIKE '张%';

-- 范围查询
SELECT * FROM users WHERE age BETWEEN 18 AND 25;

-- 集合查询
SELECT * FROM users WHERE id IN (1, 3, 5);

-- 空值判断
SELECT * FROM users WHERE email IS NULL;
SELECT * FROM users WHERE email IS NOT NULL;
```

`LIKE` 中 `%` 匹配任意数量的字符，`_` 匹配一个字符。`NULL` 不能使用 `= NULL` 或 `!= NULL` 判断。

### 5.3 修改数据

```sql
UPDATE users
SET age = 21, email = 'new@example.com'
WHERE id = 1;
```

批量修改：

```sql
UPDATE users
SET status = 0
WHERE age < 18;
```

执行 `UPDATE` 前，建议先用相同的 `WHERE` 条件执行 `SELECT`，确认受影响的数据。

### 5.4 删除数据

```sql
-- 删除指定记录
DELETE FROM users WHERE id = 1;

-- 删除全部记录
DELETE FROM users;
```

| 命令 | 删除内容 | 保留表结构 | 支持 `WHERE` |
| --- | --- | --- | --- |
| `DELETE` | 指定或全部记录 | 是 | 是 |
| `TRUNCATE` | 全部记录 | 是 | 否 |
| `DROP` | 整张表 | 否 | 否 |

## 6. 常用查询功能

常用条件运算符：

| 类型 | 运算符或写法 | 示例含义 |
| --- | --- | --- |
| 比较 | `=`、`<>`、`!=`、`>`、`>=`、`<`、`<=` | 比较两个值 |
| 范围 | `BETWEEN ... AND ...` | 包含两个边界 |
| 集合 | `IN (...)`、`NOT IN (...)` | 是否属于给定集合 |
| 模糊 | `LIKE`、`NOT LIKE` | `%` 匹配任意个字符，`_` 匹配一个字符 |
| 空值 | `IS NULL`、`IS NOT NULL` | 判断是否为 `NULL` |
| 逻辑 | `AND`、`OR`、`NOT` | 组合或取反条件 |

完整查询通常按以下顺序书写：

```sql
SELECT 字段或聚合表达式
FROM 表
WHERE 分组前条件
GROUP BY 分组字段
HAVING 分组后条件
ORDER BY 排序字段 ASC或DESC
LIMIT 起始位置, 返回条数;
```

聚合函数：

```sql
SELECT
    COUNT(*) AS user_count,
    MAX(age) AS max_age,
    MIN(age) AS min_age,
    AVG(age) AS avg_age,
    SUM(age) AS total_age
FROM users;
```

分组和分组过滤：

```sql
SELECT status, COUNT(*) AS user_count
FROM users
GROUP BY status
HAVING COUNT(*) >= 2;
```

- `WHERE` 在分组前过滤记录。
- `HAVING` 在分组后过滤聚合结果。

字段别名和条件表达式：

```sql
SELECT
    username AS name,
    CASE
        WHEN age < 18 THEN '未成年'
        WHEN age < 60 THEN '成年'
        ELSE '老年'
    END AS age_group
FROM users;
```

常用函数：

```sql
-- 字符串函数
SELECT CONCAT(username, ' <', email, '>') FROM users;
SELECT UPPER('mysql'), LOWER('MYSQL');
SELECT CHAR_LENGTH(username) FROM users;

-- 数值函数
SELECT ROUND(12.3456, 2), CEIL(3.2), FLOOR(3.8);

-- 日期函数
SELECT NOW(), CURDATE(), CURTIME();
SELECT DATE_FORMAT(NOW(), '%Y-%m-%d %H:%i:%s');

-- 空值处理
SELECT username, IFNULL(email, '未填写') AS email FROM users;

-- 更多字符串函数
SELECT CONCAT_WS('-', '2026', '10', '02');
SELECT SUBSTRING('MySQL', 1, 2), TRIM('  MySQL  ');
SELECT LPAD('7', 3, '0'), REPLACE('a-b-c', '-', '/');

-- 更多数值函数
SELECT ABS(-8), MOD(10, 3), RAND();

-- 日期计算和提取
SELECT YEAR(CURDATE()), MONTH(CURDATE()), DAY(CURDATE());
SELECT DATE_ADD(CURDATE(), INTERVAL 7 DAY);
SELECT DATEDIFF('2026-10-10', '2026-10-02');

-- 流程控制函数
SELECT IF(age >= 18, '成年', '未成年') FROM users;
SELECT IFNULL(email, '未填写') FROM users;
SELECT CASE status
           WHEN 1 THEN '启用'
           WHEN 0 THEN '停用'
           ELSE '未知'
       END
FROM users;
```

函数可能在每一行上执行，也可能对一组数据进行聚合。对字段套用函数有时会让
已有索引无法直接用于检索；数据量较大时应结合执行计划判断。

## 7. 多表查询

常见表关系包括一对一、一对多和多对多。多对多关系需要中间表，例如
`student_courses(student_id, course_id)`；通常把两列共同设为主键或唯一键，
避免同一关系重复出现。

假设存在部门表和员工表：

```sql
CREATE TABLE departments (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    name VARCHAR(50) NOT NULL
);

CREATE TABLE employees (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    name VARCHAR(50) NOT NULL,
    department_id BIGINT UNSIGNED,
    FOREIGN KEY (department_id) REFERENCES departments(id)
);
```

内连接，只返回两张表中能够匹配的数据：

```sql
SELECT e.id, e.name, d.name AS department_name
FROM employees AS e
INNER JOIN departments AS d ON e.department_id = d.id;
```

内连接也可以写成隐式连接，但显式 `JOIN ... ON` 更容易区分连接条件与筛选条件：

```sql
SELECT e.name, d.name AS department_name
FROM employees AS e, departments AS d
WHERE e.department_id = d.id;
```

左连接，返回左表全部数据及右表匹配的数据：

```sql
SELECT e.id, e.name, d.name AS department_name
FROM employees AS e
LEFT JOIN departments AS d ON e.department_id = d.id;
```

右连接，返回右表全部数据及左表匹配的数据：

```sql
SELECT e.id, e.name, d.name AS department_name
FROM employees AS e
RIGHT JOIN departments AS d ON e.department_id = d.id;
```

自连接用不同别名把同一张表当作两张表使用。假设员工表有 `manager_id`：

```sql
SELECT e.name AS employee_name, m.name AS manager_name
FROM employees AS e
LEFT JOIN employees AS m ON e.manager_id = m.id;
```

`UNION` 将结构兼容的查询结果纵向合并并去重，`UNION ALL` 保留重复行且通常
开销更小：

```sql
SELECT username AS name FROM users WHERE status = 1
UNION ALL
SELECT name FROM employees;
```

参与联合的各个查询应返回相同数量的列，对应列的数据类型应兼容。结果列名
取自第一个查询。

子查询：

```sql
SELECT *
FROM employees
WHERE department_id = (
    SELECT id FROM departments WHERE name = '技术部'
);
```

按子查询结果形态，可分为：

```sql
-- 标量子查询：返回一行一列，可配合 =、>、< 等比较
SELECT * FROM employees
WHERE department_id = (SELECT id FROM departments WHERE name = '技术部');

-- 列子查询：返回一列多行，可配合 IN、ANY、ALL
SELECT * FROM employees
WHERE department_id IN (SELECT id FROM departments WHERE name LIKE '%部');

-- 行子查询：返回一行多列，与一组字段整体比较
SELECT * FROM users
WHERE (age, status) = (
    SELECT age, status FROM users WHERE id = 1
);

-- 表子查询：返回多行多列，作为临时结果参与查询
SELECT recent_users.username
FROM (
    SELECT id, username FROM users ORDER BY id DESC LIMIT 10
) AS recent_users;
```

按与外层查询的关系，又可分为非关联子查询和关联子查询。关联子查询会引用外层
行，可以使用 `EXISTS` 判断是否存在匹配记录：

```sql
SELECT d.id, d.name
FROM departments AS d
WHERE EXISTS (
    SELECT 1
    FROM employees AS e
    WHERE e.department_id = d.id
);
```

`employees AS e` 中的 `e` 是表别名，可以减少重复书写，并明确字段属于哪张表。`AS` 可以省略。

## 8. 约束与索引

约束用于保证数据的正确性和一致性。除了主键、唯一、非空、默认值和外键，
MySQL 8.0 还支持生效的 `CHECK` 检查约束：

```sql
CREATE TABLE products (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    name VARCHAR(100) NOT NULL,
    price DECIMAL(10, 2) NOT NULL CHECK (price >= 0),
    sku VARCHAR(40) NOT NULL UNIQUE,
    status TINYINT NOT NULL DEFAULT 1,
    CONSTRAINT chk_product_status CHECK (status IN (0, 1))
);
```

一个表可以只有一个主键约束，但主键可以包含多列；一个表可以有多个唯一约束。
`UNIQUE` 列是否允许多个 `NULL` 与数据库实现有关，MySQL 允许出现多个 `NULL`。

常用约束：

```sql
CREATE TABLE accounts (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(50) NOT NULL UNIQUE,
    balance DECIMAL(10, 2) NOT NULL DEFAULT 0.00,
    department_id BIGINT UNSIGNED,
    CONSTRAINT fk_account_department
        FOREIGN KEY (department_id) REFERENCES departments(id)
);
```

- `PRIMARY KEY`：主键约束。
- `UNIQUE`：值不能重复。
- `NOT NULL`：值不能为空。
- `DEFAULT`：设置默认值。
- `FOREIGN KEY`：建立表之间的引用关系。

外键可以指定父表记录被更新或删除时的行为：

```sql
CREATE TABLE employee_profiles (
    employee_id BIGINT UNSIGNED PRIMARY KEY,
    bio VARCHAR(255),
    CONSTRAINT fk_profile_employee
        FOREIGN KEY (employee_id) REFERENCES employees(id)
        ON UPDATE CASCADE
        ON DELETE CASCADE
);
```

| 行为 | 含义 |
| --- | --- |
| `RESTRICT` | 存在引用记录时拒绝更新或删除父表记录 |
| `NO ACTION` | 在 MySQL 中效果通常与 `RESTRICT` 相同 |
| `CASCADE` | 把父表键的更新或删除传播到子表 |
| `SET NULL` | 把子表外键设为 `NULL`，外键列必须允许 `NULL` |
| `SET DEFAULT` | 设为默认值；InnoDB 当前不支持此动作 |

给已有表添加和删除外键：

```sql
ALTER TABLE employees
ADD CONSTRAINT fk_employee_department
FOREIGN KEY (department_id) REFERENCES departments(id)
ON DELETE SET NULL;

ALTER TABLE employees DROP FOREIGN KEY fk_employee_department;
```

外键能在数据库层维护一致性，但也会影响写入顺序和删除策略。实际项目中应明确
选择行为，避免在不了解影响范围时使用级联删除。

索引操作：

```sql
-- 普通索引
CREATE INDEX idx_users_age ON users(age);

-- 联合索引
CREATE INDEX idx_users_status_age ON users(status, age);

-- 唯一索引
CREATE UNIQUE INDEX uk_users_email ON users(email);

-- 查看索引
SHOW INDEX FROM users;

-- 删除索引
DROP INDEX idx_users_age ON users;
```

索引可以提高查询速度，但会占用空间，并增加新增、修改和删除数据时的维护成本。

## 9. 事务基础

事务用于保证一组操作要么全部成功，要么全部失败。
默认情况下 MySQL 开启自动提交，可以查看或修改当前会话设置：

```sql
SELECT @@autocommit;
SET autocommit = 0;
```

也可以显式使用 `START TRANSACTION` 开始一次事务。只修改当前会话的
`autocommit` 更容易控制影响范围；使用完毕后应恢复需要的设置。

事务具有 ACID 四个特性：

- **原子性（Atomicity）**：事务中的操作是不可分割的整体，要么全部完成，要么全部回滚。
- **一致性（Consistency）**：事务完成后，数据必须满足预先定义的约束和业务规则。
- **隔离性（Isolation）**：并发事务的中间状态彼此隔离，隔离程度由隔离级别决定。
- **持久性（Durability）**：事务提交后，结果应被可靠保存，即使系统故障也不应丢失。

```sql
START TRANSACTION;

UPDATE accounts
SET balance = balance - 100.00
WHERE id = 1;

UPDATE accounts
SET balance = balance + 100.00
WHERE id = 2;

COMMIT;
```

如果执行过程中发现异常，可以撤销尚未提交的修改：

```sql
ROLLBACK;
```

常用存储引擎中，`InnoDB` 支持事务。

### 9.1 并发事务问题

| 问题 | 说明 |
| --- | --- |
| 脏读 | 一个事务读到另一个尚未提交事务修改的数据 |
| 不可重复读 | 同一事务两次读取同一行，值因其他事务提交更新而不同 |
| 幻读 | 同一事务按相同条件两次查询，返回的行集合因其他事务插入或删除而不同 |
| 丢失更新 | 两个事务基于旧值更新，后一次写入覆盖前一次结果 |

隔离级别主要约束读取行为；避免丢失更新通常还需使用原子更新、锁或乐观并发
控制。例如 `SET balance = balance - 100` 比先读出余额再在应用中计算更安全。

### 9.2 事务隔离级别

SQL 标准定义四种隔离级别。隔离越强，并发读写之间需要的协调通常越多：

| 隔离级别 | 脏读 | 不可重复读 | 幻读 |
| --- | --- | --- | --- |
| `READ UNCOMMITTED` | 可能 | 可能 | 可能 |
| `READ COMMITTED` | 避免 | 可能 | 可能 |
| `REPEATABLE READ` | 避免 | 避免 | 标准定义中可能 |
| `SERIALIZABLE` | 避免 | 避免 | 避免 |

InnoDB 默认使用 `REPEATABLE READ`，并通过 MVCC 和锁机制处理一致性读取及
许多幻读场景。具体行为还会受快照读、当前读、索引和锁范围影响。

查看当前隔离级别：

```sql
SELECT @@transaction_isolation;
```

设置下一次事务或当前会话的隔离级别：

```sql
SET TRANSACTION ISOLATION LEVEL READ COMMITTED;
SET SESSION TRANSACTION ISOLATION LEVEL REPEATABLE READ;
```

事务中还可以创建保存点，以便只撤销后续的一部分操作：

```sql
START TRANSACTION;
UPDATE accounts SET balance = balance - 100 WHERE id = 1;
SAVEPOINT after_debit;
UPDATE accounts SET balance = balance + 100 WHERE id = 2;
ROLLBACK TO SAVEPOINT after_debit;
COMMIT;
```

`CREATE TABLE`、`ALTER TABLE` 等部分 DDL 会触发隐式提交，不应假设所有 SQL
都能通过 `ROLLBACK` 撤销。

## 10. 用户与权限基础

以下操作通常需要管理员权限。

```sql
-- 创建用户
CREATE USER 'app_user'@'localhost'
IDENTIFIED BY 'ReplaceWithStrongPassword';

-- 授予指定数据库的读写权限
GRANT SELECT, INSERT, UPDATE, DELETE
ON learning_db.*
TO 'app_user'@'localhost';

-- 查看权限
SHOW GRANTS FOR 'app_user'@'localhost';

-- 撤销权限
REVOKE INSERT, UPDATE, DELETE
ON learning_db.*
FROM 'app_user'@'localhost';

-- 删除用户
DROP USER 'app_user'@'localhost';
```

生产环境应遵循最小权限原则，不要随意授予 `ALL PRIVILEGES`。

## 11. 数据导入与备份

以下命令在系统终端中执行，而不是在 MySQL 提示符中执行。

导入 SQL 文件：

```bash
mysql -u root -p learning_db < backup.sql
```

如果已经进入 MySQL，可以使用：

```sql
SOURCE /path/to/backup.sql;
```

备份数据库：

```bash
mysqldump -u root -p learning_db > backup.sql
```

备份多个或全部数据库：

```bash
mysqldump -u root -p --databases db_one db_two > backup.sql
mysqldump -u root -p --all-databases > all_backup.sql
```

恢复数据：

```bash
mysql -u root -p learning_db < backup.sql
```

恢复前应确认目标数据库、字符集和备份文件是否正确。

## 12. 常见问题与注意事项

### 忘记添加 `WHERE`

下面的语句会修改表中的所有记录：

```sql
UPDATE users SET status = 0;
```

修改或删除前，先使用相同条件查询并确认数据：

```sql
SELECT * FROM users WHERE id = 1;
UPDATE users SET status = 0 WHERE id = 1;
```

### 中文乱码

创建数据库时建议使用 `utf8mb4`。查看数据库字符集：

```sql
SHOW CREATE DATABASE learning_db;
```

### 字段类型选择

- 金额优先使用 `DECIMAL`，不要使用浮点类型保存需要精确计算的金额。
- 短字符串使用 `VARCHAR`，长文本可以使用 `TEXT`。
- 根据数据范围选择合适的整数类型。
- 日期和时间应使用日期类型，而不是普通字符串。

### `NULL` 的处理

- `NULL` 表示未知或缺失，不等同于 `0` 或空字符串。
- 使用 `IS NULL` 和 `IS NOT NULL` 判断。
- 可以通过 `IFNULL` 或 `COALESCE` 提供替代值。

### `SELECT` 的逻辑执行顺序

```text
FROM / JOIN
WHERE
GROUP BY
HAVING
SELECT
DISTINCT
ORDER BY
LIMIT
```

这是逻辑处理顺序，不一定等于数据库内部的实际执行计划。

### 安全更新模式

某些客户端启用安全更新模式后，不允许执行缺少主键条件或 `WHERE` 条件的更新和删除：

```sql
SELECT @@SQL_SAFE_UPDATES;
```

不建议只为方便而长期关闭安全更新模式，应优先补充准确的筛选条件。

## 13. 常用命令速查表

以下命令按基础篇知识类别整理。示例中的库名、表名、字段名、用户名和条件应
按实际情况替换；执行修改、删除和授权命令前，先确认当前环境和影响范围。

### 13.1 Linux 服务与 MySQL 连接

| 操作 | 命令示例 |
| --- | --- |
| 查看客户端版本 | `mysql --version` |
| 启动 MySQL 服务 | `sudo service mysql start` |
| 停止 MySQL 服务 | `sudo service mysql stop` |
| 重启 MySQL 服务 | `sudo service mysql restart` |
| 查看服务状态 | `sudo service mysql status` |
| 本机登录 | `mysql -u root -p` |
| 指定主机和端口 | `mysql -h 127.0.0.1 -P 3306 -u app_user -p` |
| 登录并选择数据库 | `mysql -u app_user -p database_name` |
| 查看连接状态 | `STATUS;` |
| 查看登录用户和权限用户 | `SELECT USER(), CURRENT_USER();` |
| 查看当前数据库 | `SELECT DATABASE();` |
| 退出客户端 | `EXIT;` 或 `QUIT;` |

不要在 `-p` 后直接填写密码，以免密码出现在命令历史或进程列表中。C++ 示例
应继续通过 `MYSQL_PASSWORD` 环境变量读取密码。

### 13.2 DDL：数据库操作

| 操作 | 命令示例 |
| --- | --- |
| 查看所有数据库 | `SHOW DATABASES;` |
| 创建数据库 | `CREATE DATABASE db_name;` |
| 数据库不存在时创建 | `CREATE DATABASE IF NOT EXISTS db_name;` |
| 指定字符集和排序规则 | `CREATE DATABASE db_name CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;` |
| 查看建库语句 | `SHOW CREATE DATABASE db_name;` |
| 选择数据库 | `USE db_name;` |
| 删除数据库 | `DROP DATABASE db_name;` |
| 数据库存在时删除 | `DROP DATABASE IF EXISTS db_name;` |

### 13.3 DDL：表结构操作

| 操作 | 命令示例 |
| --- | --- |
| 查看当前库中的表 | `SHOW TABLES;` |
| 创建表 | `CREATE TABLE table_name (id BIGINT PRIMARY KEY AUTO_INCREMENT, name VARCHAR(50) NOT NULL);` |
| 表不存在时创建 | `CREATE TABLE IF NOT EXISTS table_name (...);` |
| 查看字段结构 | `DESC table_name;` |
| 查看完整建表语句 | `SHOW CREATE TABLE table_name;` |
| 添加字段 | `ALTER TABLE table_name ADD COLUMN age INT;` |
| 修改字段类型 | `ALTER TABLE table_name MODIFY COLUMN age INT UNSIGNED;` |
| 修改字段名和类型 | `ALTER TABLE table_name CHANGE COLUMN age user_age INT UNSIGNED;` |
| 重命名字段 | `ALTER TABLE table_name RENAME COLUMN old_name TO new_name;` |
| 删除字段 | `ALTER TABLE table_name DROP COLUMN user_age;` |
| 修改表名 | `ALTER TABLE old_name RENAME TO new_name;` |
| 清空表数据 | `TRUNCATE TABLE table_name;` |
| 删除表 | `DROP TABLE table_name;` |
| 表存在时删除 | `DROP TABLE IF EXISTS table_name;` |

常用字段类型包括整数 `TINYINT`、`INT`、`BIGINT`，精确小数 `DECIMAL(p,s)`，
字符串 `CHAR(n)`、`VARCHAR(n)`、`TEXT`，以及 `DATE`、`TIME`、`DATETIME`、
`TIMESTAMP` 和 `JSON`。

### 13.4 DML：新增、修改与删除数据

| 操作 | 命令示例 |
| --- | --- |
| 指定字段插入一行 | `INSERT INTO users (username, age) VALUES ('张三', 20);` |
| 批量插入 | `INSERT INTO users (username, age) VALUES ('张三', 20), ('李四', 22);` |
| 修改指定记录 | `UPDATE users SET age = 21 WHERE id = 1;` |
| 同时修改多个字段 | `UPDATE users SET age = 21, status = 1 WHERE id = 1;` |
| 删除指定记录 | `DELETE FROM users WHERE id = 1;` |
| 删除满足条件的记录 | `DELETE FROM users WHERE status = 0;` |
| 删除全部记录 | `DELETE FROM users;` |

执行 `UPDATE` 或 `DELETE` 前，先把相同的 `WHERE` 条件用于 `SELECT`，确认命中
记录。`DELETE` 支持条件且属于 DML；`TRUNCATE` 清空整表且属于 DDL。

### 13.5 DQL：基础查询与条件查询

| 操作 | 命令示例 |
| --- | --- |
| 查询全部字段 | `SELECT * FROM users;` |
| 查询指定字段 | `SELECT id, username FROM users;` |
| 设置字段别名 | `SELECT username AS name FROM users;` |
| 去除重复结果 | `SELECT DISTINCT status FROM users;` |
| 相等或不等条件 | `SELECT * FROM users WHERE status = 1 AND age <> 18;` |
| 范围条件 | `SELECT * FROM users WHERE age BETWEEN 18 AND 30;` |
| 集合条件 | `SELECT * FROM users WHERE id IN (1, 3, 5);` |
| 模糊匹配 | `SELECT * FROM users WHERE username LIKE '张%';` |
| 匹配单个字符 | `SELECT * FROM users WHERE username LIKE '张_';` |
| 判断空值 | `SELECT * FROM users WHERE email IS NULL;` |
| 判断非空 | `SELECT * FROM users WHERE email IS NOT NULL;` |
| 组合条件 | `SELECT * FROM users WHERE status = 1 AND (age < 18 OR age > 60);` |

### 13.6 DQL：聚合、分组、排序与分页

| 操作 | 命令示例 |
| --- | --- |
| 统计行数 | `SELECT COUNT(*) FROM users;` |
| 最大值和最小值 | `SELECT MAX(age), MIN(age) FROM users;` |
| 平均值和总和 | `SELECT AVG(age), SUM(age) FROM users;` |
| 按字段分组 | `SELECT status, COUNT(*) FROM users GROUP BY status;` |
| 分组前过滤 | `SELECT status, COUNT(*) FROM users WHERE age >= 18 GROUP BY status;` |
| 分组后过滤 | `SELECT status, COUNT(*) AS total FROM users GROUP BY status HAVING total >= 2;` |
| 升序排列 | `SELECT * FROM users ORDER BY age ASC;` |
| 多字段排序 | `SELECT * FROM users ORDER BY age DESC, id ASC;` |
| 查询第一页 | `SELECT * FROM users ORDER BY id LIMIT 10 OFFSET 0;` |
| 查询第 n 页 | `SELECT * FROM users ORDER BY id LIMIT page_size OFFSET ((page - 1) * page_size);` |
| MySQL 分页简写 | `SELECT * FROM users ORDER BY id LIMIT offset, page_size;` |

`LIMIT` 中实际传入的 `page_size` 和 `offset` 必须是计算后的非负整数，而不是
直接把变量名写进普通 SQL。分页必须配合稳定的 `ORDER BY`，常用偏移量公式为
`offset = (page - 1) * page_size`。

查询的逻辑处理顺序是：`FROM/JOIN` → `WHERE` → `GROUP BY` → `HAVING` →
`SELECT` → `DISTINCT` → `ORDER BY` → `LIMIT`。

### 13.7 常用函数

| 类别 | 函数示例 |
| --- | --- |
| 字符串拼接 | `CONCAT(first_name, last_name)`、`CONCAT_WS('-', year, month, day)` |
| 大小写转换 | `LOWER(text)`、`UPPER(text)` |
| 填充字符串 | `LPAD(text, length, pad)`、`RPAD(text, length, pad)` |
| 去除首尾空格 | `TRIM(text)` |
| 截取和替换 | `SUBSTRING(text, start, length)`、`REPLACE(text, from_text, to_text)` |
| 向上和向下取整 | `CEIL(number)`、`FLOOR(number)` |
| 取模、随机数和四舍五入 | `MOD(a, b)`、`RAND()`、`ROUND(number, digits)` |
| 当前日期和时间 | `CURDATE()`、`CURTIME()`、`NOW()` |
| 提取年月日 | `YEAR(date)`、`MONTH(date)`、`DAY(date)` |
| 日期运算 | `DATE_ADD(date, INTERVAL 7 DAY)`、`DATEDIFF(end_date, start_date)` |
| 简单条件 | `IF(condition, true_value, false_value)` |
| 空值处理 | `IFNULL(value, default_value)`、`COALESCE(value1, value2, default_value)` |
| 多分支条件 | `CASE WHEN condition THEN result ELSE default_result END` |

### 13.8 约束与索引

| 操作 | 命令示例 |
| --- | --- |
| 主键约束 | `id BIGINT PRIMARY KEY AUTO_INCREMENT` |
| 非空和默认值 | `status TINYINT NOT NULL DEFAULT 1` |
| 唯一约束 | `email VARCHAR(100) UNIQUE` |
| 检查约束 | `age INT CHECK (age >= 0)` |
| 添加外键 | `ALTER TABLE employees ADD CONSTRAINT fk_dept FOREIGN KEY (department_id) REFERENCES departments(id);` |
| 设置级联更新 | `FOREIGN KEY (department_id) REFERENCES departments(id) ON UPDATE CASCADE` |
| 设置删除时置空 | `FOREIGN KEY (department_id) REFERENCES departments(id) ON DELETE SET NULL` |
| 删除外键 | `ALTER TABLE employees DROP FOREIGN KEY fk_dept;` |
| 创建普通索引 | `CREATE INDEX idx_users_age ON users(age);` |
| 创建联合索引 | `CREATE INDEX idx_users_status_age ON users(status, age);` |
| 创建唯一索引 | `CREATE UNIQUE INDEX uk_users_email ON users(email);` |
| 查看索引 | `SHOW INDEX FROM users;` |
| 删除索引 | `DROP INDEX idx_users_age ON users;` |

### 13.9 多表查询

| 类型 | 命令示例 |
| --- | --- |
| 隐式内连接 | `SELECT e.name, d.name FROM employees e, departments d WHERE e.department_id = d.id;` |
| 显式内连接 | `SELECT e.name, d.name FROM employees e INNER JOIN departments d ON e.department_id = d.id;` |
| 左外连接 | `SELECT e.name, d.name FROM employees e LEFT JOIN departments d ON e.department_id = d.id;` |
| 右外连接 | `SELECT e.name, d.name FROM employees e RIGHT JOIN departments d ON e.department_id = d.id;` |
| 自连接 | `SELECT e.name, m.name FROM employees e LEFT JOIN employees m ON e.manager_id = m.id;` |
| 联合并去重 | `SELECT name FROM users UNION SELECT name FROM employees;` |
| 联合并保留重复行 | `SELECT name FROM users UNION ALL SELECT name FROM employees;` |
| 标量子查询 | `SELECT * FROM employees WHERE department_id = (SELECT id FROM departments WHERE name = '技术部');` |
| 列子查询 | `SELECT * FROM employees WHERE department_id IN (SELECT id FROM departments);` |
| 行子查询 | `SELECT * FROM users WHERE (age, status) = (SELECT age, status FROM users WHERE id = 1);` |
| 表子查询 | `SELECT t.username FROM (SELECT username FROM users LIMIT 10) AS t;` |
| 关联子查询 | `SELECT d.* FROM departments d WHERE EXISTS (SELECT 1 FROM employees e WHERE e.department_id = d.id);` |

### 13.10 事务与隔离级别

| 操作 | 命令示例 |
| --- | --- |
| 查看自动提交 | `SELECT @@autocommit;` |
| 关闭当前会话自动提交 | `SET autocommit = 0;` |
| 开启事务 | `START TRANSACTION;` 或 `BEGIN;` |
| 提交事务 | `COMMIT;` |
| 回滚事务 | `ROLLBACK;` |
| 创建保存点 | `SAVEPOINT point_name;` |
| 回滚到保存点 | `ROLLBACK TO SAVEPOINT point_name;` |
| 删除保存点 | `RELEASE SAVEPOINT point_name;` |
| 查看当前隔离级别 | `SELECT @@transaction_isolation;` |
| 设置下一个事务的隔离级别 | `SET TRANSACTION ISOLATION LEVEL READ COMMITTED;` |
| 设置当前会话的隔离级别 | `SET SESSION TRANSACTION ISOLATION LEVEL REPEATABLE READ;` |

可设置的隔离级别为 `READ UNCOMMITTED`、`READ COMMITTED`、
`REPEATABLE READ` 和 `SERIALIZABLE`。

### 13.11 DCL：用户与权限

| 操作 | 命令示例 |
| --- | --- |
| 查询用户 | `SELECT User, Host FROM mysql.user;` |
| 创建用户 | `CREATE USER 'app_user'@'localhost' IDENTIFIED BY 'StrongPassword';` |
| 修改密码 | `ALTER USER 'app_user'@'localhost' IDENTIFIED BY 'NewStrongPassword';` |
| 查看用户权限 | `SHOW GRANTS FOR 'app_user'@'localhost';` |
| 授予指定权限 | `GRANT SELECT, INSERT, UPDATE, DELETE ON db_name.* TO 'app_user'@'localhost';` |
| 撤销指定权限 | `REVOKE INSERT, UPDATE, DELETE ON db_name.* FROM 'app_user'@'localhost';` |
| 删除用户 | `DROP USER 'app_user'@'localhost';` |

生产环境遵循最小权限原则。不要在源码、文档、SQL 文件或版本控制中保存真实
密码；表中的密码仅为语法占位符。

### 13.12 导入、执行脚本与备份

| 操作 | 命令示例 |
| --- | --- |
| 在客户端内执行脚本 | `SOURCE /absolute/path/to/file.sql;` |
| 在终端中导入脚本 | `mysql -u root -p db_name < file.sql` |
| 备份单个数据库 | `mysqldump -u root -p db_name > backup.sql` |
| 备份多个数据库 | `mysqldump -u root -p --databases db_one db_two > backup.sql` |
| 备份全部数据库 | `mysqldump -u root -p --all-databases > all_backup.sql` |
| 恢复数据库 | `mysql -u root -p db_name < backup.sql` |
