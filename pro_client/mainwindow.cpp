#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "mySql.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    mainWindowInit();
    customId = 0;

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

    // ===================== TCP 服务器启动 =====================

    tcpServer = new QTcpServer;
    tcpServer->listen(QHostAddress("192.168.61.118"), 8888);
    connect(tcpServer, &QTcpServer::newConnection, this, &MainWindow::onRecvNewClientSlot);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onRecvNewClientSlot()
{
    //接收客户端链接，设置对象指针
    QTcpSocket *clientSocket =  tcpServer->nextPendingConnection();
    //将每次连接上来的客户端对象指针存储到容器中
     clientList.push_back(clientSocket);

     //4、当有数据发送过来的时候，clientSocket 对象会自动发射 readyRead信号，关联槽函数，在槽函数中获取对方发来的数据
     connect(clientSocket,&QTcpSocket::readyRead,this,&MainWindow::onRecvDataSlot);
}

void MainWindow::serverMenu(QByteArray data, QTcpSocket *senderClient)
{
    QString msg = QString::fromUtf8(data);

    // 按 \n 拆分多条消息（每条消息以 \n 结尾，防止粘包）
    QStringList lines = msg.split("\n");
    for(const QString &line : lines)
    {
        if(line.isEmpty()) continue;

        // 解析消息协议：命令|参数1|参数2|参数3
        QStringList parts = line.split("|");
        if(parts.isEmpty()) continue;
        QString cmd = parts.at(0);

        // ==================== 一、账号认证 ====================

        if(cmd == "ADMIN_LOG")
        {
            // 管理员登录：ADMIN_LOG|账号|密码
            if(parts.size() >= 3)
            {
                QString acc = parts.at(1);
                QString pwd = parts.at(2);
                QString sqlVerify = QString("SELECT * FROM accpass WHERE account='%1' AND password='%2';").arg(acc).arg(pwd);
                if(query.exec(sqlVerify) && query.next())
                {
                    senderClient->write("LOGIN_OK\n");
                    qDebug() << "管理员登录成功:" << acc;

                    // 推送菜单
                    if(query.exec("select * from addmenu"))
                    {
                        while(query.next())
                        {
                            QString data = QString("MENU_SET|%1|%2|%3\n")
                                                    .arg(query.value("AddName").toString())
                                                    .arg(query.value("Number").toString())
                                                    .arg(query.value("Price").toString());
                            senderClient->write(data.toUtf8());
                        }
                        senderClient->write("MENU_LAST\n");
                        qDebug() << "菜单发送完毕";
                    }

                    // 推送座位状态
                    QStringList occupiedList;
                    if(query.exec("SELECT SeatNum FROM seatinfo WHERE Occupied=1;"))
                    {
                        while(query.next())
                            occupiedList << query.value(0).toString();
                    }
                    if(!occupiedList.isEmpty())
                    {
                        QString seatMsg = QString("SEAT_STATE|%1\n").arg(occupiedList.join(","));
                        senderClient->write(seatMsg.toUtf8());
                        qDebug() << "已发送已占用座位:" << seatMsg;
                    }

                    // 推送历史订单
                    if(query.exec("SELECT OrderID,OrderCustom,OrderAllPrice,OrderMenuName,OrderMenuNumber,OrderPrice "
                                  "FROM ordermenu ORDER BY OrderID;"))
                    {
                        int curOrder = -1, curSeat = 0;
                        double curTotal = 0;
                        QString items;
                        auto flushOrder = [&]() {
                            if(curOrder >= 0 && !items.isEmpty())
                            {
                                QString orderData = QString("ORDER_INFO|%1|%2|%3\n").arg(curSeat).arg(curTotal).arg(items);
                                senderClient->write(orderData.toUtf8());
                                qDebug() << "已发送历史订单:" << orderData;
                            }
                        };
                        while(query.next())
                        {
                            int orderId = query.value("OrderID").toInt();
                            if(orderId != curOrder)
                            {
                                flushOrder();
                                curOrder = orderId;
                                curSeat = query.value("OrderCustom").toInt();
                                curTotal = query.value("OrderAllPrice").toDouble();
                                items.clear();
                            }
                            if(!items.isEmpty()) items += ",";
                            items += QString("%1:%2:%3")
                                    .arg(query.value("OrderMenuName").toString())
                                    .arg(query.value("OrderMenuNumber").toInt())
                                    .arg(query.value("OrderPrice").toDouble());
                        }
                        flushOrder();
                    }
                }
                else
                {
                    senderClient->write("LOGIN_FAIL\n");
                    qDebug() << "管理员登录失败:" << acc;
                }
            }
        }
        else if(cmd == "ADMIN_REG")
        {
            // 管理员注册：ADMIN_REG|账号|密码
            if(parts.size() >= 3)
            {
                QString acc = parts.at(1);
                QString pwd = parts.at(2);
                if(acc.isEmpty() || pwd.isEmpty())
                {
                    senderClient->write("REG_FAIL|empty\n");
                    continue;
                }
                QString sqlCheck = QString("SELECT * FROM accpass WHERE account='%1';").arg(acc);
                if(query.exec(sqlCheck) && query.next())
                {
                    senderClient->write("REG_FAIL|exists\n");
                    qDebug() << "注册失败，账号已存在:" << acc;
                }
                else
                {
                    QString sqlInsert = QString("INSERT INTO accpass(account,password) VALUES('%1','%2');").arg(acc).arg(pwd);
                    if(query.exec(sqlInsert))
                    {
                        senderClient->write("REG_OK\n");
                        qDebug() << "注册成功:" << acc;
                    }
                    else
                    {
                        senderClient->write("REG_FAIL|error\n");
                        qDebug() << "注册失败:" << db.lastError();
                    }
                }
            }
        }

        // ==================== 二、菜单管理（管理员操作） ====================

        else if(cmd == "ADMIN_UPDATE_PRICE")
        {
            // 修改价格：ADMIN_UPDATE_PRICE|菜名|新价格
            if(parts.size() >= 3)
            {
                QString dishName = parts.at(1);
                double newPrice = parts.at(2).toDouble();
                qDebug() << "管理员修改价格:" << dishName << "→" << newPrice;
                QString sqlupdata = QString("UPDATE addmenu set Price=%1 where AddName='%2';").arg(newPrice).arg(dishName);
                if(!query.exec(sqlupdata))
                    qDebug() << "更新价格失败:" << db.lastError();
                // 广播价格变化给所有客户端
                QString priceMsg = QString("MENU_UPDATE_PRICE|%1|%2\n").arg(dishName).arg(newPrice);
                for(QTcpSocket *client : clientList)
                {
                    if(client->state() == QAbstractSocket::ConnectedState)
                        client->write(priceMsg.toUtf8());
                }
            }
        }
        else if(cmd == "ADMIN_LOG")
        {
            qDebug()<<"发现有管理员登录";
            if(parts.size() >= 3)
            {
                QString acc = parts.at(1);
                QString pwd = parts.at(2);
                QString sqlVerify = QString("SELECT * FROM accpass WHERE account='%1' AND password='%2';").arg(acc).arg(pwd);
                if(query.exec(sqlVerify) && query.next())
                {
                    senderClient->write("LOGIN_OK\n");
                    qDebug() << "管理员登录成功:" << acc;

                    QString sqlSelect = QString("select * from addmenu");
                    if(!query.exec(sqlSelect))
                    {
                        qDebug() << "执行搜索失败"<<db.lastError();
                    }
                    else
                    {
                        while(query.next())
                        {
                            QString data = QString("MENU_SET|%1|%2|%3\n")
                                                        .arg(query.value("AddName").toString())
                                                        .arg(query.value("Number").toString())
                                                        .arg(query.value("Price").toString());
                            qDebug()<<data;
                            senderClient->write(data.toUtf8());
                        }
                        senderClient->write("MENU_LAST\n");
                        qDebug() << "菜单发送完毕";

                        QStringList occupiedList;
                        QString sqlSeats = QString("SELECT SeatNum FROM seatinfo WHERE Occupied=1;");
                        if(query.exec(sqlSeats))
                        {
                            while(query.next())
                            {
                                occupiedList << query.value(0).toString();
                            }
                        }
                        if(!occupiedList.isEmpty())
                        {
                            QString seatMsg = QString("SEAT_STATE|%1\n").arg(occupiedList.join(","));
                            senderClient->write(seatMsg.toUtf8());
                            qDebug() << "已发送已占用座位:" << seatMsg;
                        }

                        QString sqlOrders = QString("SELECT OrderID,OrderCustom,OrderAllPrice,OrderMenuName,OrderMenuNumber,OrderPrice "
                                                    "FROM ordermenu ORDER BY OrderID;");
                        if(query.exec(sqlOrders))
                        {
                            int curOrder = -1;
                            int curSeat = 0;
                            double curTotal = 0;
                            QString items;

                            auto flushOrder = [&]() {
                                if(curOrder >= 0 && !items.isEmpty())
                                {
                                    QString orderData = QString("ORDER_INFO|%1|%2|%3\n")
                                            .arg(curSeat).arg(curTotal).arg(items);
                                    senderClient->write(orderData.toUtf8());
                                    qDebug() << "已发送历史订单:" << orderData;
                                }
                            };

                            while(query.next())
                            {
                                int orderId = query.value("OrderID").toInt();
                                if(orderId != curOrder)
                                {
                                    flushOrder();
                                    curOrder = orderId;
                                    curSeat = query.value("OrderCustom").toInt();
                                    curTotal = query.value("OrderAllPrice").toDouble();
                                    items.clear();
                                }
                                if(!items.isEmpty()) items += ",";
                                items += QString("%1:%2:%3")
                                        .arg(query.value("OrderMenuName").toString())
                                        .arg(query.value("OrderMenuNumber").toInt())
                                        .arg(query.value("OrderPrice").toDouble());
                            }
                            flushOrder();
                        }
                    }
                }
                else
                {
                    senderClient->write("LOGIN_FAIL\n");
                    qDebug() << "管理员登录失败:" << acc;
                }
            }
        }
        else if(cmd == "ADMIN_REG")
        {
            if(parts.size() >= 3)
            {
                QString acc = parts.at(1);
                QString pwd = parts.at(2);
                if(acc.isEmpty() || pwd.isEmpty())
                {
                    senderClient->write("REG_FAIL|empty\n");
                    return;
                }
                QString sqlCheck = QString("SELECT * FROM accpass WHERE account='%1';").arg(acc);
                if(query.exec(sqlCheck) && query.next())
                {
                    senderClient->write("REG_FAIL|exists\n");
                    qDebug() << "注册失败，账号已存在:" << acc;
                }
                else
                {
                    QString sqlInsert = QString("INSERT INTO accpass(account,password) VALUES('%1','%2');").arg(acc).arg(pwd);
                    if(query.exec(sqlInsert))
                    {
                        senderClient->write("REG_OK\n");
                        qDebug() << "注册成功:" << acc;
                    }
                    else
                    {
                        senderClient->write("REG_FAIL|error\n");
                        qDebug() << "注册失败:" << db.lastError();
                    }
                }
            }
        }
        else if(cmd == "ADMIN_ADD_DISH")
        {
            // 上架新菜品：ADMIN_ADD_DISH|菜名|价格
            {
                QString dishName = parts.at(1);
                double price = parts.at(2).toDouble();
                qDebug() << "管理员添加菜品:" << dishName << "价格" << price;
                QString  sqlinsert = QString ("INSERT INTO addmenu(AddName,Number,Price) VALUES('%1',0,0);")
                        .arg(dishName);
                if(!query.exec(sqlinsert))
                {
                    qDebug()<<"error failed to insert record"<<db.lastError();
                }
                else
                {
                    //通知所有客户端：这道菜已下架（顾客端点餐页会把它置灰不可点）
                    QString msg = QString("MENU_ADD_SHELF|%1\n").arg(dishName);
                    for(QTcpSocket *client : clientList)
                    {
                        if(client->state() == QAbstractSocket::ConnectedState)
                        {
                            client->write(msg.toUtf8());
                        }
                    }
                    qDebug() << "已广播上架:" << dishName;
                }
            }
        }
        else if(cmd == "ADMIN_DEL_DISH")
        {
            // 下架菜品：ADMIN_DEL_DISH|菜名
            {
                QString dishName = parts.at(1);
                qDebug() << "管理员删除菜品（下架）:" << dishName;
                QString sqldelete = QString("delete from addmenu where AddName='%1';")
                        .arg(dishName);
                if(!query.exec(sqldelete))
                {
                    qDebug() << "Error Failed to delete record"<<db.lastError();
                }
                else
                {
                    //通知所有客户端：这道菜已下架（顾客端点餐页会把它置灰不可点）
                    QString msg = QString("MENU_OFF_SHELF|%1\n").arg(dishName);
                    for(QTcpSocket *client : clientList)
                    {
                        if(client->state() == QAbstractSocket::ConnectedState)
                        {
                            client->write(msg.toUtf8());
                        }
                    }
                    qDebug() << "已广播下架:" << dishName;
                }
            }
        }
        else if(cmd == "ADMIN_UPDATE_NUMBER")
        {
            // 修改库存数量：ADMIN_UPDATE_NUMBER|菜名|数量
            {
                QString dishName = parts.at(1);
                int count = parts.at(2).toInt();
                QString sqlupdata = QString("UPDATE addmenu set Number=%1 where AddName='%2';")
                        .arg(count)
                        .arg(dishName);
                if(!query.exec(sqlupdata))
                {
                    qDebug() << "Error Failed to update record"<<db.lastError();
                }
                //广播数量变化
                broadcastMenuUpdate(dishName);
            }
        }
        // ==================== 三、客户点餐 ====================

        else if(cmd == "CUSTOM_GET_MENU")
        {
            // 客户打开点餐页，请求完整菜单
            QString sqlSelect = QString("select * from addmenu");
            if(!query.exec(sqlSelect))
            {
                qDebug() << "执行搜索失败"<<db.lastError();
            }
            else
            {
                while(query.next())
                {
                    QString data = QString("MENU_SET|%1|%2|%3\n")
                                            .arg(query.value("AddName").toString())
                                            .arg(query.value("Number").toString())
                                            .arg(query.value("Price").toString());
                    senderClient->write(data.toUtf8());
                }
                senderClient->write("MENU_LAST\n");
                qDebug() << "已向客户发送完整菜单";
            }
        }
        else if(cmd == "CUSTOM_ADD_ORDER")
        {
            // 客户点一份菜：CUSTOM_ADD_ORDER|菜名（库存-1，CASE 防止超卖）
            if(parts.size() >= 2)
            {
                QString dishName = parts.at(1);
                QString sql = QString("UPDATE addmenu SET Number = CASE WHEN Number>0 THEN Number-1 ELSE 0 END WHERE AddName='%1';")
                        .arg(dishName);
                if(query.exec(sql))
                {
                    if(query.numRowsAffected() > 0)
                    {
                        //查询这道菜的价格
                        QString sqlSelect = QString("select Price from addmenu where AddName='%1';")
                                .arg(dishName);
                        if(!query.exec(sqlSelect))
                        {
                            qDebug() << "执行搜索失败"<<db.lastError();
                            continue;
                        }
                        double price = 0.0;
                        if(query.next())   // 必须 next() 移动到第一行，才能取到值
                        {
                            price = query.value("Price").toDouble();
                        }

                        qDebug()<<"价格是："<<price;
                        
                        //真的扣掉了库存，广播给所有客户端
                        qDebug() << "客户点餐成功，库存-1:" << dishName;
                        broadcastMenuUpdate(dishName);

                        // 返回点餐成功+价格，让顾客端添加到订单栏
                        QString success = QString("ORDER_SUCCESS|%1|%2\n").arg(dishName).arg(price);
                        senderClient->write(success.toUtf8());
                    }
                    else
                    {
                        //库存已经是0，通知这位客户"售罄"
                        QString fail = QString("ORDER_FAIL|%1\n").arg(dishName);
                        senderClient->write(fail.toUtf8());
                        qDebug() << "库存不足，拒绝下单:" << dishName;
                    }
                }
                else
                {
                    qDebug() << "库存-1失败:" << db.lastError();
                }
            }
        }
        else if(cmd == "CUSTOM_DEL_ORDER")
        {
            // 客户退一份菜：CUSTOM_DEL_ORDER|菜名（库存+1）
            if(parts.size() >= 2)
            {
                QString dishName = parts.at(1);
                qDebug() << "客户退菜，库存+1:" << dishName;
                QString sql = QString("UPDATE addmenu SET Number=Number+1 WHERE AddName='%1';")
                        .arg(dishName);
                if(query.exec(sql))
                {
                    broadcastMenuUpdate(dishName);
                }
                else
                {
                    qDebug() << "库存+1失败:" << db.lastError();
                }
            }
        }
        else if(cmd == "CUSTOM_FINISH_ORDER")
        {
            // 客户结账：CUSTOM_FINISH_ORDER|座位号|总价|菜名1:数量1:单价1,菜名2:数量2:单价2
            if(parts.size() >= 4)
            {
                int seat = parts.at(1).toInt();
                double total = parts.at(2).toDouble();
                QStringList itemList = parts.at(3).split(",");

                //订单序号独立记录：取数据库当前最大序号+1，这一单所有菜共用一个序号
                //（不能用内存计数器 customId，服务器重启会清零导致重复）
                int orderId = 1;
                QString sqlMax = QString("SELECT MAX(OrderID) FROM ordermenu;");
                if(query.exec(sqlMax) && query.next())
                {
                    orderId = query.value(0).toInt() + 1;
                }
                qDebug() << "新订单序号:" << orderId << "桌子:" << seat << "总价:" << total;

                for(const QString &itemStr : itemList)
                {
                    if(itemStr.isEmpty())
                    {
                        continue;
                    }
                    QStringList fields = itemStr.split(":");
                    if(fields.size() < 3)
                    {
                        continue;
                    }
                    //每道菜一行记录：订单号，座位号、总价、菜名、数量、单价
                    
                    QString sql = QString("INSERT INTO ordermenu(OrderID,OrderCustom,OrderAllPrice,OrderMenuName,OrderMenuNumber,OrderPrice) "
                                          "VALUES(%1,%2,%3,'%4',%5,%6);")
                            .arg(orderId)
                            .arg(seat)
                            .arg(total)
                            .arg(fields.at(0))
                            .arg(fields.at(1).toInt())
                            .arg(fields.at(2).toDouble());
                    if(!query.exec(sql))
                    {
                        qDebug() << "记录订单失败:" << db.lastError();
                    }
                }
                qDebug() << "已记录" << seat << "号桌订单，共" << itemList.size() << "道菜，总价" << total;

                // 标记座位为占用
                bool alreadyOcc = false;
                for(int n : customNumber)
                {
                    if(n == seat) alreadyOcc = true;
                }
                if(!alreadyOcc)
                    customNumber.push_back(seat);
                query.exec(QString("UPDATE seatinfo SET Occupied=1 WHERE SeatNum=%1;").arg(seat));

                // 广播订单 + 座位状态给所有客户端
                QString orderMsg = QString("ORDER_INFO|%1|%2|%3\n").arg(seat).arg(total).arg(parts.at(3));
                for(QTcpSocket *client : clientList)
                {
                    if(client->state() == QAbstractSocket::ConnectedState)
                        client->write(orderMsg.toUtf8());
                }
                qDebug() << "广播订单:" << orderMsg;

                QStringList occList;
                if(query.exec("SELECT SeatNum FROM seatinfo WHERE Occupied=1;"))
                {
                    while(query.next())
                        occList << query.value(0).toString();
                }
                if(!occList.isEmpty())
                {
                    QString seatMsg = QString("SEAT_STATE|%1\n").arg(occList.join(","));
                    for(QTcpSocket *client : clientList)
                    {
                        if(client->state() == QAbstractSocket::ConnectedState)
                            client->write(seatMsg.toUtf8());
                    }
                    qDebug() << "广播座位占用:" << seatMsg;
                }
            }
        }

        // ==================== 四、订单查询 ====================

        else if(cmd == "ADMIN_LOOK_ORDER")
        {
            // 管理员请求历史订单：按订单号分组，逐条回发
            qDebug() << "管理员请求历史订单";
            QString sqlOrders = QString("SELECT OrderID,OrderCustom,OrderAllPrice,OrderMenuName,OrderMenuNumber,OrderPrice "
                                        "FROM ordermenu ORDER BY OrderID;");
            if(!query.exec(sqlOrders))
            {
                qDebug() << "查询历史订单失败:" << db.lastError();
            }
            else
            {
                int curOrder = -1;
                int curSeat = 0;
                double curTotal = 0;
                QString items;

                auto flushOrder = [&]() {
                    if(curOrder >= 0 && !items.isEmpty())
                    {
                        QString orderData = QString("ORDER_INFO|%1|%2|%3\n")
                                .arg(curSeat).arg(curTotal).arg(items);
                        senderClient->write(orderData.toUtf8());
                        qDebug() << "已发送历史订单:" << orderData;
                    }
                };

                while(query.next())
                {
                    int orderId = query.value("OrderID").toInt();
                    if(orderId != curOrder)
                    {
                        flushOrder();
                        curOrder = orderId;
                        curSeat = query.value("OrderCustom").toInt();
                        curTotal = query.value("OrderAllPrice").toDouble();
                        items.clear();
                    }
                    if(!items.isEmpty()) items += ",";
                    items += QString("%1:%2:%3")
                            .arg(query.value("OrderMenuName").toString())
                            .arg(query.value("OrderMenuNumber").toInt())
                            .arg(query.value("OrderPrice").toDouble());
                }
                flushOrder();
                qDebug() << "历史订单发送完毕";
            }
        }
        // ==================== 五、座位管理 ====================

        else if(cmd == "GET_SEAT_INFO")
        {
            // 客户端请求当前座位状态
            QStringList occupiedList;
            if(query.exec("SELECT SeatNum FROM seatinfo WHERE Occupied=1;"))
            {
                while(query.next())
                    occupiedList << query.value(0).toString();
            }
            QString seatMsg = occupiedList.isEmpty()
                ? QString("SEAT_STATE|0\n")
                : QString("SEAT_STATE|%1\n").arg(occupiedList.join(","));
            senderClient->write(seatMsg.toUtf8());
            qDebug() << "已发送座位信息:" << seatMsg;
        }
        else if(cmd == "ADMIN_TOGGLE_SEAT")
        {
            // 管理员切换座位占用状态：ADMIN_TOGGLE_SEAT|座位号
            if(parts.size() >= 2)
            {
                int seatNum = parts.at(1).toInt();
                QString sqlCheck = QString("SELECT Occupied FROM seatinfo WHERE SeatNum=%1;").arg(seatNum);
                if(query.exec(sqlCheck) && query.next())
                {
                    int occ = query.value(0).toInt();
                    int newOcc = (occ == 1) ? 0 : 1;
                    query.exec(QString("UPDATE seatinfo SET Occupied=%1 WHERE SeatNum=%2;").arg(newOcc).arg(seatNum));
                    qDebug() << "管理员切换座位" << seatNum << "占用:" << occ << "->" << newOcc;

                    // 同步内存容器
                    if(newOcc == 0)
                    {
                        customNumber.erase(
                            std::remove(customNumber.begin(), customNumber.end(), seatNum),
                            customNumber.end());
                    }
                    else
                    {
                        bool found = false;
                        for(int n : customNumber)
                        {
                            if(n == seatNum) found = true;
                        }
                        if(!found) customNumber.push_back(seatNum);
                    }

                    // 广播最新座位状态给所有客户端
                    QStringList occList;
                    if(query.exec("SELECT SeatNum FROM seatinfo WHERE Occupied=1;"))
                    {
                        while(query.next())
                            occList << query.value(0).toString();
                    }
                    QString seatMsg = occList.isEmpty()
                        ? QString("SEAT_STATE|0\n")
                        : QString("SEAT_STATE|%1\n").arg(occList.join(","));
                    for(QTcpSocket *client : clientList)
                    {
                        if(client->state() == QAbstractSocket::ConnectedState)
                            client->write(seatMsg.toUtf8());
                    }
                    qDebug() << "广播座位占用:" << seatMsg;
                }
            }
        }
        else
        {
            qDebug() << "未知命令:" << line;
        }
    }
}

