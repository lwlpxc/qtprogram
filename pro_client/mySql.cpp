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

// ==================== 创建数据表并初始化默认数据 ====================
// 程序启动时调用一次（在 mainwindow 构造函数中），包括：
//   1. 创建 4 张业务表：菜谱(addmenu)、订单(ordermenu)、座位(seatinfo)、账号密码(accpass)
//   2. 默认数据：管理员账号 admin/123456、16 个座位（初始都为空闲）
void initTables()
{
    // ===================== 数据库建表 =====================

    // 菜品表：菜名、库存数量、单价
    query.prepare("CREATE TABLE if not exists addmenu("
                  "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                  "AddName varchar(20),"
                  "Number int,"
                  "Price double);");
    if(!query.exec())
        qDebug() << "建表失败 addmenu:" << db.lastError();

    // 订单表：每道菜一条记录，同 OrderID 的菜属于同一单
    query.prepare("CREATE TABLE if not exists ordermenu("
                  "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                  "OrderID int,"
                  "OrderCustom int,"
                  "OrderAllPrice double,"
                  "OrderMenuName varchar(20),"
                  "OrderMenuNumber int,"
                  "OrderPrice double);");
    if(!query.exec())
        qDebug() << "建表失败 ordermenu:" << db.lastError();

    // 座位表：16 个座位，Occupied=1 表示有人
    query.prepare("CREATE TABLE if not exists seatinfo("
                  "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                  "SeatNum int,"
                  "Occupied int);");
    if(!query.exec())
        qDebug() << "建表失败 seatinfo:" << db.lastError();

    // 账号密码表：管理员登录验证
    query.prepare("CREATE TABLE if not exists accpass("
                  "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                  "account varchar(20),"
                  "password varchar(20));");
    if(!query.exec())
        qDebug() << "建表失败 accpass:" << db.lastError();

    // ===================== 默认数据初始化 =====================

    // accpass 表为空时插入默认管理员账号
    if(query.exec("SELECT COUNT(*) FROM accpass;") && query.next())
    {
        if(query.value(0).toInt() == 0)
            query.exec("INSERT INTO accpass(account,password) VALUES('admin','123456');");
    }

    // seatinfo 表为空时初始化 16 个座位
    if(query.exec("SELECT COUNT(*) FROM seatinfo;") && query.next())
    {
        if(query.value(0).toInt() == 0)
        {
            for(int i = 1; i <= 16; i++)
                query.exec(QString("INSERT INTO seatinfo(SeatNum,Occupied) VALUES(%1,0);").arg(i));
        }
    }
}
