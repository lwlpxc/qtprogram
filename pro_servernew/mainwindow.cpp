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

// ==================== 主窗口模块（UI / 页面控制） ====================
// 本文件是管理员主窗口 MainWindow 的界面与交互控制模块，负责：
//
//   1. 页面切换：
//      - 程序启动时先显示登录页（LogPage），隐藏主窗口
//      - 登录成功（收到 LOGIN_OK）后由 messagemanager.cpp 控制切回主窗口
//      - 点击"退出登录"按钮时切回登录页
//
//   2. 菜品列表管理（界面部分）：
//      - addDishItem()：把服务器推送的菜品以自定义 Widget 行展示在列表中
//      - delDishItem()：在列表底部添加"删除选中菜品"按钮行
//      - 每个菜品行支持修改库存、价格（带 300ms 防抖），并通过 TCP 通知服务器
//
//   3. 座位管理（界面部分）：
//      - updateSeatButtons()：根据服务器下发的座位状态刷新 16 个座位按钮
//
//   4. 通用工具：
//      - EazeMessbox()：简易消息弹窗
//
//   说明：本工程已按职责拆分，TCP 连接逻辑在 tcpmanager.cpp，
//   服务器消息解析逻辑在 messagemanager.cpp，本文件只负责界面与交互。


// ==================== 构造函数 ====================
// 完成主窗口的初始化：加载 UI、建立 TCP 连接、创建登录页、绑定座位按钮。
// 程序启动后默认隐藏主窗口，先显示登录页，等登录成功后再切换过来。
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    orderlist = nullptr;   // 订单子窗口指针先置空，用到时再创建

    // TCP 连接逻辑已抽取到 tcpmanager.cpp（initTcpConnection）
    initTcpConnection();

    // ==================== 登录页面 ====================
    // 启动时先显示登录窗口，隐藏主窗口；
    // 登录成功（LOGIN_OK）后，由消息处理模块调用 show()/hide() 完成切换
    loginPage = new LogPage(this);
    loginPage->show();
    this->hide();

    // ==================== 座位按钮绑定 ====================
    // 界面上有 16 个座位按钮（pushButton_1 ~ pushButton_16），
    // 为每个按钮绑定点击事件：点击时发送 ADMIN_TOGGLE_SEAT 指令切换座位状态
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

// onConnectedSlot / onErrorSlot 的实现已移动到 tcpmanager.cpp
// onRecvDataSlot 的实现已移动到 messagemanager.cpp

// ==================== 析构函数 ====================
MainWindow::~MainWindow()
{
    delete ui;
}

// ==================== 添加菜品行 ====================
// 在菜单列表中新增一行菜品，包含：菜名、库存（QSpinBox）、价格（QDoubleSpinBox）。
// 库存/价格被修改时，经过 300ms 防抖后发送指令通知服务器实时更新。
void MainWindow::addDishItem(const QString &dishName,int Number, double Price)
{
    // ① 创建一个自定义 Widget，作为列表行内容
    QWidget *itemWidget = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(itemWidget);

    // 菜品名标签：加粗字体，突出显示
    QLabel *nameLabel = new QLabel(dishName);
    //nameLabel->setStyleSheet("font-size: 14px; font-weight: bold;");
    QFont font("Microsoft YaHei", 12, QFont::Bold);
    nameLabel->setFont(font);

    // 库存数字输入框：初始值为服务器下发的库存，最小为 0
    QSpinBox *countSpin = new QSpinBox;
    countSpin->setValue(Number);
    countSpin->setMinimum(0);

    // 把"菜名 + 库存控件"存入容器 listMenu，
    // 之后做查重、库存同步（MENU_UPDATE）时都要遍历这个容器来定位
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
     // 防抖思路：每次变化只记录最新值并重置定时器，定时器超时才发送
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

    // "增加"按钮（样式为绿色圆角），用于将来扩展加菜功能
    QPushButton *addBtn = new QPushButton("增加");
    addBtn->setStyleSheet(
        "QPushButton { background-color: #4CAF50; color: white; "
        "border-radius: 5px; padding: 5px 15px; }"
        "QPushButton:hover { background-color: #45a049; }"
    );

    // 布局：菜名 | 弹性空间 | 数量: 库存框 | 价格: 价格框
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

    // 把自定义 Widget 挂到列表项上，显示在列表中
    ui->listWidget->addItem(item);
    ui->listWidget->setItemWidget(item, itemWidget);


}

