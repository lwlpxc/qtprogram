/**
 * @file mainwindow.cpp
 * @brief 主窗口 - 实现
 *
 * 通过ModuleFactory创建所有业务模块，连接信号槽实现模块间通信。
 * 主窗口负责：UI初始化、模块组装、信号路由、子窗口管理。
 */

#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "nowmenu.h"
#include "TcpClient.h"
#include "OrderManager.h"
#include "OrderMessageHandler.h"
#include "MenuMessageHandler.h"
#include "MainWindowSlotHandler.h"
#include "ModuleFactory.h"
#include <QDebug>
#include <QPushButton>

// ============================================================
// MainWindow 构造函数 —— 应用的"装配流水线"
// ============================================================
// 由 main.cpp 里的 `MainWindow w;` 触发。
// 依次执行下面 6 步，把界面、业务模块、网络全部组装好：
//   步骤1 initUI()         -> 界面样式 + 中文输入法（往下跳 initUI 定义处）
//   步骤2 initModules()    -> 工厂创建 4 个模块（往下跳 initModules）
//   步骤3 connectModules() -> 信号槽接线（重点！往下跳 connectModules）
//   步骤4 setupSeatButtons -> 给16个座位按钮连点击事件（跳 MainWindowSlotHandler.cpp）
//   步骤5 createDeleteButton -> 订单列表底部加"删除"按钮（跳 OrderManager.cpp）
//   步骤6 connectToServer  -> 发起 TCP 连接（跳 TcpClient.cpp）
// ============================================================
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_tcpClient(nullptr)
    , m_orderManager(nullptr)
    , m_orderMsgHandler(nullptr)
    , m_slotHandler(nullptr)
    , m_nowMenu(nullptr)
    , eInput(nullptr)
    , inputFlag(false)
{
    ui->setupUi(this);

    // 步骤1：初始化界面样式和输入法
    initUI();

    // 步骤2：创建业务模块
    initModules();

    // 步骤3：连接模块间信号槽（关键跳转地图，见下方 connectModules）
    connectModules();

    // 步骤4：初始化座位按钮连接
    m_slotHandler->setupSeatButtons(this);

    // 步骤5：创建订单列表底部的"删除"按钮行
    m_orderManager->createDeleteButton();

    // 步骤6：连接服务器（连接成功后会自动请求座位信息，见 onTcpConnected）
    const ServerConfig &config = ModuleFactory::serverConfig();
    m_tcpClient->connectToServer(config.host, config.port);
}

MainWindow::~MainWindow()
{
    delete ui;
}

// ==================== 初始化方法 ====================

void MainWindow::initUI()
{
    // 选中行高亮：自定义控件会盖住默认选中色，必须让itemWidget透明+配选中样式表
    ui->listWidget->setStyleSheet(
        "QListWidget::item { background: transparent; }"
        "QListWidget::item:hover { background: rgba(0,0,0,0.08); }"
        "QListWidget::item:selected { background: rgba(74,144,217,0.85); border-radius: 6px; }"
    );

    // 输入法初始化
    ui->centralwidget->installEventFilter(this);
    eInput = new easyInput(this);
    eInput->installEventFilter(this);
    inputFlag = true;
    ui->centralwidget->setFocus();
}

// ============================================================
// initModules —— 通过工厂创建 4 个业务模块
// ============================================================
// 每个模块各司其职，通过"依赖注入"互相传引用（不 new 具体类，走工厂）：
//   m_tcpClient       TCP通信对象（跳 TcpClient.cpp）
//   m_orderManager    订单管理：加菜/删菜/算总价（跳 OrderManager.cpp）
//   m_orderMsgHandler 解析订单类消息：ORDER_SUCCESS / SEAT_STATE（跳 OrderMessageHandler.cpp）
//   m_slotHandler     主窗口按钮逻辑：选座/加菜/结账（跳 MainWindowSlotHandler.cpp）
// ============================================================
void MainWindow::initModules()
{
    // 通过工厂创建模块
    m_tcpClient = ModuleFactory::createTcpClient(this);
    m_orderManager = ModuleFactory::createOrderManager(
        m_tcpClient, ui->listWidget, ui->label_allprice, this);
    m_orderMsgHandler = ModuleFactory::createOrderMessageHandler(m_orderManager, this);
    m_slotHandler = ModuleFactory::createMainWindowSlotHandler(
        m_tcpClient, m_orderManager, ui->label_number, this);
}

