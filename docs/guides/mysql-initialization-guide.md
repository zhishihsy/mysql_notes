# MySQL 初始化方法与示例

“初始化 MySQL”可能指服务器数据目录初始化、创建业务数据库和表，或
初始化客户端连接。项目开发通常关注后两项。

## 方法选择

| 方法 | 典型用途 | 建议 |
| --- | --- | --- |
| 手动执行 SQL | 学习、排错、临时验证 | 常用，但不作为团队发布流程 |
| 完整 `init.sql` | Demo、小项目、本地首次建库 | 本仓库提供可直接执行的示例 |
| 版本化迁移 | 团队协作、测试及生产升级 | 正式项目优先选择 |
| Docker 初始化目录 | 本地开发、CI 临时数据库 | 只负责空数据卷的首次初始化 |
| 应用启动时建表 | 单机工具、教学示例 | 不建议多实例生产服务使用 |
| 备份恢复 | 环境复制、故障恢复 | 不替代日常 Schema 迁移 |
| `mysqld --initialize` | 安装 MySQL 服务器 | 不是业务项目的建表方式 |

## 1. 使用完整 SQL 脚本

此路线直接创建最终结构，适合当前学习项目：

```bash
mysql -u root -p < sql/init.sql
```

也可以进入 MySQL 客户端后执行：

```sql
SOURCE sql/init.sql;
```

验证结果：

```bash
mysql -u root -p mysql_learning -e "SHOW TABLES; SELECT * FROM users;"
```

脚本使用 `IF NOT EXISTS` 和 `INSERT IGNORE`，可重复执行。它不会删除已有
数据库或数据。

## 2. 使用版本化迁移

迁移路线通过多个不可变脚本逐步升级数据库：

```text
sql/migrations/
├── V001__create_users.sql
└── V002__add_user_status.sql
```

手动演示：

```bash
mysql -u root -p -e "CREATE DATABASE IF NOT EXISTS mysql_learning CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;"
mysql -u root -p mysql_learning < sql/migrations/V001__create_users.sql
mysql -u root -p mysql_learning < sql/migrations/V002__add_user_status.sql
mysql -u root -p mysql_learning < sql/seeds/development.sql
```

正式项目可让 Flyway、Liquibase 等工具按版本执行，并记录已应用的迁移。
已提交或已执行的迁移文件不应直接修改；结构变化应新增下一版本。

完整 `init.sql` 与版本化迁移是两条替代路线，不要对同一个新数据库连续
执行两套建表流程。

## 3. Docker 首次初始化

MySQL 官方镜像会在空数据目录首次启动时执行
`/docker-entrypoint-initdb.d/` 中的 SQL：

```yaml
services:
  mysql:
    image: mysql:8.4
    environment:
      MYSQL_ROOT_PASSWORD: ${MYSQL_ROOT_PASSWORD}
    ports:
      - "3306:3306"
    volumes:
      - mysql_data:/var/lib/mysql
      - ./sql/init.sql:/docker-entrypoint-initdb.d/01-init.sql:ro

volumes:
  mysql_data:
```

在已存在的 `mysql_data` 数据卷上重启容器不会重新执行初始化脚本。后续
结构升级应使用迁移工具，而不是删除生产数据卷。

## 4. C++ 启动时初始化

可执行源码见 [`examples/cpp/mysql_demo.cpp`](../../examples/cpp/mysql_demo.cpp)。
下面保留完整的 C API 示例用于对照。它连接前面创建的 `mysql_learning` 数据库，
创建表、插入数据并查询结果。运行前先设置 `MYSQL_PASSWORD`，不要把密码
写入源码：

