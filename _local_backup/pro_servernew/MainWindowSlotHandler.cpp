﻿#include "MainWindowSlotHandler.h"
#include "MainWindow.h"
#include <QLineEdit>
#include <QDebug>

MainWindowSlotHandler::MainWindowSlotHandler(MainWindow *mainWindow, QTcpSocket *tcpSocket,
                                             QLineEdit *nameEdit, QObject *parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
    , m_tcpSocket(tcpSocket)
    , m_nameEdit(nameEdit)
{
}

// ============================================================
// onAddDishClicked —— "添加菜品"按钮（原 on_pushButton_0_clicked）
// ============================================================
// 谁调用我：MainWindow 构造函数里 connect 了 pushButton_0 的 clicked
// 逻辑：
//   1. 输入框为空 -> 弹提示
//   2. 菜已存在 -> 弹提示（查重逻辑在 MainWindow::isDishExists）
//   3. 让 MainWindow 往列表插入新菜品行（MainWindow::addDishToUi）
//   4. 发送 ADMIN_ADD_DISH 命令通知服务器上架新菜
// ============================================================
void MainWindowSlotHandler::onAddDishClicked()
{
    QString AddName = m_nameEdit->text();
    if (AddName.isEmpty())
    {
        MainWindow::EazeMessbox("添加错误", true, "菜名不可以为空");
        return;
    }

    // 查重（委托给主窗口，因为 listMenu 是主窗口的私有数据）
    if (m_mainWindow->isDishExists(AddName))
    {
        MainWindow::EazeMessbox("添加错误", true, "这个菜已经有了");
        return;
    }

    // 主窗口往列表插入新菜品（内部会先删按钮行、插完再加回）
    m_mainWindow->addDishToUi(AddName);

    // 通知服务器上架新菜品
    QString msg = QString("ADMIN_ADD_DISH|%1|0\n").arg(AddName);
    m_tcpSocket->write(msg.toUtf8());
    qDebug() << "发送添加菜品:" << msg;
}

// ============================================================
// onOpenOrderClicked —— "订单管理"按钮（原 on_pushButton_order_clicked）
// ============================================================
// 谁调用我：MainWindow 构造函数里 connect 了 pushButton_order 的 clicked
// 逻辑：只发一个 requestOpenOrderWindow 信号，真正开窗由 MainWindow 完成。
//       （窗口生命周期归 MainWindow 管，handler 不自己 new 窗口）
// ============================================================
void MainWindowSlotHandler::onOpenOrderClicked()
{
    emit requestOpenOrderWindow();
}

// ============================================================
// onBackToLoginClicked —— "退出登录"按钮（原 on_pushButton_log_clicked）
// ============================================================
// 谁调用我：MainWindow 构造函数里 connect 了 pushButton_log 的 clicked
// 逻辑：只发一个 requestBackToLogin 信号，隐藏自己/显示登录页/清列表由 MainWindow 完成。
// ============================================================
void MainWindowSlotHandler::onBackToLoginClicked()
{
    emit requestBackToLogin();
}
