#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMenuBar>
#include <QTextEdit>
#include "easyInput/easyinput.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QStringList>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    void serverMenu(QByteArray data, QTcpSocket *senderClient);
    void broadcastMenuUpdate(const QString &dishName);   // 广播某道菜的最新库存/价格给所有客户端

public slots:
    void  onRecvNewClientSlot();
    void  onRecvDataSlot();

private:
    Ui::MainWindow *ui;
    void mainWindowInit();

    // ===== 消息处理子函数（实现见 servermsg.cpp）=====
    // serverMenu 只负责按指令分发，每个指令由对应的 handle 函数处理
    void handleAdminLogin(const QStringList &parts, QTcpSocket *senderClient);
    void handleAdminReg(const QStringList &parts, QTcpSocket *senderClient);
    void handleMenuUpdatePrice(const QStringList &parts, QTcpSocket *senderClient);
    void handleMenuAddDish(const QStringList &parts, QTcpSocket *senderClient);
    void handleMenuDelDish(const QStringList &parts, QTcpSocket *senderClient);
    void handleMenuUpdateNumber(const QStringList &parts, QTcpSocket *senderClient);
    void handleCustomerGetMenu(const QStringList &parts, QTcpSocket *senderClient);
    void handleCustomerAddOrder(const QStringList &parts, QTcpSocket *senderClient);
    void handleCustomerDelOrder(const QStringList &parts, QTcpSocket *senderClient);
    void handleCustomerFinishOrder(const QStringList &parts, QTcpSocket *senderClient);
    void handleAdminLookOrder(const QStringList &parts, QTcpSocket *senderClient);
    void handleSeatInfo(const QStringList &parts, QTcpSocket *senderClient);
    void handleSeatToggle(const QStringList &parts, QTcpSocket *senderClient);

    //全局容器记录目前座位已经坐人的情况
    std::vector<int> customNumber;

    int customId;

    easyInput *eInput;
    bool   inputFlag;   //是否开启输入法标志位

    QTcpServer *tcpServer;
    //每次有新的客户端连接上来的时候，把该客户端的对象指针存储到链表容器中
    QList<QTcpSocket*> clientList;
};
#endif // MAINWINDOW_H