// ==================== 添加"删除选中菜品"按钮行 ====================
// 在菜单列表末尾添加一行红色的"删除选中菜品"按钮。
// 点击时：删除当前选中的菜品行，并从容器 listMenu 中移除对应记录，
// 同时发送 ADMIN_DEL_DISH 指令通知服务器下架该菜品。
void MainWindow::delDishItem()
{
    // 创建按钮行 Widget
    QWidget *itemWidget = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(itemWidget);

    // "删除选中菜品"按钮（红色圆角样式）
    QPushButton *delBtn = new QPushButton("删除选中菜品");
    delBtn->setStyleSheet(
        "QPushButton { background-color: #f44336; color: white; "
        "border-radius: 5px; padding: 8px 20px; }"
        "QPushButton:hover { background-color: #d32f2f; }"
    );

    layout->addStretch();
    layout->addWidget(delBtn);

    // 生成列表项并挂上按钮 Widget，追加到列表末尾
    delMyBtn = new QListWidgetItem(ui->listWidget);
    delMyBtn->setSizeHint(QSize(0, 80));

    ui->listWidget->addItem(delMyBtn);
    ui->listWidget->setItemWidget(delMyBtn, itemWidget);

    // 绑定删除按钮点击事件
    connect(delBtn, &QPushButton::clicked, this, [=]() {
        int row = ui->listWidget->currentRow();
        // 只能删除菜品行，不能删除最后的"删除"按钮行本身
        if (row >= 0 && row < ui->listWidget->count() - 1)
        {
            // 从列表中取出该行并从界面移除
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


// ==================== 简易消息弹窗 ====================
// 统一的弹窗工具：YouSay 为标题/主文本，IsTip 为 true 时额外显示 YouTip 详情。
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

// ==================== 更新座位按钮显示 ====================
// 根据服务器下发的座位状态字符串（如 "1,3,5"）刷新 16 个座位按钮：
// 先全部恢复默认样式，再把占用中的座位按钮标黑底白字。
void MainWindow::updateSeatButtons(const QString &seatList)
{
    // 先把所有座位按钮恢复为默认样式
    for(int i = 1; i <= 16; i++)
    {
        QPushButton *btn = findChild<QPushButton*>(QString("pushButton_%1").arg(i));
        if(btn)
        {
            btn->setStyleSheet("");
        }
    }
    // "0" 或空串表示没有座位被占用，直接返回
    if(seatList == "0" || seatList.isEmpty())
    {
        return;
    }
    // 用逗号拆出被占用的座位号，逐个标黑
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

// ==================== 槽：添加新菜品按钮 ====================
// 从输入框 lineEdit_2 读取菜名，校验非空、查重通过后：
// 1) 在本地列表加入新菜品行；2) 发送 ADMIN_ADD_DISH 通知服务器。
void MainWindow::on_pushButton_0_clicked()
{
    // 添加新菜品
    QString AddName = ui->lineEdit_2->text();
    if (AddName.isEmpty())
    {
        EazeMessbox("添加错误", true, "菜名不可以为空");
        return;
    }

    // 查重：遍历已有菜品，重名则拒绝添加
    for(MenuNameNumber &val : listMenu)
    {
        if(val.menuName == AddName)
        {
            EazeMessbox("添加错误", true, "这个菜已经有了");
            return;
        }
    }

    // 先删除底部的按钮行，插入新菜品后再加回
    delete delMyBtn;
    addDishItem(AddName, 0, 0.0);
    QString msg = QString("ADMIN_ADD_DISH|%1|0\n").arg(AddName);
    tcpSocket->write(msg.toUtf8());
    delDishItem();
}

// ==================== 槽：打开订单管理子窗口 ====================
// 点击"订单管理"按钮时打开订单子窗口 addmenu。
// 只创建一次（单例式复用），重复点击只是把已有窗口显示并激活。
void MainWindow::on_pushButton_order_clicked()
{
    // 打开订单管理子窗口：只创建一次，重复点击复用已有窗口
    if(!orderlist)
        orderlist = new addmenu(this->tcpSocket, this);
    orderlist->show();
    orderlist->activateWindow();
}

// ==================== 槽：退出登录 / 返回登录页 ====================
// 隐藏主窗口、显示登录页，并清空当前菜品列表，等待下次登录重新拉取菜单。
void MainWindow::on_pushButton_log_clicked()
{
    this->hide();
    loginPage->show();

    //把列表给清理了
    ui->listWidget->clear();
}
