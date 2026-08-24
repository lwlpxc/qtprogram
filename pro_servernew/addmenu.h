#ifndef ADDMENU_H
#define ADDMENU_H

#include <QMainWindow>
#include <QTcpSocket>
#include <QListWidgetItem>


namespace Ui {
class addmenu;
}

class addmenu : public QMainWindow
{
    Q_OBJECT

public:
    explicit addmenu(QTcpSocket *socket, QWidget *parent = nullptr);
    ~addmenu();

    void onServerMessage(const QString &line);  // 接收主窗口转发的服务器消息  
    void Alltotal();

private:
    QListWidgetItem *totalItem;
    Ui::addmenu *ui;
    QTcpSocket *ordersocket;                   // 与服务器通信的 socket
    double totalIncome;                        // 累计所有订单的总收入
};

#endif // ADDMENU_H
