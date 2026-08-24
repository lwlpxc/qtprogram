#include "mainwindow.h"

#include <QApplication>
#include "mySql.h"

//服务器端口只负责存储数据
//这是我的第二次提交

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    //初始化全局数据库（所有文件共用一个 db）
    if(!initDatabase("AccoutPassword.db"))
    {
        qDebug()<<"创建数据库失败";
    }

    MainWindow w;
    w.show();
    return a.exec();
}
