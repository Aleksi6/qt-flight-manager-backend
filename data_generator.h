#ifndef DATA_GENERATOR_H
#define DATA_GENERATOR_H

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QRandomGenerator>
#include <QDateTime>
#include <QDebug>
#include <QStringList>
#include <QMap>

class DataGenerator {
public:
    /**
     * @brief 批量生成航班数据 + 自动生成关联订单
     * @param dailyCount 每天生成的航班数量 (默认60)
     * @param days 生成未来多少天的数据 (默认30天)
     */
    static bool generateFlights(int dailyCount = 60, int days = 30) {
        QSqlDatabase::database().transaction();

        // 1. 确保基础数据存在 (机场、航司、机型)
        if (!ensureBasicDataExist()) {
            QSqlDatabase::database().rollback();
            return false;
        }

        // 2. 获取基础ID列表
        QList<int> airportIds = getAllIds("Airport", "airport_id");
        QList<int> airlineIds = getAllIds("Airline", "airline_id");
        QList<int> aircraftIds = getAllIds("Aircraft", "aircraft_id");

        // 获取所有真实用户的ID和用户名，用于生成订单
        QMap<int, QString> users = getAllUsers();

        if (airportIds.size() < 2 || airlineIds.isEmpty() || aircraftIds.isEmpty()) {
            qDebug() << "基础数据不足，生成中止";
            QSqlDatabase::database().rollback();
            return false;
        }

        // 如果没有用户，无法生成订单，虽然可以生成航班但通常不符合预期
        if (users.isEmpty()) {
            qDebug() << "警告：User表中没有用户，将只生成航班不生成订单";
        }

        QList<int> userIds = users.keys();

        // 预加载机型座位数
        QMap<int, int> aircraftSeatsMap;
        for (int aid : aircraftIds) {
            aircraftSeatsMap[aid] = getAircraftSeats(aid);
        }

        // 准备航线映射
        QMap<int, QList<int>> airlineHubMap = buildAirlineHubMap();
        QList<int> majorHubs;
        for(int aid : airportIds) {
            QString iata = getIataCode(aid);
            if(iata == "PEK" || iata == "PVG" || iata == "CAN" || iata == "SZX") {
                majorHubs.append(aid);
            }
        }

        QSqlQuery query;
        query.prepare("INSERT INTO Flight (flight_number, origin_airport_id, destination_airport_id, "
                      "airline_id, aircraft_id, departure_time, arrival_time, price, remaining_seats) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");

        QDateTime currentBaseDate = QDateTime::currentDateTime();

        // [核心修改] 从今天开始生成 (d=0)，条件 d < days
        for (int d = 0; d < days; ++d) {
            QDate targetDate = currentBaseDate.addDays(d).date();

            // --- 第二层循环：生成当天的航班 ---
            for (int i = 0; i < dailyCount; ++i) {
                int airlineId = airlineIds[QRandomGenerator::global()->bounded(airlineIds.size())];
                int originId, destId;
                QList<int> hubs = airlineHubMap.value(airlineId);

                // --- 航线生成策略 ---
                int routeStrategy = QRandomGenerator::global()->bounded(100);

                if (routeStrategy < 40 && majorHubs.size() >= 2) {
                    originId = majorHubs[QRandomGenerator::global()->bounded(majorHubs.size())];
                    destId = originId;
                    while (destId == originId) destId = majorHubs[QRandomGenerator::global()->bounded(majorHubs.size())];
                } else if (routeStrategy < 80 && !hubs.isEmpty()) {
                    int baseId = hubs[QRandomGenerator::global()->bounded(hubs.size())];
                    int randomCity = airportIds[QRandomGenerator::global()->bounded(airportIds.size())];
                    while (randomCity == baseId || getCityId(randomCity) == getCityId(baseId)) {
                        randomCity = airportIds[QRandomGenerator::global()->bounded(airportIds.size())];
                    }
                    if (QRandomGenerator::global()->bounded(2) == 0) { originId = baseId; destId = randomCity; }
                    else { originId = randomCity; destId = baseId; }
                } else {
                    originId = airportIds[QRandomGenerator::global()->bounded(airportIds.size())];
                    destId = originId;
                    int safety = 0;
                    while ((destId == originId || getCityId(destId) == getCityId(originId)) && safety < 50) {
                        destId = airportIds[QRandomGenerator::global()->bounded(airportIds.size())];
                        safety++;
                    }
                    if(safety >= 50) continue;
                }

                // --- 生成时刻 ---
                int hour = 6 + QRandomGenerator::global()->bounded(18); // 06:00 - 24:00
                int minute = QRandomGenerator::global()->bounded(12) * 5;
                QDateTime departTime(targetDate, QTime(hour, minute));

                // 飞行时长 1.5h - 4.5h
                int durationSecs = 5400 + QRandomGenerator::global()->bounded(10800);
                QDateTime arrivalTime = departTime.addSecs(durationSecs);

                // --- 机型与价格 ---
                int aircraftId = aircraftIds[QRandomGenerator::global()->bounded(aircraftIds.size())];
                int maxSeats = aircraftSeatsMap.value(aircraftId, 160);
                int remainingSeats = maxSeats / 2 + QRandomGenerator::global()->bounded(maxSeats / 2);

                QString flightNum = getAirlineCode(airlineId) + QString::number(QRandomGenerator::global()->bounded(1000, 9999));
                double basePrice = 400.0 + (durationSecs / 60) * 1.5 + QRandomGenerator::global()->bounded(500);

                query.addBindValue(flightNum);
                query.addBindValue(originId);
                query.addBindValue(destId);
                query.addBindValue(airlineId);
                query.addBindValue(aircraftId);
                query.addBindValue(departTime);
                query.addBindValue(arrivalTime);
                query.addBindValue(basePrice);
                query.addBindValue(remainingSeats);

                if (query.exec()) {
                    int flightId = query.lastInsertId().toInt();

                    // =========================================================
                    // 生成关联订单 (每航班5个)
                    // =========================================================
                    if (!userIds.isEmpty()) {
                        for(int k=0; k<5; ++k) {
                            int randUserIdx = QRandomGenerator::global()->bounded(userIds.size());
                            int userId = userIds[randUserIdx];
                            QString username = users[userId];

                            // 状态分布
                            int status = 1;
                            int r = QRandomGenerator::global()->bounded(100);
                            if(r < 10) status = 0;      // 待支付
                            else if(r < 20) status = 2; // 已取消
                            else status = 1;            // 已完成

                            // 下单时间：起飞前 1~3 天
                            QDateTime orderTime = departTime.addDays(-QRandomGenerator::global()->bounded(1, 4));

                            QSqlQuery qOrder;
                            qOrder.prepare("INSERT INTO `Order` (user_id, flight_id, order_status, total_price, created_at) "
                                           "VALUES (?, ?, ?, ?, ?)");
                            qOrder.addBindValue(userId);
                            qOrder.addBindValue(flightId);
                            qOrder.addBindValue(status);
                            qOrder.addBindValue(basePrice);
                            qOrder.addBindValue(orderTime);

                            if(qOrder.exec()) {
                                int orderId = qOrder.lastInsertId().toInt();
                                QSqlQuery qPass;
                                qPass.prepare("INSERT INTO Passenger (order_id, passenger_name, id_card_number) VALUES (?, ?, ?)");
                                qPass.addBindValue(orderId);
                                qPass.addBindValue(username);
                                qPass.addBindValue("11010119900101" + QString::number(QRandomGenerator::global()->bounded(1000,9999)));
                                qPass.exec();
                            }
                        }
                    }
                } else {
                    QSqlDatabase::database().rollback();
                    qDebug() << "插入航班失败:" << query.lastError().text();
                    return false;
                }
            }
        }

        QSqlDatabase::database().commit();
        qDebug() << "成功生成未来" << days << "天的数据（从今天开始），包含配套订单";
        return true;
    }

