#ifndef LOGPAGE_H
#define LOGPAGE_H

#include <QMainWindow>

class MainWindow;

namespace Ui {
class LogPage;
}

class LogPage : public QMainWindow
{
    Q_OBJECT

public:
    explicit LogPage(MainWindow *mainWin, QWidget *parent = nullptr);
    ~LogPage();

private slots:
    void on_pushButton_clicked();        // 登录按钮
    void on_pushButton_2_clicked();      // 注册按钮
    void on_lineEdit_password_cursorPositionChanged();
    void on_lineEdit_accout_cursorPositionChanged();

private:
    Ui::LogPage *ui;
    MainWindow *mainWin;                 // 用于获取 TCP socket
};

#endif // LOGPAGE_H