```cpp
#include <mysql/mysql.h>

#include <cstdlib>
#include <iostream>
#include <string>

void printError(MYSQL* connection, const std::string& operation)
{
    std::cerr << operation << "失败："
              << mysql_error(connection)
              << "，错误码：" << mysql_errno(connection)
              << '\n';
}

int main()
{
    const char* password = std::getenv("MYSQL_PASSWORD");
    if (password == nullptr) {
        std::cerr << "请先设置 MYSQL_PASSWORD 环境变量\n";
        return EXIT_FAILURE;
    }

    // 1. 初始化连接句柄
    MYSQL* connection = mysql_init(nullptr);
    if (connection == nullptr) {
        std::cerr << "mysql_init 失败\n";
        return EXIT_FAILURE;
    }

    // 2. 连接数据库
    if (mysql_real_connect(
            connection,
            "127.0.0.1",
            "root",
            password,
            "mysql_learning",
            3306,
            nullptr,
            0) == nullptr) {
        printError(connection, "连接数据库");
        mysql_close(connection);
        return EXIT_FAILURE;
    }

    if (mysql_set_character_set(connection, "utf8mb4") != 0) {
        printError(connection, "设置字符集");
        mysql_close(connection);
        return EXIT_FAILURE;
    }

    std::cout << "数据库连接成功\n";

    // 3. 创建与初始化脚本一致的表
    const char* createSql = R"(
        CREATE TABLE IF NOT EXISTS users (
            id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
            username VARCHAR(50) NOT NULL,
            email VARCHAR(100) NOT NULL UNIQUE,
            age INT UNSIGNED,
            status TINYINT UNSIGNED NOT NULL DEFAULT 1,
            created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
        ) ENGINE=InnoDB
    )";

    if (mysql_query(connection, createSql) != 0) {
        printError(connection, "创建表");
        mysql_close(connection);
        return EXIT_FAILURE;
    }

    // 4. 插入一条演示记录；邮箱重复时跳过
    const char* insertSql =
        "INSERT IGNORE INTO users(username, email, age, status) "
        "VALUES('张三', 'zhangsan@example.com', 20, 1)";

    if (mysql_query(connection, insertSql) != 0) {
        printError(connection, "插入数据");
        mysql_close(connection);
        return EXIT_FAILURE;
    }

    std::cout << "插入影响行数："
              << mysql_affected_rows(connection) << '\n';
    std::cout << "新记录 ID："
              << mysql_insert_id(connection) << '\n';

    // 5. 查询数据
    const char* selectSql =
        "SELECT id, username, email, age, status, created_at "
        "FROM users ORDER BY id";

    if (mysql_query(connection, selectSql) != 0) {
        printError(connection, "查询数据");
        mysql_close(connection);
        return EXIT_FAILURE;
    }

    // 6. 获取并遍历结果集
    MYSQL_RES* result = mysql_store_result(connection);
    if (result == nullptr) {
        printError(connection, "获取结果集");
        mysql_close(connection);
        return EXIT_FAILURE;
    }

    const unsigned int columnCount = mysql_num_fields(result);
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(result)) != nullptr) {
        for (unsigned int i = 0; i < columnCount; ++i) {
            std::cout << (row[i] != nullptr ? row[i] : "NULL");
            if (i + 1 < columnCount) {
                std::cout << " | ";
            }
        }
        std::cout << '\n';
    }

    // 7. 释放结果集并关闭连接
    mysql_free_result(result);
    mysql_close(connection);
    return EXIT_SUCCESS;
}
```

编译和运行：

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra -pedantic examples/cpp/mysql_demo.cpp \
    -o build/mysql_demo $(mysql_config --cflags --libs)

export MYSQL_PASSWORD='你的密码'
./build/mysql_demo
```

不要把密码写进源码，也不要把用户输入直接拼进 SQL。多实例服务中，建议
把迁移作为独立部署步骤，业务程序只执行增删改查。

## 5. 开发数据与测试数据

表结构和演示数据分开管理：

- `sql/migrations/`：正式结构变更。
- `sql/seeds/development.sql`：只用于本地开发的演示数据。
- 自动化测试应使用独立数据库或临时容器，测试结束后销毁。

## 6. 服务器数据目录初始化

只有手动安装 MySQL 且数据目录尚未初始化时，才使用：

```bash
mysqld --initialize --user=mysql
```

`--initialize-insecure` 会创建没有初始密码的 root 账号，不应在生产环境
中使用。通过系统包管理器安装时，这一步通常已经自动完成。

## 参考资料

- [MySQL 数据目录初始化](https://dev.mysql.com/doc/refman/8.4/en/data-directory-initialization.html)
- [MySQL C API 基本流程](https://dev.mysql.com/doc/c-api/8.4/en/c-api-basic-interface-usage.html)
- [MySQL 官方 Docker 镜像](https://hub.docker.com/_/mysql)
- [Flyway migrate](https://github.com/flyway/flyway/blob/main/documentation/Reference/Commands/Migrate.md)
