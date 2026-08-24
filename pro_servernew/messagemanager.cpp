#include "mainwindow.h"

// ==================== ��������Ϣ���������� ====================

void MainWindow::onRecvDataSlot()
{
    QByteArray data = tcpSocket->readAll();
    QString msg = QString::fromUtf8(data);

    // �� \n ���ֶ�����Ϣ��������ÿ����Ϣĩβ���� \n����ֹճ����
    QStringList lines = msg.split("\n");
    for(const QString &line : lines)
    {
        if(line.isEmpty()) continue;

        // ת���������Ӵ��ڣ������Ѵ򿪣�
        if(orderlist)
            orderlist->onServerMessage(line);

        QStringList parts = line.split("|");
        if(parts.isEmpty()) continue;
        QString cmd = parts.at(0);

        // ==================== һ����¼/ע����Ӧ ====================

        if(cmd == "LOGIN_OK")
        {
            this->show();
            loginPage->hide();
            qDebug() << "��¼�ɹ�����������Աҳ��";
        }
        else if(cmd == "LOGIN_FAIL")
        {
            EazeMessbox("��¼ʧ��", true, "�˺Ż���������");
        }
        else if(cmd == "REG_OK")
        {
            EazeMessbox("ע���ɹ�", false, "");
        }
        else if(cmd == "REG_FAIL")
        {
            QString reason = parts.size() >= 2 ? parts.at(1) : "";
            if(reason == "exists")
                EazeMessbox("ע��ʧ��", true, "���˺��ѱ�ע��");
            else if(reason == "empty")
                EazeMessbox("ע��ʧ��", true, "�˺Ż����벻��Ϊ��");
            else
                EazeMessbox("ע��ʧ��", true, "δ֪����");
        }

        // ==================== �����˵����� ====================

        else if(cmd == "MENU_SET")
        {
            // ����������һ����Ʒ������|����|�۸�
            if(parts.size() >= 4)
            {
                addDishItem(parts.at(1), parts.at(2).toInt(), parts.at(3).toDouble());
            }
        }
        else if(cmd == "MENU_LAST")
        {
            // �˵��������ϣ�����"ɾ��ѡ�в�Ʒ"��ť
            delDishItem();
        }
        else if(cmd == "MENU_UPDATE")
        {
            // �������㲥ʵʱ�������£�����|�¿���|�۸�
            if(parts.size() >= 3)
            {
                QString dishName = parts.at(1);
                int newNumber = parts.at(2).toInt();
                for(MenuNameNumber &val : listMenu)
                {
                    if(val.menuName == dishName)
                    {
                        val.countSpin->setValue(newNumber);
                        qDebug() << "��ͬ������:" << dishName << newNumber;
                        break;
                    }
                }
            }
        }

        // ==================== ������λ״̬ ====================

        else if(cmd == "SEAT_STATE")
        {
            if(parts.size() >= 2)
                updateSeatButtons(parts.at(1));
        }
    }
}
