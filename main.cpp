#include <QCoreApplication>
#include <QHttpServer>
#include <QTcpServer>
#include <QHostAddress>
#include <QSqlDatabase>
#include <QDebug>

// 包含所有模块头文件
#include "db_manager.h"
#include "auth_handler.h"
#include "admin_handler.h"
#include "flight_order_handler.h"
#include "user_handler.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    // 1. 初始化数据库连接
    if (!DBManager::connect()) {
        qCritical() << "!! 无法启动服务器：数据库连接失败";
        return -1;
    }

    QHttpServer server;

    // 2. 注册路由
    AuthHandler::registerRoutes(server);
    AdminHandler::registerRoutes(server);
    FlightOrderHandler::registerRoutes(server);
    UserHandler::registerRoutes(server);

    // 3. 启动服务器 (使用兼容性更强的 bind 方式)
    const quint16 port = 8080;
    QTcpServer *tcpServer = new QTcpServer(&app);

    // 先让 TcpServer 监听
    if (!tcpServer->listen(QHostAddress::Any, port)) {
        qCritical() << "!! 端口监听失败:" << port;
        return -1;
    }

    // 再将 Http Server 绑定到 TcpServer
    if (!server.bind(tcpServer)) {
        qCritical() << "!! HTTP Server 绑定失败";
        return -1;
    }

    qDebug() << "========================================";
    qDebug() << "航班管理系统后端已启动 | 端口:" << port;
    qDebug() << "数据库驱动:" << QSqlDatabase::database().driverName();
    qDebug() << "========================================";

    return app.exec();
}
