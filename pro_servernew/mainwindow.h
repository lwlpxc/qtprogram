#ifndef MAINWINDOW_H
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

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

private:
    Ui::MainWindow *ui;

    static QString sqlTable;

    QListWidgetItem *delMyBtn;        // �б��ײ���"ɾ��ѡ�в�Ʒ"��ť��
    addmenu *orderlist;              // ���������Ӵ���
    LogPage *loginPage;              // ��¼ҳ��

    struct MenuNameNumber
    {
        QString menuName;
        QSpinBox *countSpin;
    };
    std::vector<struct MenuNameNumber> listMenu;

    QListWidget *orderListWidget;    // �����б��ؼ�
    QTcpSocket *tcpSocket;          // ����������

    void initTcpConnection();       // 初始化 TCP 连接（实现见 tcpmanager.cpp）

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    QTcpSocket* getSocket() { return tcpSocket; }

    static void EazeMessbox(QString YouSay, bool IsTip, QString YouTip);
    void addDishItem(const QString &dishName, int Number, double Price = 0.0);
    void delDishItem();
    void updateSeatButtons(const QString &seatList);

private slots:
    void onConnectedSlot();
    void onErrorSlot();
    void onRecvDataSlot();
    void on_pushButton_0_clicked();      // ���Ӳ�Ʒ��ť
    void on_pushButton_order_clicked();  // ����������ť
    void on_pushButton_log_clicked();
};
#endif // MAINWINDOW_H
