# 项目目录

本文件是项目内容的统一索引。项目概览和运行方式见
[README.md](README.md)。

## 文件结构

```text
mysqlLearning/
├── AGENTS.md                     # 项目维护与 Agent 工作约定
├── CONTENTS.md                   # 文件与文档章节索引（本文件）
├── README.md                     # 项目说明、快速开始和维护约定
├── docs/
│   ├── advanced/
│   │   └── mysql-advanced-guide.md       # MySQL 原理与 C++ 后端进阶
│   ├── fundamentals/
│   │   └── mysql-basic-usage.md          # MySQL 基础知识与常用操作
│   ├── guides/
│   │   ├── mysql-initialization-guide.md # 初始化方案与 C++ 示例说明
│   │   └── mysql-migration-guide.md      # 生产项目迁移、验证与回滚说明
│   ├── operations/
│   │   └── mysql-operations-guide.md     # 日志、复制、分片与读写分离
│   └── reference/
│       ├── heima-mysql-episode-titles.md # 黑马程序员 MySQL 195 集标题快照
│       ├── heima-mysql-course-outline.md # 黑马程序员 MySQL 课程大纲
│       └── mysql-error-codes.md          # 常见错误码、SQLSTATE 与错误内容
├── examples/
│   └── cpp/
│       └── mysql_demo.cpp            # MySQL C API 示例源码
└── sql/
    ├── init.sql                  # 可重复执行的完整初始化脚本
    ├── migrations/
    │   ├── V001__create_users.sql    # 创建 users 表
    │   └── V002__add_user_status.sql # 添加 status 字段
    └── seeds/
        └── development.sql       # 仅供本地开发的演示数据
```

## 内容分区

- `docs/advanced/`：讲解 MySQL 原理、性能以及 C++ 后端工程实践。
- `docs/fundamentals/`：按知识体系讲解基础概念与 SQL 用法。
- `docs/guides/`：围绕初始化、迁移等具体任务给出操作步骤。
- `docs/operations/`：讲解 Linux/C++ 项目的 MySQL 运维、扩展与故障处理。
- `docs/reference/`：保存错误码等适合按需查询的资料。
- `examples/`：存放可编译、可运行的客户端示例。
- `sql/`：存放完整初始化、版本化迁移和开发数据脚本。

## 文档索引

### [黑马程序员 MySQL 课程大纲](docs/reference/heima-mysql-course-outline.md)

