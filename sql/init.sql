-- Standalone initialization path for demos and local development.
CREATE DATABASE IF NOT EXISTS mysql_learning
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE mysql_learning;

CREATE TABLE IF NOT EXISTS users (
    id BIGINT UNSIGNED PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(50) NOT NULL,
    email VARCHAR(100) NOT NULL UNIQUE,
    age INT UNSIGNED,
    status TINYINT UNSIGNED NOT NULL DEFAULT 1,
    created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB;

INSERT IGNORE INTO users (username, email, age, status)
VALUES
    ('张三', 'zhangsan@example.com', 20, 1),
    ('李四', 'lisi@example.com', 22, 1),
    ('王五', 'wangwu@example.com', 25, 1);
