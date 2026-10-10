-- Development-only sample data. Do not load this file in production.
INSERT IGNORE INTO users (username, email, age, status)
VALUES
    ('张三', 'zhangsan@example.com', 20, 1),
    ('李四', 'lisi@example.com', 22, 1),
    ('王五', 'wangwu@example.com', 25, 1);
