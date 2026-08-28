/**
 * @file OrderMessageHandler.cpp
 * @brief 订单消息处理模块 - 实现
 *
 * 解析ORDER_SUCCESS和SEAT_STATE消息，委托OrderManager处理。
 */

#include "OrderMessageHandler.h"
#include "OrderManager.h"
#include <QDebug>

OrderMessageHandler::OrderMessageHandler(OrderManager *orderManager, QObject *parent)
    : QObject(parent)
    , m_orderManager(orderManager)
{
}

// ============================================================
// OrderMessageHandler::handleMessage —— 订单消息解析器
// ============================================================
// 谁调用我：MainWindow::onDataReceived（收到服务器数据后逐条送进来）
// 我干什么：看消息开头命令，匹配就处理，不匹配返回 false
// 我调用谁：OrderManager（加菜）或发 seatStateChanged 信号（座位）
//
// 支持的消息命令：
//   ORDER_SUCCESS|菜名|单价  -> OrderManager::addDish（跳 OrderManager.cpp）
//   SEAT_STATE|座位列表       -> 发 seatStateChanged 信号（跳回 MainWindow::onSeatStateChanged）
// ============================================================
bool OrderMessageHandler::handleMessage(const QString &message)
{
    if(message.isEmpty())
        return false;

    QStringList parts = message.split("|");
    if(parts.isEmpty())
        return false;

    QString cmd = parts.at(0);

    if(cmd == "ORDER_SUCCESS")
    {
        // 点餐成功：菜名|单价
        if(parts.size() >= 3)
        {
            QString dishName = parts.at(1);
            double price = parts.at(2).toDouble();
            m_orderManager->addDish(dishName, price);   // 跳转：OrderManager.cpp addDish
            log(QString("处理ORDER_SUCCESS: %1, 价格=%2").arg(dishName).arg(price));
        }
        return true;
    }
    else if(cmd == "SEAT_STATE")
    {
        // 座位占用状态
        if(parts.size() >= 2)
        {
            QString seatList = parts.at(1);
            emit seatStateChanged(seatList);   // 跳转：MainWindow::onSeatStateChanged
            log(QString("处理SEAT_STATE: %1").arg(seatList));
        }
        return true;
    }

    return false;   // 不属于此处理器管辖范围
}

QStringList OrderMessageHandler::handledCommands() const
{
    return QStringList{"ORDER_SUCCESS", "SEAT_STATE"};
}

void OrderMessageHandler::log(const QString &message)
{
    qDebug() << "[OrderMessageHandler]" << message;
}
