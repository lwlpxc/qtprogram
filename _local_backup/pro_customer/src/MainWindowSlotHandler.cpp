/**
 * @file MainWindowSlotHandler.cpp
 * @brief 主窗口按钮槽函数模块 - 实现
 *
 * 实现座位选择、打开菜单、结账等按钮的点击响应逻辑。
 */

#include "MainWindowSlotHandler.h"
#include "OrderManager.h"
#include <QDebug>
#include <QPushButton>

MainWindowSlotHandler::MainWindowSlotHandler(ITcpClient *tcpClient,
                                             OrderManager *orderManager,
                                             QLabel *seatLabel,
                                             QObject *parent)
    : QObject(parent)
    , m_tcpClient(tcpClient)
    , m_orderManager(orderManager)
    , m_seatLabel(seatLabel)
    , m_currentSeat(-1)
{
}

// ============================================================
// MainWindowSlotHandler —— 主窗口按钮逻辑
// ============================================================
// 谁调用我：这些槽函数由 MainWindow::connectModules 里的 connect 连接触发。
//   座位按钮(1~16号) -> onSeatButtonClicked    （setupSeatButtons 里逐个连接）
//   "加菜"按钮      -> onAddMenuClicked
//   "结账"按钮      -> onCheckoutClicked
// ============================================================

void MainWindowSlotHandler::setupSeatButtons(QWidget *window)
{
    // 遍历所有按钮，从名字里解析座位号
    const QList<QPushButton*> allBtns = window->findChildren<QPushButton*>();
    for(QPushButton *btn : allBtns)
    {
        QString name = btn->objectName();
        // 功能按钮跳过
        if(name == "pushButton_addmenu" || name == "pushButton_last")
            continue;

        // 从 pushButton_XX 解析座位号
        int seatNum = 0;
        if(name.startsWith("pushButton_"))
        {
            seatNum = name.mid(QString("pushButton_").length()).toInt();
        }
        if(seatNum <= 0)
            continue;

        connect(btn, &QPushButton::clicked, this, [=]() {
            onSeatButtonClicked(seatNum);
        });
    }
    log("座位按钮初始化完成");
}

int MainWindowSlotHandler::currentSeat() const
{
    return m_currentSeat;
}

void MainWindowSlotHandler::onSeatButtonClicked(int seatNum)
{
    m_seatLabel->setText(QString("当前座位：%1号").arg(seatNum));
    m_currentSeat = seatNum;
    log(QString("选择座位: %1").arg(seatNum));
}

// ============================================================
// onAddMenuClicked —— "加菜"按钮点击
// ============================================================
// 谁调用我：MainWindow 里 pushButton_addmenu 按钮的 clicked 信号
// 逻辑：只发一个 requestOpenMenu 信号，真正开窗由 MainWindow::onOpenMenuRequested 完成。
// （为什么绕一圈？因为 SlotHandler 不该自己 new 窗口，窗口生命周期归 MainWindow 管）
// ============================================================
void MainWindowSlotHandler::onAddMenuClicked()
{
    log("请求打开点餐菜单");
    emit requestOpenMenu();   // 跳转：MainWindow::onOpenMenuRequested
}

// ============================================================
// onCheckoutClicked —— "结账"按钮点击
// ============================================================
// 谁调用我：MainWindow 里 pushButton_last 按钮的 clicked 信号
// 逻辑：
//   1. 没选座 -> 发 requestMessageBox 信号提示（跳 MainWindow::onMessageBoxRequested）
//   2. 订单为空 -> 同样提示
//   3. 生成结账消息（跳 OrderManager::buildCheckoutMessage）并发送给服务器
//   4. 清空本地订单（跳 OrderManager::clear）
// ============================================================
void MainWindowSlotHandler::onCheckoutClicked()
{
    // 验证是否选座
    if(m_currentSeat <= 0)
    {
        emit requestMessageBox("请先选择一个座位");
        return;
    }
    // 验证订单是否为空
    if(m_orderManager->isEmpty())
    {
        emit requestMessageBox("当前订单还没有菜");
        return;
    }
    // 构建结算消息并发送
    QString msg = m_orderManager->buildCheckoutMessage(m_currentSeat);
    m_tcpClient->sendData(msg);
    log(QString("发送结算订单: %1").arg(msg.trimmed()));

    // 清空订单
    m_orderManager->clear();
}

void MainWindowSlotHandler::log(const QString &message)
{
    qDebug() << "[MainWindowSlotHandler]" << message;
}
