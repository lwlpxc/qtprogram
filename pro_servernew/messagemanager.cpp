#include "mainwindow.h"
#include "addmenu.h"
#include "logpage.h"
#include <QDebug>
#include <QStringList>

// ==================== 接收服务器消息处理函数 ====================
// 本文件集中管理 MainWindow 的服务器消息接收与处理逻辑：
//   - onRecvDataSlot()  读取 TCP 数据、按协议解析并分发各指令
// 该函数是 MainWindow 的槽函数（slot），绑定到 tcpSocket 的 readyRead 信号。
// 每当服务器通过 TCP 连接向本客户端发送数据时，该函数都会被自动触发调用。
// 它的职责是：读取服务器下发的数据 -> 解析出每一条消息 -> 根据消息中的
// 指令名称（cmd）执行对应的业务逻辑（登录/注册响应、菜单设置、座位状态更新等）。

void MainWindow::onRecvDataSlot()
{
    // 一次性读取 TCP 接收缓冲区中当前可读的全部原始字节数据
    QByteArray data = tcpSocket->readAll();
    // 将收到的原始字节按 UTF-8 编码转换为字符串，便于后续解析处理
    QString msg = QString::fromUtf8(data);

    // 按换行符 \n 分割多条消息：
    // 协议约定每条消息的末尾都会带一个 \n 作为消息结束标志，
    // 这样即使服务器一次发来多条消息（发生"粘包"），也能逐条分离、分别处理。
    QStringList lines = msg.split("\n");
    for(const QString &line : lines)
    {
        if(line.isEmpty()) continue;   // 跳过空行（比如末尾多余的 \n 产生的空串）

        // 若订单子窗口（orderlist）已经创建并打开，
        // 则把这一行原始消息也转发给它，让子窗口同步处理该消息
        if(orderlist)
            orderlist->onServerMessage(line);

        // 消息格式约定：指令名|参数1|参数2|...
        // 每条消息以竖线 | 作为字段分隔符，拆分后得到各字段
        QStringList parts = line.split("|");
        if(parts.isEmpty()) continue;  // 没有解析出任何字段则直接忽略该行
        QString cmd = parts.at(0);     // 第一个字段就是指令名称（cmd）

        // ==================== 一、登录 / 注册响应 ====================

        if(cmd == "LOGIN_OK")
        {
            // 登录成功：隐藏登录页面，显示主窗口（管理员主页面）
            this->show();
            loginPage->hide();
            qDebug() << "登录成功，进入管理员页面";
        }
        else if(cmd == "LOGIN_FAIL")
        {
            // 登录失败：弹出错误提示框，提示用户账号或密码不正确
            EazeMessbox("登录失败", true, "账号或密码错误");
        }
        else if(cmd == "REG_OK")
        {
            // 注册成功：弹出成功提示框（无附加说明内容）
            EazeMessbox("注册成功", false, "");
        }
        else if(cmd == "REG_FAIL")
        {
            // 注册失败：根据服务器返回的具体原因字段，给出对应的错误提示
            QString reason = parts.size() >= 2 ? parts.at(1) : "";
            if(reason == "exists")
                EazeMessbox("注册失败", true, "该账号已被注册");
            else if(reason == "empty")
                EazeMessbox("注册失败", true, "账号或密码不能为空");
            else
                EazeMessbox("注册失败", true, "未知错误");
        }

        // ==================== 二、菜单相关指令 ====================

        else if(cmd == "MENU_SET")
        {
            // 服务器推送一条菜品信息：菜名|库存|价格
            // 将这条菜品添加到菜单列表中（如表格控件）进行显示
            if(parts.size() >= 4)
            {
                addDishItem(parts.at(1), parts.at(2).toInt(), parts.at(3).toDouble());
            }
        }
        else if(cmd == "MENU_LAST")
        {
            // 菜单数据发送完毕（最后一条标志消息）：
            // 清理临时占位的数据行，并启用"删除选中菜品"按钮
            delDishItem();
        }
        else if(cmd == "MENU_UPDATE")
        {
            // 菜品广播实时更新：菜名|新库存|价格
            // 服务器告知某个菜品的最新库存，这里在本地菜单列表中
            // 查找同名的菜品项，并同步更新它对应的库存显示控件
            if(parts.size() >= 3)
            {
                QString dishName = parts.at(1);
                int newNumber = parts.at(2).toInt();
                for(MenuNameNumber &val : listMenu)
                {
                    if(val.menuName == dishName)
                    {
                        // 更新该菜品对应的数量选择控件（如 QSpinBox）
                        val.countSpin->setValue(newNumber);
                        qDebug() << "已同步库存:" << dishName << newNumber;
                        break;   // 已找到目标菜品，立即退出循环，避免重复遍历
                    }
                }
            }
        }

        // ==================== 三、座位状态指令 ====================

        else if(cmd == "SEAT_STATE")
        {
            // 服务器推送座位状态变化：根据传入的状态字符串，
            // 更新界面上所有座位按钮的显示（如空闲/占用等）
            if(parts.size() >= 2)
                updateSeatButtons(parts.at(1));
        }
    }
}
