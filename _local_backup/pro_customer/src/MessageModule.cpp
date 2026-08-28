/**
 * @file MessageModule.cpp
 * @brief 消息处理模块 - 实现
 *
 * 解析订单、座位、菜单等各类服务器消息，并分派到UI设置模块。
 */

#include "MessageModule.h"
#include "UISetupModule.h"
#include <QDebug>

MessageModule::MessageModule(UISetupModule *uiSetup, QObject *parent)
    : QObject(parent)
    , m_uiSetup(uiSetup)
{
}

bool MessageModule::handleMessage(const QString &message)
{
    if(message.isEmpty())
        return false;

    QStringList parts = message.split("|");
    if(parts.isEmpty())
        return false;

    QString cmd = parts.at(0);

    // ==================== 订单消息 ====================

    if(cmd == "ORDER_SUCCESS")
    {
        // 点餐成功：菜名|单价
        if(parts.size() >= 3)
        {
            QString dishName = parts.at(1);
            double price = parts.at(2).toDouble();
            m_uiSetup->addDishToOrder(dishName, price);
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
            emit seatStateChanged(seatList);
            log(QString("处理SEAT_STATE: %1").arg(seatList));
        }
        return true;
    }

    // ==================== 菜单消息 ====================

    else if(cmd == "MENU_SET")
    {
        // 收到一条菜单：菜名|库存数量|价格
        if(parts.size() >= 4)
        {
            QString dishName = parts.at(1);
            int number = parts.at(2).toInt();
            double price = parts.at(3).toDouble();
            m_uiSetup->addDishToMenu(dishName, number, price);
            log(QString("处理MENU_SET: %1, 库存=%2, 价格=%3").arg(dishName).arg(number).arg(price));
        }
        return true;
    }
    else if(cmd == "MENU_LAST")
    {
        // 菜单发送完毕
        m_uiSetup->createAddButton();
        log("处理MENU_LAST: 菜单接收完毕");
        return true;
    }
    else if(cmd == "MENU_UPDATE")
    {
        // 实时库存更新：菜名|新库存
        if(parts.size() >= 3)
        {
            QString dishName = parts.at(1);
            int newNumber = parts.at(2).toInt();
            m_uiSetup->updateDishNumber(dishName, newNumber);
            log(QString("处理MENU_UPDATE: %1 -> %2").arg(dishName).arg(newNumber));
        }
        return true;
    }
    else if(cmd == "MENU_UPDATE_PRICE")
    {
        // 实时价格更新：菜名|新价格
        if(parts.size() >= 3)
        {
            QString dishName = parts.at(1);
            double newPrice = parts.at(2).toDouble();
            m_uiSetup->updateDishPrice(dishName, newPrice);
            log(QString("处理MENU_UPDATE_PRICE: %1 -> %2").arg(dishName).arg(newPrice));
        }
        return true;
    }
    else if(cmd == "MENU_ADD_SHELF")
    {
        // 菜品上架
        if(parts.size() >= 2)
        {
            QString dishName = parts.at(1);
            m_uiSetup->addDishToShelf(dishName);
            log(QString("处理MENU_ADD_SHELF: %1").arg(dishName));
        }
        return true;
    }
    else if(cmd == "MENU_DEL_SHELF")
    {
        // 菜品下架
        if(parts.size() >= 2)
        {
            QString dishName = parts.at(1);
            m_uiSetup->removeDishFromShelf(dishName);
            log(QString("处理MENU_DEL_SHELF: %1").arg(dishName));
        }
        return true;
    }

    return false;   // 未识别的命令
}

void MessageModule::log(const QString &message)
{
    qDebug() << "[MessageModule]" << message;
}
