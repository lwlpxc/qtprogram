#include "logpage.h"
#include "ui_logpage.h"
#include "mainwindow.h"
#include <QDebug>
#include <QMessageBox>

LogPage::LogPage(MainWindow *mainWin, QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::LogPage),
    mainWin(mainWin)
{
    ui->setupUi(this);
}

LogPage::~LogPage()
{
    delete ui;
}

void LogPage::on_pushButton_2_clicked()
{
    QString acc = ui->lineEdit_accout->text();
    QString pwd = ui->lineEdit_password->text();

    if(acc.isEmpty() || pwd.isEmpty())
    {
        MainWindow::EazeMessbox("注册失败", true, "账号或密码不能为空");
        return;
    }

    QTcpSocket *sock = mainWin->getSocket();
    if(sock && sock->state() == QAbstractSocket::ConnectedState)
    {
        QString msg = QString("ADMIN_REG|%1|%2\n").arg(acc).arg(pwd);
        sock->write(msg.toUtf8());
        qDebug() << "发送注册请求:" << msg;
    }
    else
    {
        MainWindow::EazeMessbox("注册失败", true, "未连接到服务器");
    }
}

void LogPage::on_pushButton_clicked()
{
    QString acc = ui->lineEdit_accout->text();
    QString pwd = ui->lineEdit_password->text();

    if(acc.isEmpty())
    {
        MainWindow::EazeMessbox("登录失败", true, "账号不能为空");
        return;
    }

    QTcpSocket *sock = mainWin->getSocket();
    if(sock && sock->state() == QAbstractSocket::ConnectedState)
    {
        QString msg = QString("ADMIN_LOG|%1|%2\n").arg(acc).arg(pwd);
        sock->write(msg.toUtf8());
        qDebug() << "发送登录请求:" << msg;
    }
    else
    {
        MainWindow::EazeMessbox("登录失败", true, "未连接到服务器");
    }
}

void LogPage::on_lineEdit_password_cursorPositionChanged()
{
    QString pwd = ui->lineEdit_password->text();
    if(pwd.size() > 20)
    {
        MainWindow::EazeMessbox("密码过长", true, "密码不可以超过20位");
    }
}

void LogPage::on_lineEdit_accout_cursorPositionChanged()
{
    QString acc = ui->lineEdit_accout->text();
    if(acc.size() > 20)
    {
        MainWindow::EazeMessbox("账号过长", true, "账号不可以超过20位");
    }
}
