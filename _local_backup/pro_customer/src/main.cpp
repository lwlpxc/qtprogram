#include "mainwindow.h"

#include <QApplication>

/**
 * ============================================================
 * 程序入口 —— 整个应用的起点
 * ============================================================
 * 执行顺序：
 *   1. 创建 QApplication（Qt 应用对象，管理事件循环）
 *   2. new MainWindow -> 触发 MainWindow 构造函数（见 mainwindow.cpp）
 *      - initUI()          初始化界面样式 + 中文输入法
 *      - initModules()     通过 ModuleFactory 创建 4 个业务模块
 *      - connectModules()  把模块之间的信号槽连起来（关键！跳转地图）
 *      - connectToServer() 连接服务器 192.168.61.143:8888
 *   3. w.show() 显示窗口
 *   4. a.exec() 进入事件循环，之后所有逻辑都由"信号槽"驱动
 *
 * 之后代码怎么跑？请看 mainwindow.cpp 的 MainWindow 构造函数，
 * 它会一路带着你看：网络数据 -> onDataReceived -> 消息处理器 -> 业务 Manager
 * ============================================================
 */
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;      // 构造函数里完成了所有模块装配（跳转：mainwindow.cpp 第21行）
    w.show();
    return a.exec();   // 进入事件循环，等待用户操作和网络数据
}
