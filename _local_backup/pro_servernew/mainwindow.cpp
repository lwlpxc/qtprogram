#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QListWidgetItem>

#include "addmenu.h"
#include "logpage.h"
#include "MainWindowSlotHandler.h"


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    orderlist = nullptr;

    // ==================== TCP 连接服务器 ====================
    tcpSocket = new QTcpSocket;
    tcpSocket->connectToHost(QHostAddress("192.168.61.118"), 8888);
    connect(tcpSocket, &QTcpSocket::connected, this, &MainWindow::onConnectedSlot);
    connect(tcpSocket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error),
            this, &MainWindow::onErrorSlot);
    connect(tcpSocket, &QTcpSocket::readyRead, this, &MainWindow::onRecvDataSlot);

    // ==================== 登录页面 ====================
    loginPage = new LogPage(this);
    loginPage->show();
    this->hide();

    // ==================== 独立按钮处理模块 ====================
    // 添加菜品/订单管理/退出登录 三个按钮的逻辑已抽到 MainWindowSlotHandler
    m_slotHandler = new MainWindowSlotHandler(this, tcpSocket, ui->lineEdit_2, this);
    connect(ui->pushButton_0, &QPushButton::clicked,
            m_slotHandler, &MainWindowSlotHandler::onAddDishClicked);
    connect(ui->pushButton_order, &QPushButton::clicked,
            m_slotHandler, &MainWindowSlotHandler::onOpenOrderClicked);
    connect(ui->pushButton_log, &QPushButton::clicked,
            m_slotHandler, &MainWindowSlotHandler::onBackToLoginClicked);
    // handler 发信号 -> 主窗口执行（开子窗口、切登录页）
    connect(m_slotHandler, &MainWindowSlotHandler::requestOpenOrderWindow,
            this, &MainWindow::onOpenOrderRequested);
    connect(m_slotHandler, &MainWindowSlotHandler::requestBackToLogin,
            this, &MainWindow::onBackToLoginRequested);
            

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

void MainWindow::onErrorSlot()
{
    qDebug() << "TCP连接失败:" << tcpSocket->errorString();
    EazeMessbox(QString("连接服务器失败：%1").arg(tcpSocket->errorString()), false, "");
}

void MainWindow::onConnectedSlot()
{
    qDebug() << "TCP连接成功，等待登录";
}