// ============================================================
// connectModules —— 信号槽"接线图"（最重要的跳转地图）
// ============================================================
// 这里把各个模块的信号和槽连起来，程序运行时全靠这些连接"自动跳转"。
// 记住 Qt 规则：A 发出信号 -> 自动调用所有连到它的槽函数。
//
// 具体接线关系（信号 => 槽）：
//   [TcpClient] connected      => MainWindow::onTcpConnected   （连上服务器后请求座位）
//   [TcpClient] dataReceived   => MainWindow::onDataReceived   （收到服务器数据，路由分发）
//   [TcpClient] errorOccurred  => MainWindow::onTcpError       （连接出错弹窗）
//
//   [OrderMessageHandler] seatStateChanged => MainWindow::onSeatStateChanged（更新座位黑白显示）
//
//   [MainWindowSlotHandler] requestOpenMenu   => MainWindow::onOpenMenuRequested（打开点餐窗口）
//   [MainWindowSlotHandler] requestMessageBox => MainWindow::onMessageBoxRequested（弹提示框）
//
//   [按钮 pushButton_addmenu] clicked => MainWindowSlotHandler::onAddMenuClicked（"加菜"按钮）
//   [按钮 pushButton_last]    clicked => MainWindowSlotHandler::onCheckoutClicked（"结账"按钮）
// ============================================================
void MainWindow::connectModules()
{
    // TCP信号 -> MainWindow槽
    auto *tcp = dynamic_cast<TcpClient*>(m_tcpClient);
    if(tcp)
    {
        connect(tcp, &TcpClient::connected, this, &MainWindow::onTcpConnected);
        connect(tcp, &TcpClient::dataReceived, this, &MainWindow::onDataReceived);
        connect(tcp, &TcpClient::errorOccurred, this, &MainWindow::onTcpError);
    }
    else
    {
        qDebug() << "[MainWindow] 警告：TCP客户端类型转换失败，信号无法连接";
    }

    // 订单消息处理器 -> MainWindow（座位状态更新）
    connect(m_orderMsgHandler, &OrderMessageHandler::seatStateChanged,
            this, &MainWindow::onSeatStateChanged);

    // 按钮处理器 -> MainWindow（打开菜单、消息框）
    connect(m_slotHandler, &MainWindowSlotHandler::requestOpenMenu,
            this, &MainWindow::onOpenMenuRequested);
    connect(m_slotHandler, &MainWindowSlotHandler::requestMessageBox,
            this, &MainWindow::onMessageBoxRequested);

    // 固定按钮 -> 按钮处理器
    connect(ui->pushButton_addmenu, &QPushButton::clicked,
            m_slotHandler, &MainWindowSlotHandler::onAddMenuClicked);
    connect(ui->pushButton_last, &QPushButton::clicked,
            m_slotHandler, &MainWindowSlotHandler::onCheckoutClicked);
}

// ==================== TCP通信事件槽 ====================

void MainWindow::onTcpConnected()
{
    // 服务器连上了！立刻主动向服务器要"座位占用情况"
    // 发送的这条消息会被服务器处理，服务器会回发 SEAT_STATE|座位列表
    // 回发数据 -> 触发 onDataReceived -> 路由到 OrderMessageHandler 解析
    m_tcpClient->sendData("GET_SEAT_INFO\n");
    qDebug() << "[MainWindow] 已请求座位信息";
}

// ============================================================
// onDataReceived —— 网络数据"总入口"（核心路由）
// ============================================================
// 服务器每发来一批数据，TcpClient 就发出 dataReceived 信号，
// 这个槽函数就会收到。这里是所有下行消息的分发中枢。
//
// 处理流程：
//   1. 按 \n 把粘在一起的多条消息拆开（服务器每条消息都以\n结尾）
//   2. 每一条 line 依次送给两个处理器：
//      - m_orderMsgHandler->handleMessage(line)  订单/座位消息（跳 OrderMessageHandler.cpp）
//      - 若菜单窗口已打开，m_nowMenu->messageHandler()->handleMessage(line) 菜单消息（跳 MenuMessageHandler.cpp）
//   3. 具体是谁处理，由处理器内部根据命令前缀（cmd）判断，不匹配就忽略
// ============================================================
void MainWindow::onDataReceived(const QString &data)
{
    // 按\n拆分多条消息（服务器每条消息末尾都有\n，防止粘包）
    QStringList lines = data.split("\n");
    for(const QString &line : lines)
    {
        if(line.isEmpty())
            continue;

        // 路由到订单消息处理器
        m_orderMsgHandler->handleMessage(line);

        // 路由到菜单消息处理器（如果菜单窗口已打开）
        if(m_nowMenu && m_nowMenu->messageHandler())
            m_nowMenu->messageHandler()->handleMessage(line);
    }
}

void MainWindow::onTcpError(const QString &error)
{
    qDebug() << "[MainWindow] TCP连接失败:" << error;
    showMessageBox(QString("连接服务器失败：%1").arg(error));
}

// ==================== 消息处理事件槽 ====================

void MainWindow::onSeatStateChanged(const QString &seatList)
{
    updateSeatButtons(seatList);
}

// ==================== 按钮处理信号槽 ====================

// ============================================================
// onOpenMenuRequested —— 打开点餐菜单窗口
// ============================================================
// 由 MainWindowSlotHandler 发出 requestOpenMenu 信号触发（用户点了"加菜"）。
// 逻辑：只创建一次 nowMenu 窗口，重复点击就复用已有窗口，避免重复建窗。
// nowMenu 构造函数里会主动向服务器请求菜单数据（跳 nowmenu.cpp）
// ============================================================
void MainWindow::onOpenMenuRequested()
{
    // 弹出点餐页面：只创建一次，重复点击复用已有窗口
    if(!m_nowMenu)
        m_nowMenu = new nowMenu(m_tcpClient, this);
    m_nowMenu->show();
    m_nowMenu->activateWindow();
}

void MainWindow::onMessageBoxRequested(const QString &text)
{
    showMessageBox(text);
}

// ==================== 工具方法 ====================

void MainWindow::updateSeatButtons(const QString &seatList)
{
    // 先清除所有座位按钮样式
    for(int i = 1; i <= 16; i++)
    {
        QPushButton *btn = findChild<QPushButton*>(QString("pushButton_%1").arg(i));
        if(btn)
            btn->setStyleSheet("");
    }

    if(seatList == "0" || seatList.isEmpty())
        return;

    // 标记已占用的座位
    QStringList seats = seatList.split(",");
    for(const QString &s : seats)
    {
        int seatNum = s.toInt();
        QPushButton *btn = findChild<QPushButton*>(QString("pushButton_%1").arg(seatNum));
        if(btn)
            btn->setStyleSheet("background-color: rgb(0, 0, 0); color: rgb(255, 255, 255);");
    }
}

void MainWindow::showMessageBox(const QString &text)
{
    QMessageBox msgBox;
    msgBox.setText(text);
    msgBox.exec();
}