    /**
     * @brief 清空系统所有业务数据
     */
    static bool clearAllData() {
        QSqlDatabase db = QSqlDatabase::database();
        db.transaction();
        QSqlQuery query;

        if (!query.exec("SET FOREIGN_KEY_CHECKS = 0")) { db.rollback(); return false; }

        bool s1 = query.exec("TRUNCATE TABLE Passenger");
        bool s2 = query.exec("TRUNCATE TABLE `Order`");
        bool s3 = query.exec("TRUNCATE TABLE Flight");

        query.exec("SET FOREIGN_KEY_CHECKS = 1");

        if (s1 && s2 && s3) {
            db.commit();
            return true;
        } else {
            db.rollback();
            return false;
        }
    }

private:
    // [辅助函数]
    static QMap<int, QString> getAllUsers() {
        QMap<int, QString> map;
        QSqlQuery q("SELECT user_id, username FROM User");
        while(q.next()) {
            map.insert(q.value(0).toInt(), q.value(1).toString());
        }
        return map;
    }

    static int getAircraftSeats(int aircraftId) {
        QSqlQuery q;
        q.prepare("SELECT total_seats FROM Aircraft WHERE aircraft_id = ?");
        q.addBindValue(aircraftId);
        if(q.exec() && q.next()) return q.value(0).toInt();
        return 160;
    }

    static QString getCityName(int airportId) {
        QSqlQuery q; q.prepare("SELECT city_name FROM Airport WHERE airport_id=?"); q.addBindValue(airportId);
        if(q.exec() && q.next()) return q.value(0).toString();
        return "";
    }
    static QString getCityId(int airportId) { return getCityName(airportId); }