- [基础篇](docs/reference/heima-mysql-course-outline.md#基础篇)
- [进阶篇](docs/reference/heima-mysql-course-outline.md#进阶篇)
- [运维篇](docs/reference/heima-mysql-course-outline.md#运维篇)
- [数据来源](docs/reference/heima-mysql-course-outline.md#数据来源)

### [黑马程序员 MySQL 课程分集标题](docs/reference/heima-mysql-episode-titles.md)

- [基础篇（P1–P57）](docs/reference/heima-mysql-episode-titles.md#基础篇p1p57)
- [进阶篇（P58–P152）](docs/reference/heima-mysql-episode-titles.md#进阶篇p58p152)
- [运维篇（P153–P195）](docs/reference/heima-mysql-episode-titles.md#运维篇p153p195)

### [MySQL 简单用法](docs/fundamentals/mysql-basic-usage.md)

1. [MySQL 基础概念](docs/fundamentals/mysql-basic-usage.md#1-mysql-基础概念)
2. [连接与退出 MySQL](docs/fundamentals/mysql-basic-usage.md#2-连接与退出-mysql)
3. [数据库操作](docs/fundamentals/mysql-basic-usage.md#3-数据库操作)
4. [表结构操作](docs/fundamentals/mysql-basic-usage.md#4-表结构操作)
5. [数据增删改查](docs/fundamentals/mysql-basic-usage.md#5-数据增删改查)
6. [常用查询功能](docs/fundamentals/mysql-basic-usage.md#6-常用查询功能)
7. [多表查询](docs/fundamentals/mysql-basic-usage.md#7-多表查询)
8. [约束与索引](docs/fundamentals/mysql-basic-usage.md#8-约束与索引)
9. [事务基础](docs/fundamentals/mysql-basic-usage.md#9-事务基础)
10. [用户与权限基础](docs/fundamentals/mysql-basic-usage.md#10-用户与权限基础)
11. [数据导入与备份](docs/fundamentals/mysql-basic-usage.md#11-数据导入与备份)
12. [常见问题与注意事项](docs/fundamentals/mysql-basic-usage.md#12-常见问题与注意事项)
13. [常用命令速查表](docs/fundamentals/mysql-basic-usage.md#13-常用命令速查表)

### [MySQL 进阶：Linux、InnoDB 与 C++ 后端实践](docs/advanced/mysql-advanced-guide.md)

- [进阶所需基础回顾](docs/advanced/mysql-advanced-guide.md#0-进阶所需基础回顾)
- [MySQL 体系结构与存储引擎](docs/advanced/mysql-advanced-guide.md#1-mysql-体系结构与存储引擎)
- [索引原理与使用](docs/advanced/mysql-advanced-guide.md#2-索引原理与使用)
- [执行计划、慢查询与 SQL 优化](docs/advanced/mysql-advanced-guide.md#3-执行计划慢查询与-sql-优化)
- [视图](docs/advanced/mysql-advanced-guide.md#4-视图)
- [存储过程与存储函数](docs/advanced/mysql-advanced-guide.md#5-存储过程与存储函数)
- [触发器](docs/advanced/mysql-advanced-guide.md#6-触发器)
- [MySQL 锁](docs/advanced/mysql-advanced-guide.md#7-mysql-锁)
- [InnoDB 引擎原理](docs/advanced/mysql-advanced-guide.md#8-innodb-引擎原理)
- [MySQL 管理](docs/advanced/mysql-advanced-guide.md#9-mysql-管理)
- [C++ Prepared Statement](docs/advanced/mysql-advanced-guide.md#10-c-prepared-statement)
- [C++ RAII 数据库封装](docs/advanced/mysql-advanced-guide.md#11-c-raii-数据库封装)
- [C++ 事务与死锁重试](docs/advanced/mysql-advanced-guide.md#12-c-事务与死锁重试)
- [多线程与连接池](docs/advanced/mysql-advanced-guide.md#13-多线程与连接池)
- [超时、断线与错误恢复](docs/advanced/mysql-advanced-guide.md#14-超时断线与错误恢复)
- [MySQL 8 现代功能](docs/advanced/mysql-advanced-guide.md#15-mysql-8-现代功能)
- [C++ 性能测试与可观测性](docs/advanced/mysql-advanced-guide.md#16-c-性能测试与可观测性)
- [安全配置](docs/advanced/mysql-advanced-guide.md#17-安全配置)
- [集成测试与故障实验](docs/advanced/mysql-advanced-guide.md#18-集成测试与故障实验)
- [推荐学习顺序](docs/advanced/mysql-advanced-guide.md#19-推荐学习顺序)
- [与黑马进阶篇的对应关系](docs/advanced/mysql-advanced-guide.md#20-与黑马进阶篇的对应关系)

### [MySQL 初始化方法与示例](docs/guides/mysql-initialization-guide.md)

- [方法选择](docs/guides/mysql-initialization-guide.md#方法选择)
- [使用完整 SQL 脚本](docs/guides/mysql-initialization-guide.md#1-使用完整-sql-脚本)
- [使用版本化迁移](docs/guides/mysql-initialization-guide.md#2-使用版本化迁移)
- [Docker 首次初始化](docs/guides/mysql-initialization-guide.md#3-docker-首次初始化)
- [C++ 启动时初始化](docs/guides/mysql-initialization-guide.md#4-c-启动时初始化)
- [开发数据与测试数据](docs/guides/mysql-initialization-guide.md#5-开发数据与测试数据)
- [服务器数据目录初始化](docs/guides/mysql-initialization-guide.md#6-服务器数据目录初始化)
- [参考资料](docs/guides/mysql-initialization-guide.md#参考资料)

### [MySQL 项目迁移指南](docs/guides/mysql-migration-guide.md)

- [init.sql 与数据备份](docs/guides/mysql-migration-guide.md#1-initsql-不能代替数据备份)
- [迁移前停止 WebServer](docs/guides/mysql-migration-guide.md#2-迁移前短暂停止-webserver)
- [导出与导入数据库](docs/guides/mysql-migration-guide.md#3-从旧服务器导出数据库)
- [对比验证](docs/guides/mysql-migration-guide.md#5-对比验证旧库和新库)
- [最小权限用户](docs/guides/mysql-migration-guide.md#6-为-webserver-创建最小权限用户)
- [环境变量与重启](docs/guides/mysql-migration-guide.md#7-修改环境变量并重启)
- [应用验证与回滚](docs/guides/mysql-migration-guide.md#8-验证应用和新数据库)
- [不停服迁移](docs/guides/mysql-migration-guide.md#10-真正不停服迁移)

### [MySQL 运维：日志、复制、分库分表与读写分离](docs/operations/mysql-operations-guide.md)

- [实验拓扑与检查基线](docs/operations/mysql-operations-guide.md#0-实验拓扑与检查基线)
- [MySQL 日志](docs/operations/mysql-operations-guide.md#1-mysql-日志)
- [主从复制](docs/operations/mysql-operations-guide.md#2-主从复制)
- [分库分表与 MyCat](docs/operations/mysql-operations-guide.md#3-分库分表与-mycat)
- [读写分离](docs/operations/mysql-operations-guide.md#4-读写分离)
- [生产运维清单](docs/operations/mysql-operations-guide.md#5-生产运维清单)
- [学习顺序与课程对应](docs/operations/mysql-operations-guide.md#6-学习顺序与课程对应)
- [参考资料](docs/operations/mysql-operations-guide.md#参考资料)

### [MySQL 常见错误码对照表](docs/reference/mysql-error-codes.md)

- [错误码对照表](docs/reference/mysql-error-codes.md#mysql-常见错误码对照表)
- [查询方式](docs/reference/mysql-error-codes.md#查询方式)
- [参考资料](docs/reference/mysql-error-codes.md#参考资料)

## 代码与 SQL 索引

| 路径 | 用途 | 使用提示 |
| --- | --- | --- |
| [examples/cpp/mysql_demo.cpp](examples/cpp/mysql_demo.cpp) | 连接数据库、建表、插入并查询数据 | 运行前设置 `MYSQL_PASSWORD` |
| [sql/init.sql](sql/init.sql) | 一次得到最终数据库结构和演示数据 | 适合 Demo 或本地首次建库 |
| [sql/migrations/V001__create_users.sql](sql/migrations/V001__create_users.sql) | 创建初始 `users` 表 | 按版本顺序执行 |
| [sql/migrations/V002__add_user_status.sql](sql/migrations/V002__add_user_status.sql) | 增加用户状态字段 | 在 V001 之后执行 |
| [sql/seeds/development.sql](sql/seeds/development.sql) | 写入本地演示数据 | 不在生产环境执行 |

## 维护规则

以下变更必须同步更新本文件：

- 新增、删除、重命名或移动文件；
- 文档的一级或二级章节发生变化；
- 文件职责或推荐使用顺序发生变化。

相关 Agent 约束记录在 [AGENTS.md](AGENTS.md)。