void MainWindow::onRecvDataSlot()
{
    QByteArray data = tcpSocket->readAll();
    QString msg = QString::fromUtf8(data);

    // 按 \n 拆分多条消息（服务器每条消息末尾都有 \n，防止粘包）
    QStringList lines = msg.split("\n");
    for(const QString &line : lines)
    {
        if(line.isEmpty()) continue;

        // 转发给订单子窗口（如果已打开）
        if(orderlist)
            orderlist->onServerMessage(line);

        QStringList parts = line.split("|");
        if(parts.isEmpty()) continue;
        QString cmd = parts.at(0);

        // ==================== 一、登录/注册响应 ====================

        if(cmd == "LOGIN_OK")
        {
            this->show();
            loginPage->hide();
            qDebug() << "登录成功，进入管理员页面";
        }
        else if(cmd == "LOGIN_FAIL")
        {
            EazeMessbox("登录失败", true, "账号或密码错误");
        }
        else if(cmd == "REG_OK")
        {
            EazeMessbox("注册成功", false, "");
        }
        else if(cmd == "REG_FAIL")
        {
            QString reason = parts.size() >= 2 ? parts.at(1) : "";
            if(reason == "exists")
                EazeMessbox("注册失败", true, "该账号已被注册");
            else if(reason == "empty")
                EazeMessbox("注册失败", true, "账号或密码不能为空");
            else
                EazeMessbox("注册失败", true, "未知错误");
        }

        // ==================== 二、菜单数据 ====================

        else if(cmd == "MENU_SET")
        {
            // 服务器推送一条菜品：菜名|库存|价格
            if(parts.size() >= 4)
            {
                addDishItem(parts.at(1), parts.at(2).toInt(), parts.at(3).toDouble());
            }
        }
        else if(cmd == "MENU_LAST")
        {
            // 菜单发送完毕，添加"删除选中菜品"按钮
            delDishItem();
        }
        else if(cmd == "MENU_UPDATE")
        {
            // 服务器广播实时库存更新：菜名|新库存|价格
            if(parts.size() >= 3)
            {
                QString dishName = parts.at(1);
                int newNumber = parts.at(2).toInt();
                for(MenuNameNumber &val : listMenu)
                {
                    if(val.menuName == dishName)
                    {
                        val.countSpin->setValue(newNumber);
                        qDebug() << "已同步库存:" << dishName << newNumber;
                        break;
                    }
                }
            }
        }

        // ==================== 三、座位状态 ====================

        else if(cmd == "SEAT_STATE")
        {
            if(parts.size() >= 2)
                updateSeatButtons(parts.at(1));
        }
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}
void MainWindow::addDishItem(const QString &dishName,int Number, double Price)
{
    // ① 创建一个自定义 Widget
    QWidget *itemWidget = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(itemWidget);

    QLabel *nameLabel = new QLabel(dishName);
    //nameLabel->setStyleSheet("font-size: 14px; font-weight: bold;");
    QFont font("Microsoft YaHei", 12, QFont::Bold);
    nameLabel->setFont(font);

    QSpinBox *countSpin = new QSpinBox;
    countSpin->setValue(Number);
    countSpin->setMinimum(0);

    struct MenuNameNumber temp_menu;
    temp_menu.menuName=dishName;
    temp_menu.countSpin=countSpin;
    listMenu.push_back(temp_menu);   // 必须存进容器，实时同步和查重才能找到它

    //价格输入框：double 类型，方便记录钱
     QDoubleSpinBox *priceSpin = new QDoubleSpinBox;
     priceSpin->setValue(Price);
     priceSpin->setMinimum(0.0);
     priceSpin->setMaximum(9999.0);
     priceSpin->setDecimals(2);
     priceSpin->setPrefix("￥");

     // 价格变化时防抖发送：滚轮停止滚动 300ms 后才真正发命令，避免刷屏
     QTimer *priceTimer = new QTimer(this);
     priceTimer->setSingleShot(true);
     connect(priceSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [=](double newprice) {
         priceTimer->setProperty("lastPrice", newprice);
         priceTimer->start(300);
     });
     connect(priceTimer, &QTimer::timeout, this, [=]() {
         double newprice = priceTimer->property("lastPrice").toDouble();
         QString msg = QString("ADMIN_UPDATE_PRICE|%1|%2\n").arg(dishName).arg(newprice);
         tcpSocket->write(msg.toUtf8());
         qDebug() << "发送改价:" << msg;
     });

    // 数量变化时防抖发送：滚轮停止滚动 300ms 后才真正发命令，避免刷屏
    QTimer *countTimer = new QTimer(this);
    countTimer->setSingleShot(true);
    connect(countSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [=](int newvalue) {
        countTimer->setProperty("lastCount", newvalue);
        countTimer->start(300);
    });
    connect(countTimer, &QTimer::timeout, this, [=]() {
        int newvalue = countTimer->property("lastCount").toInt();
        QString msg = QString("ADMIN_UPDATE_NUMBER|%1|%2\n").arg(dishName).arg(newvalue);
        tcpSocket->write(msg.toUtf8());
        qDebug() << "发送改数量:" << msg;
    });

    QPushButton *addBtn = new QPushButton("增加");
    addBtn->setStyleSheet(
        "QPushButton { background-color: #4CAF50; color: white; "
        "border-radius: 5px; padding: 5px 15px; }"
        "QPushButton:hover { background-color: #45a049; }"
    );

    layout->addWidget(nameLabel);
    layout->addStretch();          // 弹性空间，让按钮靠右
    layout->addWidget(new QLabel("数量:"));
    layout->addWidget(countSpin);
    layout->addWidget(new QLabel("价格:"));
    layout->addWidget(priceSpin);

    // ② 创建一个 QListWidgetItem 并设置高度
    QListWidgetItem *item = new QListWidgetItem(ui->listWidget);
    item->setSizeHint(QSize(0, 80));   // 行高 50
    item->setData(Qt::UserRole, dishName);   // 把菜名存进 item，删除时能取出来

    ui->listWidget->addItem(item);
    ui->listWidget->setItemWidget(item, itemWidget);


}

void MainWindow::delDishItem()
{
    // 在列表末尾添加"删除选中菜品"按钮行
    QWidget *itemWidget = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(itemWidget);

    QPushButton *delBtn = new QPushButton("删除选中菜品");
    delBtn->setStyleSheet(
        "QPushButton { background-color: #f44336; color: white; "
        "border-radius: 5px; padding: 8px 20px; }"
        "QPushButton:hover { background-color: #d32f2f; }"
    );

    layout->addStretch();
    layout->addWidget(delBtn);

    delMyBtn = new QListWidgetItem(ui->listWidget);
    delMyBtn->setSizeHint(QSize(0, 80));

    ui->listWidget->addItem(delMyBtn);
    ui->listWidget->setItemWidget(delMyBtn, itemWidget);

    connect(delBtn, &QPushButton::clicked, this, [=]() {
        int row = ui->listWidget->currentRow();
        if (row >= 0 && row < ui->listWidget->count() - 1)
        {
            QListWidgetItem *delItem = ui->listWidget->takeItem(row);
            QString dishName = delItem->data(Qt::UserRole).toString();
            delete delItem;

            // 从容器中移除
            listMenu.erase(
                std::remove_if(listMenu.begin(), listMenu.end(),
                               [=](const MenuNameNumber &item) { return item.menuName == dishName; }),
                listMenu.end());

            // 通知服务器下架该菜品
            QString msg = QString("ADMIN_DEL_DISH|%1\n").arg(dishName);
            tcpSocket->write(msg.toUtf8());
            qDebug() << "发送删除:" << msg;
        }
    });
}


void MainWindow::EazeMessbox(QString YouSay, bool IsTip, QString YouTip)
{
    QMessageBox msgBox;
    msgBox.setText(YouSay);
    if(IsTip)
    {
        msgBox.setInformativeText(YouTip);
    }
    msgBox.exec();
}

void MainWindow::updateSeatButtons(const QString &seatList)
{
    for(int i = 1; i <= 16; i++)
    {
        QPushButton *btn = findChild<QPushButton*>(QString("pushButton_%1").arg(i));
        if(btn)
        {
            btn->setStyleSheet("");
        }
    }
    if(seatList == "0" || seatList.isEmpty())
    {
        return;
    }
    QStringList seats = seatList.split(",");
    for(const QString &s : seats)
    {
        int seatNum = s.toInt();
        QPushButton *btn = findChild<QPushButton*>(QString("pushButton_%1").arg(seatNum));
        if(btn)
        {
            btn->setStyleSheet("background-color: rgb(0, 0, 0); color: rgb(255, 255, 255);");
        }
    }
}

// ============================================================
// 以下三个方法原先是按钮槽函数（on_pushButton_*_clicked），
// 现已抽到 MainWindowSlotHandler（见 MainWindowSlotHandler.cpp），
// 这里只保留"主窗口需要介入"的两件事：开订单子窗口、返回登录页。
// ============================================================

void MainWindow::onOpenOrderRequested()
{
    // 打开订单管理子窗口：只创建一次，重复点击复用已有窗口
    if(!orderlist)
        orderlist = new addmenu(this->tcpSocket, this);
    orderlist->show();
    orderlist->activateWindow();
}

void MainWindow::onBackToLoginRequested()
{
    this->hide();
    loginPage->show();

    // 把列表给清理了
    ui->listWidget->clear();
}

// ============================================================
// 以下两个公开方法供 MainWindowSlotHandler 调用（查重 / 列表插入新菜品）
// ============================================================

bool MainWindow::isDishExists(const QString &dishName) const
{
    for(const MenuNameNumber &val : listMenu)
    {
        if(val.menuName == dishName)
            return true;
    }
    return false;
}

void MainWindow::addDishToUi(const QString &dishName)
{
    // 先删除底部的按钮行，插入新菜品后再加回
    delete delMyBtn;
    addDishItem(dishName, 0, 0.0);
    delDishItem();
}
