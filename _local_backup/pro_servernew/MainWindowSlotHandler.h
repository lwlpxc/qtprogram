﻿#ifndef MAINWINDOWSLOTHANDLER_H
#define MAINWINDOWSLOTHANDLER_H

#include <QObject>
#include <QTcpSocket>

class MainWindow;
class QLineEdit;

/**
 * @brief 主窗口按钮槽函数模块（独立 cpp 处理）
 *
 * 专门处理 MainWindow 中三个功能按钮的点击逻辑：
 *   - "添加菜品"按钮（pushButton_0）
 *   - "订单管理"按钮（pushButton_order）
 *   - "退出登录"按钮（pushButton_log）
 *
 * 设计要点：
 * - 通过依赖注入接收 MainWindow、QTcpSocket、菜名输入框，不直接 new 业务对象
 * - 需要主窗口介入的操作（开子窗口、切回登录页）通过信号让 MainWindow 执行
 * - 与 MainWindow 解耦：按钮逻辑不再堆在 mainwindow.cpp 里
 */
class MainWindowSlotHandler : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数（依赖注入）
     * @param mainWindow 主窗口指针（调用 isDishExists / addNewDish 等公开方法）
     * @param tcpSocket 与服务器通信的 socket
     * @param nameEdit 新菜名输入框（ui->lineEdit_2）
     * @param parent 父对象
     */
    explicit MainWindowSlotHandler(MainWindow *mainWindow, QTcpSocket *tcpSocket,
                                   QLineEdit *nameEdit, QObject *parent = nullptr);

public slots:
    /**
     * @brief "添加菜品"按钮点击（原 on_pushButton_0_clicked）
     */
    void onAddDishClicked();

    /**
     * @brief "订单管理"按钮点击（原 on_pushButton_order_clicked）
     */
    void onOpenOrderClicked();

    /**
     * @brief "退出登录"按钮点击（原 on_pushButton_log_clicked）
     */
    void onBackToLoginClicked();

signals:
    /**
     * @brief 请求主窗口打开订单管理子窗口
     * MainWindow 接收后创建/显示 addmenu 窗口（窗口生命周期归 MainWindow 管）
     */
    void requestOpenOrderWindow();

    /**
     * @brief 请求主窗口返回登录页
     * MainWindow 接收后隐藏自己并显示 loginPage
     */
    void requestBackToLogin();

private:
    MainWindow *m_mainWindow;   // 主窗口指针
    QTcpSocket *m_tcpSocket;    // 与服务器通信的 socket
    QLineEdit *m_nameEdit;      // 新菜名输入框（ui->lineEdit_2）
};

#endif // MAINWINDOWSLOTHANDLER_H
