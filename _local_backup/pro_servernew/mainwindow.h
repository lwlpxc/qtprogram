﻿#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QListWidgetItem>
#include <QListWidget>
#include <QTcpSocket>
#include <QHostAddress>
#include <vector>
#include <QSpinBox>

class LogPage;
class addmenu;
class MainWindowSlotHandler;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

private:
    Ui::MainWindow *ui;

    static QString sqlTable;

    QListWidgetItem *delMyBtn;        // ??б????????????"??????????в????"??????????
    addmenu *orderlist;              // ??????????????????????????
    LogPage *loginPage;              // ????????????

    struct MenuNameNumber
    {
        QString menuName;
        QSpinBox *countSpin;
    };
    std::vector<struct MenuNameNumber> listMenu;

    QListWidget *orderListWidget;    // ??????????б????????
    QTcpSocket *tcpSocket;          // ????????????????????

    // 独立按钮处理模块（负责添加菜品/订单管理/退出登录）
    MainWindowSlotHandler *m_slotHandler;

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    QTcpSocket* getSocket() { return tcpSocket; }

    static void EazeMessbox(QString YouSay, bool IsTip, QString YouTip);
    void addDishItem(const QString &dishName, int Number, double Price = 0.0);
    void delDishItem();
    void updateSeatButtons(const QString &seatList);

    // 供 MainWindowSlotHandler 调用的公开接口
    bool isDishExists(const QString &dishName) const;   // 查重
    void addDishToUi(const QString &dishName);          // 列表插入新菜品行

private slots:
    void onConnectedSlot();
    void onErrorSlot();
    void onRecvDataSlot();
    void onOpenOrderRequested();      // 打开订单管理子窗口（handler 信号触发）
    void onBackToLoginRequested();    // 返回登录页（handler 信号触发）
};
#endif // MAINWINDOW_H