void MainWindow::broadcastMenuUpdate(const QString &dishName)
{
    // 查询该菜最新的库存和价格，广播给所有已连接的客户端
    QString sql = QString("select * from addmenu where AddName='%1';").arg(dishName);
    if(query.exec(sql) && query.next())
    {
        QString data = QString("MENU_UPDATE|%1|%2|%3\n")
                .arg(query.value("AddName").toString())
                .arg(query.value("Number").toString())
                .arg(query.value("Price").toString());
        for(QTcpSocket *client : clientList)
        {
            if(client->state() == QAbstractSocket::ConnectedState)
                client->write(data.toUtf8());
        }
        qDebug() << "广播菜单更新:" << data;
    }
}

void MainWindow::onRecvDataSlot()
{
    // 获取信号的发送者，确定是哪个客户端发来的数据
    QTcpSocket *client = (QTcpSocket*)this->sender();
    QByteArray data = client->readAll();
    serverMenu(data, client);
}

void MainWindow::mainWindowInit()
{
    //this->setWindowFlags(Qt::FramelessWindowHint); // 设置无边框
    ui->centralwidget->installEventFilter(this);   // 安装事件过滤器

    eInput = new easyInput(this);      //输入法实例化
    eInput->installEventFilter(this);  //安装事件过滤器
    inputFlag = true;
    ui->centralwidget->setFocus();   // 界面初始化时，先把焦点在menu处，否则输入法会先出现
}
