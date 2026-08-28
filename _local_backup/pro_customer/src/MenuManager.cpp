/**
 * @file MenuManager.cpp
 * @brief 菜单展示业务逻辑模块 - 实现
 *
 * 实现菜品添加、库存同步、价格更新、上下架等菜单管理功能。
 * 通过ITcpClient接口发送点餐指令。
 */

#include "MenuManager.h"
#include <QDebug>
#include <QHBoxLayout>
#include <QPushButton>
#include <QMessageBox>

MenuManager::MenuManager(ITcpClient *tcpClient, QListWidget *listWidget, QObject *parent)
    : QObject(parent)
    , m_tcpClient(tcpClient)
    , m_listWidget(listWidget)
    , m_addButton(nullptr)
{
}

// ============================================================
// MenuManager::addDish —— 把一道菜加到菜单显示列表
// ============================================================
// 谁调用我：MenuMessageHandler::handleMessage（收到 MENU_SET 消息）
// 逻辑：为这道菜创建一行 UI（菜名 + 剩余数量 + 价格），
//       同时把菜名/库存/价格存进 Qt::UserRole 供后续读取。
// ============================================================
void MenuManager::addDish(const QString &dishName, int number, double price)
{
    QWidget *itemWidget = new QWidget;
    itemWidget->setStyleSheet("background: transparent;");
    QHBoxLayout *layout = new QHBoxLayout(itemWidget);

    QLabel *nameLabel = new QLabel(dishName);
    QFont font("Microsoft YaHei", 12, QFont::Bold);
    nameLabel->setFont(font);

    QLabel *numLabel = new QLabel(QString("菜品剩余数量:%1").arg(number));
    QLabel *priceLabel = new QLabel(QString("菜品价格:%1").arg(price));
    QFont labelFont("Microsoft YaHei", 11);
    numLabel->setFont(labelFont);
    priceLabel->setFont(labelFont);

    QListWidgetItem *item = new QListWidgetItem(m_listWidget);
    item->setSizeHint(QSize(0, 80));
    item->setData(Qt::UserRole, dishName);
    item->setData(Qt::UserRole + 1, number);
    item->setData(Qt::UserRole + 2, price);

    MenuDishInfo info;
    info.dishName = dishName;
    info.number = number;
    info.numLabel = numLabel;
    info.priceLabel = priceLabel;
    info.item = item;
    m_menuDishes.push_back(info);

    layout->addWidget(nameLabel);
    layout->addStretch();
    layout->addWidget(numLabel);
    layout->addWidget(priceLabel);

    m_listWidget->addItem(item);
    m_listWidget->setItemWidget(item, itemWidget);
}

// ============================================================
// MenuManager::createAddButton —— 菜单列表底部创建"增加选中菜品"按钮
// ============================================================
// 谁调用我：MenuMessageHandler（收到 MENU_LAST 表示菜单发完了）
// 逻辑：在列表最后一行放一个按钮，点击后调用 orderSelectedDish(选中行) 完成点餐。
// ============================================================
void MenuManager::createAddButton()
{
    QWidget *itemWidget = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(itemWidget);

    QPushButton *addBtn = new QPushButton("增加选中菜品");
    QFont btnFont("Microsoft YaHei", 12, QFont::Bold);
    addBtn->setFont(btnFont);
    addBtn->setStyleSheet(
        "QPushButton { background-color: #f44336; color: white; "
        "border-radius: 5px; padding: 8px 20px; }"
        "QPushButton:hover { background-color: #d32f2f; }"
    );

    layout->addStretch();
    layout->addWidget(addBtn);

    m_addButton = new QListWidgetItem(m_listWidget);
    m_addButton->setSizeHint(QSize(0, 80));

    m_listWidget->addItem(m_addButton);
    m_listWidget->setItemWidget(m_addButton, itemWidget);

    connect(addBtn, &QPushButton::clicked, this, [=]() {
        int row = m_listWidget->currentRow();
        if(row >= 0 && row < m_listWidget->count() - 1)
        {
            orderSelectedDish(row);
        }
    });
}

void MenuManager::updateDishNumber(const QString &dishName, int newNumber)
{
    for(MenuDishInfo &info : m_menuDishes)
    {
        if(info.dishName == dishName)
        {
            info.number = newNumber;
            info.numLabel->setText(QString("剩余数量:%1").arg(newNumber));
            log(QString("更新库存: %1 -> %2").arg(dishName).arg(newNumber));
            return;
        }
    }
    log(QString("未找到菜品: %1").arg(dishName));
}

void MenuManager::updateDishPrice(const QString &dishName, double newPrice)
{
    for(MenuDishInfo &info : m_menuDishes)
    {
        if(info.dishName == dishName)
        {
            info.priceLabel->setText(QString("价格:%1").arg(newPrice));
            log(QString("更新价格: %1 -> %2").arg(dishName).arg(newPrice));
            return;
        }
    }
    log(QString("未找到菜品: %1").arg(dishName));
}

void MenuManager::addDishToShelf(const QString &dishName)
{
    // 删除旧的"增加按钮"行，添加新菜品后重建按钮
    delete m_addButton;
    addDish(dishName, 0, 0.0);
    createAddButton();
    log(QString("菜品上架: %1").arg(dishName));
}

void MenuManager::removeDishFromShelf(const QString &dishName)
{
    for(int i = 0; i < m_menuDishes.size(); i++)
    {
        if(m_menuDishes.at(i).dishName == dishName)
        {
            log(QString("菜品下架: %1").arg(dishName));
            delete m_listWidget->takeItem(m_listWidget->row(m_menuDishes.at(i).item));
            m_menuDishes.removeAt(i);
            return;
        }
    }
    log(QString("下架失败，未找到菜品: %1").arg(dishName));
}

// ============================================================
// MenuManager::orderSelectedDish —— 点餐（选中某道菜，库存-1）
// ============================================================
// 谁调用我：createAddButton 里"增加选中菜品"按钮的点击回调
// 逻辑：
//   1. 取选中行的菜名（Qt::UserRole 存的名字）
//   2. 查库存，若 <=0 弹"售空"提示并返回 false
//   3. 本地库存 -1
//   4. 发 CUSTOM_ADD_ORDER|菜名 给服务器（服务器扣库存并回发 ORDER_SUCCESS）
//      -> 服务器回发的 ORDER_SUCCESS 会走 onDataReceived -> OrderMessageHandler -> OrderManager::addDish
// ============================================================
bool MenuManager::orderSelectedDish(int row)
{
    if(row < 0 || row >= m_listWidget->count() - 1)
        return false;

    QListWidgetItem *curItem = m_listWidget->item(row);
    QString dishName = curItem->data(Qt::UserRole).toString();

    // 查找菜品库存
    int number = 0;
    for(MenuDishInfo &info : m_menuDishes)
    {
        if(info.dishName == dishName)
        {
            number = info.number;
            break;
        }
    }

    // 售罄检查
    if(number <= 0)
    {
        QMessageBox msgBox;
        msgBox.setText("这个菜品已经售空");
        msgBox.exec();
        return false;
    }

    // 库存-1
    for(MenuDishInfo &info : m_menuDishes)
    {
        if(info.dishName == dishName)
        {
            info.number--;
            break;
        }
    }

    // 发送点餐指令
    QString msg = QString("CUSTOM_ADD_ORDER|%1\n").arg(dishName);
    m_tcpClient->sendData(msg);
    log(QString("发送点餐: %1").arg(msg.trimmed()));
    return true;
}

void MenuManager::log(const QString &message)
{
    qDebug() << "[MenuManager]" << message;
}
