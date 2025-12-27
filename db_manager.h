#ifndef DB_MANAGER_H
#define DB_MANAGER_H

#include <QSqlDatabase>
#include <QSqlError>
#include <QDebug>

//数据库连接板块

class DBManager {
public:
    static bool connect() {
        QSqlDatabase db = QSqlDatabase::addDatabase("QODBC");

        QString connectionString = QString("DRIVER={MySQL ODBC 8.0 Unicode Driver};"
                                           "SERVER=localhost;"
                                           "DATABASE=FlightSystem;"
                                           "UID=root;"
                                           "PWD=20050102;"
                                           "PORT=3306;");

        db.setDatabaseName(connectionString);

        if (!db.open()) {
            qCritical() << "数据库连接失败:" << db.lastError().text();
            // 帮助调试：如果报错 "Driver not loaded"，请查看这里打印了哪些驱动
            qCritical() << "当前系统可用驱动:" << QSqlDatabase::drivers();
            return false;
        }
        qDebug() << "数据库连接成功!";
        return true;
    }
};

#endif
