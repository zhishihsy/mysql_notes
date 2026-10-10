# MySQL Learning

这是一个 MySQL 学习示例项目，包含基础知识笔记、数据库初始化脚本、版本化
迁移示例，以及一个使用 MySQL C API 的 C++ 程序。

完整文件索引和文档章节导航见 [CONTENTS.md](CONTENTS.md)。
黑马程序员课程的主题结构和分集范围见
[黑马程序员 MySQL 课程大纲](docs/reference/heima-mysql-course-outline.md)。

## 环境要求

- `MyUbuntu` WSL 环境
- MySQL 8.x 或兼容版本
- C++17 编译器
- MySQL 客户端开发包（提供头文件、链接库和 `mysql_config`）

## 快速开始

以下命令默认在 `mysqlLearning` 项目根目录执行。

### 1. 初始化数据库

以下两种路线二选一，不要对同一个新数据库连续执行。

使用完整初始化脚本，适合首次体验：

```bash
mysql -u root -p < sql/init.sql
```

使用版本化迁移，适合了解团队项目中的数据库升级流程：

```bash
mysql -u root -p -e "CREATE DATABASE IF NOT EXISTS mysql_learning CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;"
mysql -u root -p mysql_learning < sql/migrations/V001__create_users.sql
mysql -u root -p mysql_learning < sql/migrations/V002__add_user_status.sql
mysql -u root -p mysql_learning < sql/seeds/development.sql
```

更完整的说明见
[MySQL 初始化方法与示例](docs/guides/mysql-initialization-guide.md)。

### 2. 编译 C++ 示例

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra -pedantic examples/cpp/mysql_demo.cpp \
    -o build/mysql_demo $(mysql_config --cflags --libs)
```

生成的 `build/mysql_demo` 是本地构建产物，整个 `build/` 目录已由
`.gitignore` 忽略。

### 3. 运行示例

程序从环境变量读取密码，不要把密码写入源码或提交到仓库：

```bash
export MYSQL_PASSWORD='你的密码'
./build/mysql_demo
```

程序会连接本机 `127.0.0.1:3306` 上的 `mysql_learning` 数据库，创建
`users` 表、写入一条演示数据并输出查询结果。

## 推荐阅读顺序

1. 查看 [黑马程序员 MySQL 课程大纲](docs/reference/heima-mysql-course-outline.md)，了解课程主题和分集范围。
2. 阅读 [MySQL 简单用法](docs/fundamentals/mysql-basic-usage.md)，熟悉常用 SQL 和安全注意事项。
3. 阅读并运行 [mysql_demo.cpp](examples/cpp/mysql_demo.cpp)，了解 C++ MySQL C API 的基本流程。
4. 阅读 [MySQL 进阶：Linux、InnoDB 与 C++ 后端实践](docs/advanced/mysql-advanced-guide.md)，学习索引、锁、InnoDB 及 C++ 工程化访问。
5. 阅读 [MySQL 初始化方法与示例](docs/guides/mysql-initialization-guide.md)，选择初始化路线。
6. 阅读 [MySQL 项目迁移指南](docs/guides/mysql-migration-guide.md)，了解备份、迁移和回滚流程。
7. 阅读 [MySQL 运维：日志、复制、分库分表与读写分离](docs/operations/mysql-operations-guide.md)，完成运维篇实验并理解一致性边界。
8. 按需查阅 [MySQL 常见错误码对照表](docs/reference/mysql-error-codes.md)。
9. 查看 [sql/init.sql](sql/init.sql) 和 [sql/migrations/](sql/migrations/)，比较完整脚本与迁移脚本。

## 安全约定

- 执行 `UPDATE`、`DELETE`、`DROP` 前先确认操作范围并做好备份。
- 不在源码、SQL 文件或命令历史中保存明文密码。
- `sql/seeds/development.sql` 仅用于本地开发，不用于生产环境。
- 已提交或已执行的迁移文件保持不变；结构调整应新增后续版本。

## 维护文档

新增、删除、重命名或移动文件，以及修改文档一级、二级章节时，应同步更新
[CONTENTS.md](CONTENTS.md)。如果安装、编译、运行或初始化方式发生变化，还应
同步更新本文件。
