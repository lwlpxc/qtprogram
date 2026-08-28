QT       += core gui network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

# ͷ�ļ�Ŀ¼������ .h ͳһ���� inc �£�
INCLUDEPATH += $$PWD/inc

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    src/main.cpp \
    src/mainwindow.cpp \
    src/nowmenu.cpp \
    src/TcpClient.cpp \
    src/OrderManager.cpp \
    src/MenuManager.cpp \
    src/OrderMessageHandler.cpp \
    src/MenuMessageHandler.cpp \
    src/MainWindowSlotHandler.cpp \
    src/NowMenuSlotHandler.cpp \
    src/ModuleFactory.cpp

HEADERS += \
    inc/mainwindow.h \
    inc/nowmenu.h \
    inc/ITcpClient.h \
    inc/IMessageHandler.h \
    inc/TcpClient.h \
    inc/OrderManager.h \
    inc/MenuManager.h \
    inc/OrderMessageHandler.h \
    inc/MenuMessageHandler.h \
    inc/MainWindowSlotHandler.h \
    inc/NowMenuSlotHandler.h \
    inc/ModuleFactory.h

FORMS += \
    mainwindow.ui \
    nowmenu.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

include     ($$PWD/easyInput/easyInput.pri)

