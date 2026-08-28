/**
 * @file nowmenu.cpp
 * @brief 菜单窗口 - 实现
 *
 * 通过ModuleFactory创建业务模块，委托各模块处理具体逻辑。
 * 窗口本身只负责UI初始化和模块组装。
 */

#include "nowmenu.h"
#include "ui_nowmenu.h"
#include "MenuManager.h"
#include "MenuMessageHandler.h"
#include "NowMenuSlotHandler.h"
#include "ModuleFactory.h"
#include <QDebug>

// ============================================================
// nowMenu 构造函数 —— 点餐菜单窗口的装配
// ============================================================
// 谁调用我：MainWindow::onOpenMenuRequested（用户点"加菜"后 new 出来）
// 执行顺序：
//   1. initModules(tcpClient) 工厂创建 3 个模块：
//        MenuManager / MenuMessageHandler / NowMenuSlotHandler
//      （注意：tcpClient 是主窗口传进来的同一个连接，共享！）
//   2. initUI() 设置列表选中高亮样式
//   3. requestMenu() 主动向服务器要菜单数据（发 CUSTOM_GET_MENU）
//      -> 服务器回发 MENU_SET/MENU_LAST -> 走主窗口 onDataReceived 路由回来
// ============================================================
nowMenu::nowMenu(ITcpClient *tcpClient, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::nowMenu)
    , m_menuManager(nullptr)
    , m_menuMsgHandler(nullptr)
    , m_slotHandler(nullptr)
{
    ui->setupUi(this);

    // 组装业务模块
    initModules(tcpClient);

    // 初始化界面样式
    initUI();

    // 窗口打开时请求菜单数据
    m_slotHandler->requestMenu();   // 跳转：NowMenuSlotHandler.cpp requestMenu
}

nowMenu::~nowMenu()
{
    delete ui;
}

void nowMenu::initModules(ITcpClient *tcpClient)
{
    // 通过工厂创建模块，依赖注入tcpClient
    m_menuManager = ModuleFactory::createMenuManager(tcpClient, ui->listWidget, this);
    m_menuMsgHandler = ModuleFactory::createMenuMessageHandler(m_menuManager, this);
    m_slotHandler = ModuleFactory::createNowMenuSlotHandler(tcpClient, this);
}

void nowMenu::initUI()
{
    // 选中行高亮：自定义控件会盖住默认选中色，必须让itemWidget透明+配选中样式表
    ui->listWidget->setStyleSheet(
        "QListWidget::item { background: transparent; }"
        "QListWidget::item:hover { background: rgba(0,0,0,0.08); }"
        "QListWidget::item:selected { background: rgba(74,144,217,0.85); border-radius: 6px; }"
    );
}

MenuMessageHandler* nowMenu::messageHandler() const
{
    return m_menuMsgHandler;
}
