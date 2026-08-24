#ifndef MYSQL_H
#define MYSQL_H
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// 头文件里只能放声明（extern），不能放定义
// 真正的定义放在 mySql.cpp 里
extern QSqlDatabase db;
extern QSqlQuery query;

// 初始化全局数据库（在 mySql.cpp 中实现，main 里调用一次）
bool initDatabase(const QString& dbPath);
#endif // MYSQL_H
