# MySQL 常见错误码对照表

本文整理 MySQL 8.0 中开发和排障时常见的服务端错误码。错误信息中的 `%s`、`%d` 等是运行时占位符；不同小版本的措辞可能略有差异，最终以服务端实际返回的信息为准。

| 错误码 | SQLSTATE | 符号名 | 错误内容 |
| ---: | :---: | --- | --- |
| 1040 | 08004 | `ER_CON_COUNT_ERROR` | 连接数过多（Too many connections） |
| 1044 | 42000 | `ER_DBACCESS_DENIED_ERROR` | 用户无权访问指定数据库（Access denied for user ... to database ...） |
| 1045 | 28000 | `ER_ACCESS_DENIED_ERROR` | 用户认证失败或没有登录权限（Access denied for user ...） |
| 1046 | 3D000 | `ER_NO_DB_ERROR` | 未选择数据库（No database selected） |
| 1048 | 23000 | `ER_BAD_NULL_ERROR` | 列不允许为 `NULL`（Column ... cannot be null） |
| 1049 | 42000 | `ER_BAD_DB_ERROR` | 数据库不存在（Unknown database ...） |
| 1050 | 42S01 | `ER_TABLE_EXISTS_ERROR` | 数据表已存在（Table ... already exists） |
| 1052 | 23000 | `ER_NON_UNIQ_ERROR` | 列名有歧义（Column ... in ... is ambiguous） |
| 1054 | 42S22 | `ER_BAD_FIELD_ERROR` | 字段不存在（Unknown column ... in ...） |
| 1060 | 42S21 | `ER_DUP_FIELDNAME` | 字段名重复（Duplicate column name ...） |
| 1061 | 42000 | `ER_DUP_KEYNAME` | 索引名重复（Duplicate key name ...） |
| 1062 | 23000 | `ER_DUP_ENTRY` | 唯一键或主键值重复（Duplicate entry ... for key ...） |
| 1064 | 42000 | `ER_PARSE_ERROR` | SQL 语法错误（... near ... at line ...） |
| 1065 | 42000 | `ER_EMPTY_QUERY` | 查询语句为空（Query was empty） |
| 1091 | 42000 | `ER_CANT_DROP_FIELD_OR_KEY` | 要删除的字段或索引不存在（Can't DROP ...; check that column/key exists） |
| 1136 | 21S01 | `ER_WRONG_VALUE_COUNT_ON_ROW` | 插入值数量与列数量不一致（Column count doesn't match value count at row ...） |
| 1142 | 42000 | `ER_TABLEACCESS_DENIED_ERROR` | 用户没有对表执行指定操作的权限（... command denied to user ... for table ...） |
| 1146 | 42S02 | `ER_NO_SUCH_TABLE` | 数据表不存在（Table ... doesn't exist） |
| 1205 | HY000 | `ER_LOCK_WAIT_TIMEOUT` | 等待锁超时，建议重试事务（Lock wait timeout exceeded; try restarting transaction） |
| 1213 | 40001 | `ER_LOCK_DEADLOCK` | 发生死锁，事务被回滚，建议重试（Deadlock found when trying to get lock; try restarting transaction） |
| 1264 | 22003 | `ER_WARN_DATA_OUT_OF_RANGE` | 数值超出字段可表示范围（Out of range value for column ...） |
| 1292 | 22007 | `ER_TRUNCATED_WRONG_VALUE` | 日期、时间或数值格式不正确（Truncated incorrect ... value ...） |
| 1364 | HY000 | `ER_NO_DEFAULT_FOR_FIELD` | 必填字段没有默认值且未提供值（Field ... doesn't have a default value） |
| 1366 | HY000 | `ER_TRUNCATED_WRONG_VALUE_FOR_FIELD` | 字段值类型或字符集不兼容（Incorrect ... value ... for column ...） |
| 1406 | 22001 | `ER_DATA_TOO_LONG` | 数据长度超过字段限制（Data too long for column ...） |
| 1451 | 23000 | `ER_ROW_IS_REFERENCED_2` | 记录被外键引用，无法删除或更新父记录（Cannot delete or update a parent row ...） |
| 1452 | 23000 | `ER_NO_REFERENCED_ROW_2` | 外键引用的父记录不存在（Cannot add or update a child row ...） |

## 查询方式

在安装了 MySQL 客户端工具的环境中，可以用 `perror` 查询错误码对应的信息：

```bash
perror 1062
```

应用程序排障时，建议同时记录错误码、SQLSTATE 和服务端返回的完整错误信息；不要只根据本表中的中文概述判断原因。

## 参考资料

- [MySQL 8.0 Error Message Reference](https://dev.mysql.com/doc/mysql-errors/8.0/en/)
- [Server Error Message Reference](https://dev.mysql.com/doc/mysql-errors/8.0/en/server-error-reference.html)
