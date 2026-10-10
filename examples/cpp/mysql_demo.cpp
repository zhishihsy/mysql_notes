#include <mysql/mysql.h>

#include <cstdlib>
#include <iostream>
#include <string>

void printError(MYSQL* connection, const std::string& operation) {
  std::cerr << operation << "失败：" << mysql_error(connection) << "，错误码："
            << mysql_errno(connection) << '\n';
}

int main() {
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
  if (mysql_real_connect(connection, "localhost", "mysql_demo", password,
                         "mysql_learning", 3306, nullptr, 0) == nullptr) {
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

  std::cout << "插入影响行数：" << mysql_affected_rows(connection) << '\n';
  std::cout << "新记录 ID：" << mysql_insert_id(connection) << '\n';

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
