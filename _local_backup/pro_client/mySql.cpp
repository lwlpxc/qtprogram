#include "mySql.h"

// 真正的定义只有一份，放在 .cpp 里
QSqlDatabase db;
QSqlQuery query;

bool initDatabase(const QString& dbPath)
{
    // 只初始化一次
    static bool initialized = false;
    if (initialized) {
        return true;
    }

    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(dbPath);

    if (!db.open()) {
        qDebug() << "Failed to open database:" << db.lastError().text();
        return false;
    }

    // 让全局 query 绑定到已打开的 db（解决之前 query 绑定无效连接的问题）
    query = QSqlQuery(db);
    qDebug() << "Database initialized successfully:" << dbPath;
    initialized = true;
    return true;
}
