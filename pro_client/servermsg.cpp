#include "mainwindow.h"
#include "mySql.h"

#include <QDebug>
#include <algorithm>

// ==================== 服务器消息接收与处理模块 ====================
// 本文件集中管理服务器端（pro_client）的 TCP 消息接收与业务处理：
//
//   1. serverMenu()：消息分发器。读取并拆分数据，按指令名（cmd）把处理
//      委托给对应的 handle 函数，避免一个函数里堆一大堆 if-else。
//   2. handleXxx()：每个指令一个独立的处理函数，职责单一、便于阅读维护。
//   3. onRecvDataSlot()：readyRead 槽函数，接收某个客户端发来的数据。
//
//   指令列表：
//     - 管理员：登录/注册（ADMIN_LOG / ADMIN_REG）、改价、上架、下架、改库存、查订单
//     - 客户：  请求菜单、点餐、退菜、结账
//     - 座位：  查询座位、切换座位
//
//   说明：TCP 服务器本身（QTcpServer、新客户端接入）仍在 mainwindow.cpp 中，
//   本文件只负责"收到数据后如何解析和处理"。


// ==================== serverMenu：消息分发器 ====================
// 1) 把收到的数据按 \n 拆成多条消息（防粘包）
// 2) 每条消息按 | 拆出指令名 cmd
// 3) 根据 cmd 分发到对应的 handle 处理函数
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

        // ==================== 指令分发 ====================
        // 一、账号认证
        if(cmd == "ADMIN_LOG")                     handleAdminLogin(parts, senderClient);
        else if(cmd == "ADMIN_REG")                handleAdminReg(parts, senderClient);
        // 二、菜单管理
        else if(cmd == "ADMIN_UPDATE_PRICE")       handleMenuUpdatePrice(parts, senderClient);
        else if(cmd == "ADMIN_ADD_DISH")           handleMenuAddDish(parts, senderClient);
        else if(cmd == "ADMIN_DEL_DISH")           handleMenuDelDish(parts, senderClient);
        else if(cmd == "ADMIN_UPDATE_NUMBER")      handleMenuUpdateNumber(parts, senderClient);
        // 三、客户点餐
        else if(cmd == "CUSTOM_GET_MENU")          handleCustomerGetMenu(parts, senderClient);
        else if(cmd == "CUSTOM_ADD_ORDER")         handleCustomerAddOrder(parts, senderClient);
        else if(cmd == "CUSTOM_DEL_ORDER")         handleCustomerDelOrder(parts, senderClient);
        else if(cmd == "CUSTOM_FINISH_ORDER")      handleCustomerFinishOrder(parts, senderClient);
        // 四、订单查询
        else if(cmd == "ADMIN_LOOK_ORDER")         handleAdminLookOrder(parts, senderClient);
        // 五、座位管理
        else if(cmd == "GET_SEAT_INFO")            handleSeatInfo(parts, senderClient);
        else if(cmd == "ADMIN_TOGGLE_SEAT")        handleSeatToggle(parts, senderClient);
        else
        {
            qDebug() << "未知命令:" << line;
        }
    }
}


