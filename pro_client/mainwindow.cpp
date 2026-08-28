#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "mySql.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    mainWindowInit();
    customId = 0;

    // ===================== 数据库建表与默认数据初始化 =====================
    // 建表（addmenu/ordermenu/seatinfo/accpass）与默认数据
    // （管理员账号、16 个座位）已抽取到 mySql.cpp 的 initTables() 中
    initTables();

    // ===================== TCP 服务器启动 =====================

    tcpServer = new QTcpServer;
    tcpServer->listen(QHostAddress("192.168.61.118"), 8888);
    connect(tcpServer, &QTcpServer::newConnection, this, &MainWindow::onRecvNewClientSlot);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onRecvNewClientSlot()
{
    //接收客户端链接，设置对象指针
    QTcpSocket *clientSocket =  tcpServer->nextPendingConnection();
    //将每次连接上来的客户端对象指针存储到容器中
     clientList.push_back(clientSocket);

     //4、当有数据发送过来的时候，clientSocket 对象会自动发射 readyRead信号，关联槽函数，在槽函数中获取对方发来的数据
     connect(clientSocket,&QTcpSocket::readyRead,this,&MainWindow::onRecvDataSlot);
}

void MainWindow::onRecvDataSlot()
{
    // 获取信号的发送者，确定是哪个客户端发来的数据
    QTcpSocket *client = (QTcpSocket*)this->sender();
    QByteArray data = client->readAll();
    serverMenu(data, client);
}


void MainWindow::broadcastMenuUpdate(const QString &dishName)
{
    // 查询该菜最新的库存和价格，广播给所有已连接的客户端
    QString sql = QString("select * from addmenu where AddName='%1';").arg(dishName);
    if(query.exec(sql) && query.next())
    {
        QString data = QString("MENU_UPDATE|%1|%2|%3\n")
                .arg(query.value("AddName").toString())
                .arg(query.value("Number").toString())
                .arg(query.value("Price").toString());
        for(QTcpSocket *client : clientList)
        {
            if(client->state() == QAbstractSocket::ConnectedState)
                client->write(data.toUtf8());
        }
        qDebug() << "广播菜单更新:" << data;
    }
}


void MainWindow::mainWindowInit()
{
    //this->setWindowFlags(Qt::FramelessWindowHint); // 设置无边框
    ui->centralwidget->installEventFilter(this);   // 安装事件过滤器

    eInput = new easyInput(this);      //输入法实例化
    eInput->installEventFilter(this);  //安装事件过滤器
    inputFlag = true;
    ui->centralwidget->setFocus();   // 界面初始化时，先把焦点在menu处，否则输入法会先出现
}
