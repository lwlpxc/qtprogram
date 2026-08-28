#include "mainwindow.h"

#include <QDebug>
#include <QHostAddress>

// ==================== TCP 连接模块 ====================
// 本文件集中管理 MainWindow 的 TCP 连接逻辑：
//   - initTcpConnection()  创建套接字、连接服务器、绑定信号槽
//   - onConnectedSlot()    连接成功回调
//   - onErrorSlot()        连接失败回调
// 这样主窗口构造函数保持简洁，TCP 相关代码可以独立维护。

// ==================== 初始化 TCP 连接 ====================
// 创建 QTcpSocket 并连接到服务器，然后绑定各个信号对应的槽函数
void MainWindow::initTcpConnection()
{
    // 创建 TCP 套接字对象
    tcpSocket = new QTcpSocket;

    // 连接服务器（IP 与端口可根据实际部署环境修改）
    tcpSocket->connectToHost(QHostAddress("192.168.61.118"), 8888);

    // 连接成功时触发 onConnectedSlot
    connect(tcpSocket, &QTcpSocket::connected, this, &MainWindow::onConnectedSlot);

    // 连接出错时触发 onErrorSlot
    connect(tcpSocket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error),
            this, &MainWindow::onErrorSlot);

    // 服务器有数据到达时触发 onRecvDataSlot（数据解析逻辑在 mainwindow.cpp 中）
    connect(tcpSocket, &QTcpSocket::readyRead, this, &MainWindow::onRecvDataSlot);
}

// ==================== TCP 连接成功回调 ====================
void MainWindow::onConnectedSlot()
{
    qDebug() << "TCP连接成功，等待登录";
}

// ==================== TCP 连接失败回调 ====================
void MainWindow::onErrorSlot()
{
    qDebug() << "TCP连接失败:" << tcpSocket->errorString();
    EazeMessbox(QString("连接服务器失败：%1").arg(tcpSocket->errorString()), false, "");
}
