#include "addmenu.h"
#include "ui_addmenu.h"

addmenu::addmenu(QTcpSocket *socket, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::addmenu)
    , ordersocket(socket)     // 保存
{
    ui->setupUi(this);

    ui->listWidget->setStyleSheet(
        "QListWidget::item { background: transparent; }"
        "QListWidget::item:hover { background: rgba(0,0,0,0.08); }"
        "QListWidget::item:selected { background: rgba(74,144,217,0.85); border-radius: 6px; }"
    );


    ordersocket->write("ADMIN_LOOK_ORDER\n");
    qDebug() << "??????????????б??";


}

void addmenu::onServerMessage(const QString &line)
{
    if(line.isEmpty())
    {
        return;
    }

    QStringList parts = line.split("|");
    if(parts.isEmpty())
    {
        return;
    }

    QString cmd = parts.at(0);
    if(cmd == "ORDER_INFO" && parts.size() >= 4)
    {
        qDebug()<<"??????????????????????";
        int seat = parts.at(1).toInt();
        double total = parts.at(2).toDouble();
        QString items = parts.at(3);

        ui->listWidget->addItem(QString("%1号桌  总价%2元  %3").arg(seat).arg(total).arg(items));

    }
}
addmenu::~addmenu()
{
    delete ui;
}

