/**
 * @file UISetupModule.h
 * @brief UI设置模块
 *
 * 集中管理所有UI元素的创建、布局与属性设置，
 * 同时维护订单与菜单的业务数据（数据与界面统一管理）。
 *
 * 设计要点：
 * - 通过bindOrderControls/bindMenuControls注入控件指针，不直接依赖窗口类
 * - 数据操作返回业务结果（如被退菜名），通信动作由UIInteractionModule负责
 * - 列表内按钮（删除/添加菜品）点击时通过信号通知交互模块
 * - 依赖注入：控件指针由窗口构造时注入，实现界面层与模块解耦
 */

#ifndef UISETUPMODULE_H
#define UISETUPMODULE_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QListWidget>
#include <QLabel>
#include <QListWidgetItem>
#include <QWidget>
#include <vector>

/**
 * @brief UI设置模块
 *
 * 负责订单/菜单列表项创建、按钮行构建、样式设置，
 * 并维护对应业务数据结构。
 */
class UISetupModule : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 订单菜品数据结构
     */
    struct OrderDishInfo
    {
        QString menuName;    // 菜名
        int menuNumber;      // 数量
        double price;        // 单价
        QLabel *numLabel;    // 界面上显示数量的标签
    };

    /**
     * @brief 菜单菜品数据结构
     */
    struct MenuDishInfo
    {
        QString dishName;         // 菜名
        int number;               // 库存
        QLabel *numLabel;         // 库存标签
        QLabel *priceLabel;       // 价格标签
        QListWidgetItem *item;    // 对应列表项
    };

    explicit UISetupModule(QObject *parent = nullptr);

    // ==================== 控件绑定 ====================

    /**
     * @brief 绑定订单列表控件
     * @param listWidget 订单列表
     * @param priceLabel 总价标签
     */
    void bindOrderControls(QListWidget *listWidget, QLabel *priceLabel);

    /**
     * @brief 绑定菜单列表控件
     * @param listWidget 菜单列表
     */
    void bindMenuControls(QListWidget *listWidget);

    // ==================== 样式与布局 ====================

    /**
     * @brief 初始化主窗口列表选中高亮样式
     */
    void initMainWindowStyle();

    /**
     * @brief 初始化菜单窗口列表选中高亮样式
     */
    void initMenuWindowStyle();

    /**
     * @brief 根据座位占用列表刷新座位按钮样式
     * @param window 主窗口（用于查找座位按钮）
     * @param seatList 占用座位列表（逗号分隔，如"1,3,5"）
     */
    void updateSeatButtons(QWidget *window, const QString &seatList);

    // ==================== 订单相关 ====================

    /**
     * @brief 添加一道菜到订单（同名菜自动累加数量）
     * @param dishName 菜名
     * @param price 单价
     */
    void addDishToOrder(const QString &dishName, double price);

    /**
     * @brief 在订单列表底部创建/刷新"删除选中菜品"按钮行
     */
    void createDeleteButton();

    /**
     * @brief 删除当前选中行的菜品（退一份）
     * @return 被退菜名；失败返回空串
     */
    QString removeSelectedDish();

    /**
     * @brief 刷新总价显示
     */
    void updateTotalPrice();

    /**
     * @brief 清空所有订单数据和界面
     */
    void clearOrder();

    /**
     * @brief 判断订单是否为空
     */
    bool isOrderEmpty() const;

    /**
     * @brief 生成结算消息字符串
     * @param seatNum 座位号
     * @return 结算消息（格式：CUSTOM_FINISH_ORDER|座位号|总价|菜名:数量:单价,...）
     */
    QString buildCheckoutMessage(int seatNum);

    // ==================== 菜单相关 ====================

    /**
     * @brief 添加一道菜到菜单列表
     * @param dishName 菜名
     * @param number 库存数量
     * @param price 价格
     */
    void addDishToMenu(const QString &dishName, int number, double price);

    /**
     * @brief 在菜单列表底部创建/刷新"增加选中菜品"按钮行
     */
    void createAddButton();

    /**
     * @brief 更新菜品库存显示
     * @param dishName 菜名
     * @param newNumber 新库存
     */
    void updateDishNumber(const QString &dishName, int newNumber);

    /**
     * @brief 更新菜品价格显示
     * @param dishName 菜名
     * @param newPrice 新价格
     */
    void updateDishPrice(const QString &dishName, double newPrice);

    /**
     * @brief 菜品上架（新增菜单项）
     * @param dishName 菜名
     */
    void addDishToShelf(const QString &dishName);

    /**
     * @brief 菜品下架（移除菜单项）
     * @param dishName 菜名
     */
    void removeDishFromShelf(const QString &dishName);

    /**
     * @brief 对当前选中行执行选菜操作（售罄检查+本地扣减）
     * @return 可下单的菜名；售罄或无效行返回空串
     */
    QString orderSelectedDish();

signals:
    /**
     * @brief 菜单窗口"增加选中菜品"按钮被点击时发射
     */
    void addButtonClicked();

    /**
     * @brief 主窗口"删除一份选中菜品"按钮被点击时发射
     */
    void deleteButtonClicked();

private:
    // ==================== 订单数据与控件 ====================

    std::vector<OrderDishInfo> m_orderList;   // 已点菜品列表
    QListWidget *m_orderListWidget;           // 订单列表控件
    QLabel *m_priceLabel;                     // 总价标签
    QListWidgetItem *m_delButton;             // 删除按钮行

    // ==================== 菜单数据与控件 ====================

    QList<MenuDishInfo> m_menuDishes;         // 菜单菜品列表
    QListWidget *m_menuListWidget;            // 菜单列表控件
    QListWidgetItem *m_addButton;             // 添加按钮行

    /**
     * @brief 记录日志
     */
    void log(const QString &message);
};

#endif // UISETUPMODULE_H
