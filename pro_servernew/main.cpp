#include "mainwindow.h"

#include "logpage.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);


    MainWindow w;

    return a.exec();
}
