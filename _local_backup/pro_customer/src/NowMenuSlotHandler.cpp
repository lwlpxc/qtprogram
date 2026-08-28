/**
 * @file NowMenuSlotHandler.cpp
 * @brief 菜单窗口按钮槽函数模块 - 实现
 *
 * 实现窗口打开时的菜单数据请求等初始化逻辑。
 */

#include "NowMenuSlotHandler.h"
#include <QDebug>

NowMenuSlotHandler::NowMenuSlotHandler(ITcpClient *tcpClient, QObject *parent)
    : QObject(parent)
    , m_tcpClient(tcpClient)
{
}

// ============================================================
// NowMenuSlotHandler::requestMenu —— 请求菜单数据
// ============================================================
// 谁调用我：nowMenu 构造函数（菜单窗口一打开就触发）
// 干什么：发 CUSTOM_GET_MENU 给服务器，服务器会回发一串 MENU_SET + 一条 MENU_LAST
// 回发数据 -> 走 MainWindow::onDataReceived -> MenuMessageHandler -> MenuManager
// ============================================================
void NowMenuSlotHandler::requestMenu()
{
    m_tcpClient->sendData("CUSTOM_GET_MENU\n");
    log("已请求菜单数据");
}

void NowMenuSlotHandler::log(const QString &message)
{
    qDebug() << "[NowMenuSlotHandler]" << message;
}