    static QList<int> getAllIds(const QString& t, const QString& col) {
        QList<int> l; QSqlQuery q("SELECT " + col + " FROM " + t);
        while(q.next()) l.append(q.value(0).toInt());
        return l;
    }

    static QString getAirlineCode(int id) {
        QSqlQuery q; q.prepare("SELECT iata_code FROM Airline WHERE airline_id=?"); q.addBindValue(id);
        if(q.exec() && q.next()) return q.value(0).toString();
        return "FL";
    }

    static QString getIataCode(int id) {
        QSqlQuery q; q.prepare("SELECT iata_code FROM Airport WHERE airport_id=?"); q.addBindValue(id);
        if(q.exec() && q.next()) return q.value(0).toString();
        return "";
    }

    static int getId(const QString& t, const QString& idCol, const QString& codeCol, const QString& val) {
        QSqlQuery q; q.prepare("SELECT " + idCol + " FROM " + t + " WHERE " + codeCol + "=?");
        q.addBindValue(val);
        if(q.exec() && q.next()) return q.value(0).toInt();
        return -1;
    }

    static QMap<int, QList<int>> buildAirlineHubMap() {
        QMap<int, QList<int>> map;
        int pek = getId("Airport", "airport_id", "iata_code", "PEK");
        int pvg = getId("Airport", "airport_id", "iata_code", "PVG");
        int can = getId("Airport", "airport_id", "iata_code", "CAN");
        int szx = getId("Airport", "airport_id", "iata_code", "SZX");
        int tfu = getId("Airport", "airport_id", "iata_code", "TFU");
        int hgh = getId("Airport", "airport_id", "iata_code", "HGH");

        int ca = getId("Airline", "airline_id", "iata_code", "CA");
        int mu = getId("Airline", "airline_id", "iata_code", "MU");
        int cz = getId("Airline", "airline_id", "iata_code", "CZ");
        int sc = getId("Airline", "airline_id", "iata_code", "3U");
        int zh = getId("Airline", "airline_id", "iata_code", "ZH");
        int spring = getId("Airline", "airline_id", "iata_code", "9C");
        int sda = getId("Airline", "airline_id", "iata_code", "SC");

        if(ca!=-1 && pek!=-1) map[ca] << pek;
        if(mu!=-1 && pvg!=-1) map[mu] << pvg;
        if(cz!=-1) { if(can!=-1) map[cz]<<can; if(pek!=-1) map[cz]<<pek; }
        if(sc!=-1 && tfu!=-1) map[sc] << tfu;
        if(zh!=-1 && szx!=-1) map[zh] << szx;
        if(spring!=-1) { if(pvg!=-1) map[spring]<<pvg; if(hgh!=-1) map[spring]<<hgh; }
        if(sda!=-1) { if(hgh!=-1) map[sda]<<hgh; if(pek!=-1) map[sda]<<pek; }
        return map;
    }

    static bool ensureBasicDataExist() {
        QSqlQuery q;
        // 如果表为空，插入基础数据 (这里保留你原来的 SQL，防止空数据库报错)
        QStringList s1;
        s1 << "INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES ('北京首都国际机场', '北京', 'PEK')"
           << "INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES ('上海浦东国际机场', '上海', 'PVG')"
           << "INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES ('广州白云国际机场', '广州', 'CAN')"
           << "INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES ('深圳宝安国际机场', '深圳', 'SZX')"
           << "INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES ('成都天府国际机场', '成都', 'TFU')"
           << "INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES ('杭州萧山国际机场', '杭州', 'HGH')";
        for(auto s:s1) q.exec(s);

        QStringList s2;
        s2 << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('中国国际航空', 'CA')"
           << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('东方航空', 'MU')"
           << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('南方航空', 'CZ')"
           << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('四川航空', '3U')"
           << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('深圳航空', 'ZH')"
           << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('春秋航空', '9C')"
           << "INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES ('山东航空', 'SC')";
        for(auto s:s2) q.exec(s);

        QStringList s3;
        s3 << "INSERT IGNORE INTO Aircraft (model_name, total_seats) VALUES ('B737-800', 180)"
           << "INSERT IGNORE INTO Aircraft (model_name, total_seats) VALUES ('A320', 160)"
           << "INSERT IGNORE INTO Aircraft (model_name, total_seats) VALUES ('A330', 280)"
           << "INSERT IGNORE INTO Aircraft (model_name, total_seats) VALUES ('B787', 250)";
        for(auto s:s3) q.exec(s);

        return true;
    }
};

#endif // DATA_GENERATOR_H
