/**
 * @file MessageModule.h
 * @brief 消息处理模块
 *
 * 统一解析服务器下发的所有命令消息，并分派到UI设置模块执行对应业务。
 *
 * 设计要点：
 * - 所有命令解析集中在handleMessage中，新增命令只需扩展此方法
 * - 解析后只调用UISetupModule的接口更新数据/UI，不直接操作控件
 * - 座位状态通过seatStateChanged信号通知主窗口刷新
 */

#ifndef MESSAGEMODULE_H
#define MESSAGEMODULE_H

#include <QObject>
#include <QString>
#include <QStringList>

class UISetupModule;

/**
 * @brief 消息处理模块
 *
 * 负责解析服务器消息（ORDER_SUCCESS、SEAT_STATE、MENU_*等），
 * 并调用UISetupModule完成数据与界面更新。
 */
class MessageModule : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数（依赖注入）
     * @param uiSetup UI设置模块（用于更新数据与界面）
     * @param parent 父对象
     */
    explicit MessageModule(UISetupModule *uiSetup, QObject *parent = nullptr);

    /**
     * @brief 解析并处理一条服务器消息
     * @param message 单条消息内容（已去除\n分隔符）
     * @return true表示消息已被处理
     */
    bool handleMessage(const QString &message);

signals:
    /**
     * @brief 收到座位占用状态时发射
     * @param seatList 占用座位列表（逗号分隔，如"1,3,5"，无占用为"0"）
     */
    void seatStateChanged(const QString &seatList);

private:
    UISetupModule *m_uiSetup;   // UI设置模块

    /**
     * @brief 记录日志
     */
    void log(const QString &message);
};

#endif // MESSAGEMODULE_H
