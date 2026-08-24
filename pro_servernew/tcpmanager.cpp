#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QHostAddress>
#include <QPushButton>

#include "logpage.h"

// ==================== 构造函数：初始化界面、TCP 连接、座位按钮 ====================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    orderlist = nullptr;

    // ==================== TCP 连接服务器 ====================
    tcpSocket = new QTcpSocket;
    tcpSocket->connectToHost(QHostAddress("192.168.61.143"), 8888);
    connect(tcpSocket, &QTcpSocket::connected, this, &MainWindow::onConnectedSlot);
    connect(tcpSocket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error),
            this, &MainWindow::onErrorSlot);
    connect(tcpSocket, &QTcpSocket::readyRead, this, &MainWindow::onRecvDataSlot);

    // ==================== 登录页面 ====================
    loginPage = new LogPage(this);
    loginPage->show();
    this->hide();

    // ==================== 座位按钮绑定 ====================
    for(int i = 1; i <= 16; i++)
    {
        QPushButton *btn = findChild<QPushButton*>(QString("pushButton_%1").arg(i));
        if(btn)
        {
            connect(btn, &QPushButton::clicked, this, [=]() {
                QString msg = QString("ADMIN_TOGGLE_SEAT|%1\n").arg(i);
                tcpSocket->write(msg.toUtf8());
                qDebug() << "发送切换座位:" << msg;
            });
        }
    }
}

// ==================== 析构函数 ====================

MainWindow::~MainWindow()
{
    delete ui;
}

// ==================== TCP 连接回调 ====================

void MainWindow::onErrorSlot()
{
    qDebug() << "TCP连接失败:" << tcpSocket->errorString();
    EazeMessbox(QString("连接服务器失败：%1").arg(tcpSocket->errorString()), false, "");
}

void MainWindow::onConnectedSlot()
{
    qDebug() << "TCP连接成功，等待登录";
}
