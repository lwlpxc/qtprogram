/**
 * @file UIInteractionModule.h
 * @brief UI交互模块
 *
 * 集中处理所有按钮点击事件（座位选择、打开菜单、结算、选菜、退菜），
 * 通过调用TcpModule发送指令、UISetupModule执行数据/UI操作。
 *
 * 设计要点：
 * - 只持有TcpModule与UISetupModule的接口引用，不直接操作底层控件
 * - 按钮点击后：校验 -> 委托UISetupModule操作数据 -> 通过TcpModule发送指令
 * - 需要弹窗提示时通过requestMessageBox信号通知主窗口
 */

#ifndef UIINTERACTIONMODULE_H
#define UIINTERACTIONMODULE_H

#include <QObject>
#include <QString>

class TcpModule;
class UISetupModule;
class QLabel;
class QWidget;

/**
 * @brief UI交互模块
 *
 * 负责所有按钮点击事件的响应逻辑。
 */
class UIInteractionModule : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数（依赖注入）
     * @param tcp TCP通信模块
     * @param uiSetup UI设置模块
     * @param seatLabel 当前座位显示标签
     * @param parent 父对象
     */
    UIInteractionModule(TcpModule *tcp, UISetupModule *uiSetup,
                        QLabel *seatLabel, QObject *parent = nullptr);

    /**
     * @brief 初始化座位按钮连接（遍历窗口所有pushButton_XX按钮）
     * @param window 主窗口
     */
    void setupSeatButtons(QWidget *window);

    /**
     * @brief 获取当前选中的座位号
     * @return 座位号（未选择返回-1）
     */
    int currentSeat() const;

    /**
     * @brief 请求服务器下发菜单数据（菜单窗口打开时调用）
     */
    void requestMenu();

public slots:
    /**
     * @brief 座位按钮点击
     * @param seatNum 座位号
     */
    void onSeatButtonClicked(int seatNum);

    /**
     * @brief "加单"按钮点击：请求打开点餐菜单窗口
     */
    void onAddMenuClicked();

    /**
     * @brief "结算"按钮点击：校验座位/订单后发送结算消息
     */
    void onCheckoutClicked();

    /**
     * @brief 菜单窗口"增加选中菜品"按钮点击：选菜并发送点餐指令
     */
    void onAddDishClicked();

    /**
     * @brief 主窗口"删除一份选中菜品"按钮点击：退菜并发送退菜指令
     */
    void onDeleteDishClicked();

signals:
    /**
     * @brief 请求打开点餐菜单窗口
     */
    void requestOpenMenu();

    /**
     * @brief 请求弹出消息框
     * @param text 消息内容
     */
    void requestMessageBox(const QString &text);

private:
    TcpModule *m_tcp;               // TCP通信模块
    UISetupModule *m_uiSetup;       // UI设置模块
    QLabel *m_seatLabel;            // 当前座位显示标签
    int m_currentSeat;              // 当前选中的座位号

    /**
     * @brief 记录日志
     */
    void log(const QString &message);
};

#endif // UIINTERACTIONMODULE_H
