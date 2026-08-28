/**
 * @file TcpModule.h
 * @brief TCP通信模块
 *
 * 封装QTcpSocket提供TCP连接管理与数据收发能力，
 * 通过信号向上层模块通知连接状态和数据到达事件。
 *
 * 设计要点：
 * - 上层模块通过TcpModule对象通信，不直接接触QTcpSocket
 * - 数据到达统一通过dataReceived信号通知（可能包含多条\n分隔的消息）
 * - 连接失败通过errorOccurred信号上报
 */

#ifndef TCPMODULE_H
#define TCPMODULE_H

#include <QObject>
#include <QString>
#include <QTcpSocket>

/**
 * @brief 服务器连接配置
 *
 * 封装TCP连接参数，支持配置化管理。
 */
struct ServerConfig
{
    QString host;   // 服务器IP地址
    quint16 port;   // 服务器端口号

    // 默认配置
    ServerConfig() : host("192.168.61.143"), port(8888) {}
};

/**
 * @brief TCP通信模块
 *
 * 负责与服务器的连接管理、数据收发与错误上报。
 */
class TcpModule : public QObject
{
    Q_OBJECT

public:
    explicit TcpModule(QObject *parent = nullptr);
    ~TcpModule();

    /**
     * @brief 连接到指定服务器
     * @param host 服务器IP地址
     * @param port 服务器端口号
     */
    void connectToServer(const QString &host, quint16 port);

    /**
     * @brief 发送数据到服务器
     * @param data 待发送的字符串数据
     */
    void sendData(const QString &data);

    /**
     * @brief 断开与服务器的连接
     */
    void disconnectFromServer();

    /**
     * @brief 获取最近一次错误描述
     * @return 错误信息字符串
     */
    QString lastError() const;

    /**
     * @brief 检查当前是否已连接
     * @return 已连接返回true，否则返回false
     */
    bool isConnected() const;

signals:
    /**
     * @brief 连接服务器成功时发射
     */
    void connected();

    /**
     * @brief 收到服务器数据时发射
     * @param data 接收到的数据（可能包含多条\n分隔的消息）
     */
    void dataReceived(const QString &data);

    /**
     * @brief 连接发生错误时发射
     * @param errorString 错误描述
     */
    void errorOccurred(const QString &errorString);

private slots:
    void onSocketConnected();
    void onSocketReadyRead();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    QTcpSocket *m_socket;   // 底层socket

    /**
     * @brief 记录日志
     * @param message 日志消息
     */
    void log(const QString &message);
};

#endif // TCPMODULE_H