// ==================== 处理：管理员登录 ====================
// ADMIN_LOG|账号|密码
// 校验通过后：回发 LOGIN_OK，并推送菜单、座位状态、历史订单
void MainWindow::handleAdminLogin(const QStringList &parts, QTcpSocket *senderClient)
{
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

            // 推送历史订单（按订单号分组，逐单回发）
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


// ==================== 处理：管理员注册 ====================
// ADMIN_REG|账号|密码
void MainWindow::handleAdminReg(const QStringList &parts, QTcpSocket *senderClient)
{
    if(parts.size() >= 3)
    {
        QString acc = parts.at(1);
        QString pwd = parts.at(2);
        if(acc.isEmpty() || pwd.isEmpty())
        {
            senderClient->write("REG_FAIL|empty\n");
            return;   // 原代码此处为 continue（跳出本消息处理），函数内改为 return 效果一致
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


// ==================== 处理：管理员修改价格 ====================
// ADMIN_UPDATE_PRICE|菜名|新价格，改完后广播给所有客户端
void MainWindow::handleMenuUpdatePrice(const QStringList &parts, QTcpSocket *senderClient)
{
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


// ==================== 处理：管理员上架新菜品 ====================
// ADMIN_ADD_DISH|菜名|价格
void MainWindow::handleMenuAddDish(const QStringList &parts, QTcpSocket *senderClient)
{
    {
        QString dishName = parts.at(1);
        double price = parts.at(2).toDouble();
        qDebug() << "管理员添加菜品:" << dishName << "价格" << price;
        QString sqlinsert = QString("INSERT INTO addmenu(AddName,Number,Price) VALUES('%1',0,0);")
                .arg(dishName);
        if(!query.exec(sqlinsert))
        {
            qDebug()<<"error failed to insert record"<<db.lastError();
        }
        else
        {
            // 通知所有客户端：这道菜已上架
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


// ==================== 处理：管理员下架菜品 ====================
// ADMIN_DEL_DISH|菜名
void MainWindow::handleMenuDelDish(const QStringList &parts, QTcpSocket *senderClient)
{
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
            // 通知所有客户端：这道菜已下架（顾客端点餐页会把它置灰不可点）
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


// ==================== 处理：管理员修改库存 ====================
// ADMIN_UPDATE_NUMBER|菜名|数量
void MainWindow::handleMenuUpdateNumber(const QStringList &parts, QTcpSocket *senderClient)
{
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
        // 广播数量变化
        broadcastMenuUpdate(dishName);
    }
}


// ==================== 处理：管理员切换座位占用状态 ====================
// ADMIN_TOGGLE_SEAT|座位号：占用??空闲，并广播最新座位状态
void MainWindow::handleSeatToggle(const QStringList &parts, QTcpSocket *senderClient)
{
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

// ==================== 处理：客户请求菜单 ====================
// CUSTOM_GET_MENU：把数据库中的全部菜品逐条发给该客户端
void MainWindow::handleCustomerGetMenu(const QStringList &parts, QTcpSocket *senderClient)
{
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


// ==================== 处理：客户点一份菜 ====================
// CUSTOM_ADD_ORDER|菜名：库存 -1（CASE 防止超卖），成功后广播并返回价格
void MainWindow::handleCustomerAddOrder(const QStringList &parts, QTcpSocket *senderClient)
{
    if(parts.size() >= 2)
    {
        QString dishName = parts.at(1);
        QString sql = QString("UPDATE addmenu SET Number = CASE WHEN Number>0 THEN Number-1 ELSE 0 END WHERE AddName='%1';")
                .arg(dishName);
        if(query.exec(sql))
        {
            if(query.numRowsAffected() > 0)
            {
                // 查询这道菜的价格
                QString sqlSelect = QString("select Price from addmenu where AddName='%1';")
                        .arg(dishName);
                if(!query.exec(sqlSelect))
                {
                    qDebug() << "执行搜索失败"<<db.lastError();
                    return;   // 原代码此处为 continue，函数内改为 return 效果一致
                }
                double price = 0.0;
                if(query.next())   // 必须 next() 移动到第一行，才能取到值
                {
                    price = query.value("Price").toDouble();
                }

                qDebug()<<"价格是："<<price;

                // 真的扣掉了库存，广播给所有客户端
                qDebug() << "客户点餐成功，库存-1:" << dishName;
                broadcastMenuUpdate(dishName);

                // 返回点餐成功+价格，让顾客端添加到订单栏
                QString success = QString("ORDER_SUCCESS|%1|%2\n").arg(dishName).arg(price);
                senderClient->write(success.toUtf8());
            }
            else
            {
                // 库存已经是0，通知这位客户"售罄"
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


// ==================== 处理：客户退一份菜 ====================
// CUSTOM_DEL_ORDER|菜名：库存 +1
void MainWindow::handleCustomerDelOrder(const QStringList &parts, QTcpSocket *senderClient)
{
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


// ==================== 处理：客户结账 ====================
// CUSTOM_FINISH_ORDER|座位号|总价|菜名1:数量1:单价1,菜名2:数量2:单价2
// 把整单写入订单表、标记座位占用，并广播订单 + 座位状态
void MainWindow::handleCustomerFinishOrder(const QStringList &parts, QTcpSocket *senderClient)
{
    if(parts.size() >= 4)
    {
        int seat = parts.at(1).toInt();
        double total = parts.at(2).toDouble();
        QStringList itemList = parts.at(3).split(",");

        // 订单序号独立记录：取数据库当前最大序号+1，这一单所有菜共用一个序号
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
            // 每道菜一行记录：订单号、座位号、总价、菜名、数量、单价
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


// ==================== 处理：管理员查询历史订单 ====================
// ADMIN_LOOK_ORDER：按订单号分组，逐条回发
void MainWindow::handleAdminLookOrder(const QStringList &parts, QTcpSocket *senderClient)
{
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


// ==================== 处理：客户端查询座位状态 ====================
// GET_SEAT_INFO：回发 SEAT_STATE（无人则为 0）
void MainWindow::handleSeatInfo(const QStringList &parts, QTcpSocket *senderClient)
{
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



