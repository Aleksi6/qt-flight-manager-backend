#ifndef ADMIN_HANDLER_H
#define ADMIN_HANDLER_H

#include <QHttpServer>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDateTime>
#include "utils.h"
#include "data_generator.h"

class AdminHandler {
public:
    static void registerRoutes(QHttpServer &server) {

        // =========================================================================
        //  模块一：航班管理 (Flight Management)
        // =========================================================================

        // 1.1 新增航班
        server.route("/api/admin/flights/add", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QSqlQuery query;
            query.prepare("INSERT INTO Flight (flight_number, origin_airport_id, destination_airport_id, airline_id, aircraft_id, "
                          "departure_time, arrival_time, price, remaining_seats) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
            query.addBindValue(json.value("flight_number").toString());
            query.addBindValue(json.value("origin_airport_id").toInt());
            query.addBindValue(json.value("destination_airport_id").toInt());
            query.addBindValue(json.value("airline_id").toInt());
            query.addBindValue(json.value("aircraft_id").toInt());
            query.addBindValue(json.value("departure_time").toString().replace("T", " "));
            query.addBindValue(json.value("arrival_time").toString().replace("T", " "));
            query.addBindValue(json.value("price").toDouble());
            query.addBindValue(json.value("remaining_seats").toInt());

            if (query.exec()) {
                QJsonObject data;
                data["flight_id"] = query.lastInsertId().toInt();
                data["flight_number"] = json.value("flight_number").toString();
                return Utils::makeResponse(true, "航班创建成功", data);
            }
            return Utils::makeResponse(false, "创建失败：参数不合法或关联资源不存在");
        });

        // 1.2 修改航班
        server.route("/api/admin/flights/update", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int flightId = json.value("flight_id").toInt();

            QSqlQuery query;
            query.prepare("UPDATE Flight SET flight_number=?, origin_airport_id=?, destination_airport_id=?, airline_id=?, "
                          "aircraft_id=?, departure_time=?, arrival_time=?, price=?, remaining_seats=? WHERE flight_id=?");
            query.addBindValue(json.value("flight_number").toString());
            query.addBindValue(json.value("origin_airport_id").toInt());
            query.addBindValue(json.value("destination_airport_id").toInt());
            query.addBindValue(json.value("airline_id").toInt());
            query.addBindValue(json.value("aircraft_id").toInt());
            query.addBindValue(json.value("departure_time").toString().replace("T", " "));
            query.addBindValue(json.value("arrival_time").toString().replace("T", " "));
            query.addBindValue(json.value("price").toDouble());
            query.addBindValue(json.value("remaining_seats").toInt());
            query.addBindValue(flightId);

            if (query.exec() && query.numRowsAffected() > 0) {
                return Utils::makeResponse(true, "航班更新成功", QJsonObject{{"flight_id", flightId}});
            }
            return Utils::makeResponse(false, "更新失败：航班不存在");
        });

        // 1.3 删除航班 (含预订校验)
        server.route("/api/admin/flights/delete", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            int fid = QJsonDocument::fromJson(request.body()).object().value("flight_id").toInt();

            QSqlQuery check;
            check.prepare("SELECT COUNT(*) FROM `Order` WHERE flight_id = ? AND order_status != 2");
            check.addBindValue(fid);
            if (check.exec() && check.next() && check.value(0).toInt() > 0) {
                return Utils::makeResponse(false, "删除失败：该航班已有乘客预订");
            }

            QSqlQuery del;
            del.prepare("DELETE FROM Flight WHERE flight_id = ?");
            del.addBindValue(fid);
            if (del.exec()) return Utils::makeResponse(true, "航班删除成功", QJsonObject{{"flight_id", fid}});
            return Utils::makeResponse(false, "删除失败");
        });

        // 1.4 一键生成航班
        server.route("/api/admin/flights/generate", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            int count = QJsonDocument::fromJson(request.body()).object().value("count").toInt(60);
            if (DataGenerator::generateFlights(count, 30)) {
                return Utils::makeResponse(true, "生成成功", QJsonObject{{"daily_count", count}});
            }
            return Utils::makeResponse(false, "生成失败");
        });

        // // 1.5 查询航班列表
        // server.route("/api/admin/flights/list", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
        //     QJsonObject json = QJsonDocument::fromJson(request.body()).object();

        //     int originId = json.value("origin_airport_id").toInt();
        //     int destId = json.value("destination_airport_id").toInt();
        //     QString date = json.value("date").toString();
        //     int page = json.value("page").toInt(1);
        //     int limit = json.value("limit").toInt(50);
        //     int offset = (page - 1) * limit;

        //     QString sql = "FROM Flight WHERE 1=1";
        //     QVariantList args;

        //     if (originId > 0) { sql += " AND origin_airport_id = ?"; args << originId; }
        //     if (destId > 0) { sql += " AND destination_airport_id = ?"; args << destId; }
        //     if (!date.isEmpty()) { sql += " AND DATE(departure_time) = ?"; args << date; }

        //     if (!json.value("price_min").isNull()) { sql += " AND price >= ?"; args << json.value("price_min").toDouble(); }
        //     if (!json.value("price_max").isNull()) { sql += " AND price <= ?"; args << json.value("price_max").toDouble(); }

        //     QString period = json.value("departure_period").toString();
        //     if (!period.isEmpty()) {
        //         if (period == "Morning") sql += " AND HOUR(departure_time) BETWEEN 6 AND 11";
        //         else if (period == "Afternoon") sql += " AND HOUR(departure_time) BETWEEN 12 AND 17";
        //         else if (period == "Evening") sql += " AND HOUR(departure_time) BETWEEN 18 AND 23";
        //         else if (period == "Night") sql += " AND HOUR(departure_time) BETWEEN 0 AND 5";
        //     }

        //     QSqlQuery countQuery; countQuery.prepare("SELECT COUNT(*) " + sql);
        //     for(const auto &arg : args) countQuery.addBindValue(arg);
        //     int total = 0; if (countQuery.exec() && countQuery.next()) total = countQuery.value(0).toInt();

        //     QSqlQuery query; query.prepare("SELECT * " + sql + " ORDER BY departure_time ASC LIMIT ? OFFSET ?");
        //     for(const auto &arg : args) query.addBindValue(arg);
        //     query.addBindValue(limit); query.addBindValue(offset);

        //     QJsonArray dataList;
        //     if (query.exec()) {
        //         while (query.next()) {
        //             QJsonObject f;
        //             f["flight_id"] = query.value("flight_id").toInt();
        //             f["flight_number"] = query.value("flight_number").toString();
        //             f["origin_airport_id"] = query.value("origin_airport_id").toInt();
        //             f["destination_airport_id"] = query.value("destination_airport_id").toInt();
        //             f["airline_id"] = query.value("airline_id").toInt();
        //             f["aircraft_id"] = query.value("aircraft_id").toInt();
        //             f["departure_time"] = query.value("departure_time").toDateTime().toString("yyyy-MM-ddTHH:mm:ss");
        //             f["arrival_time"] = query.value("arrival_time").toDateTime().toString("yyyy-MM-ddTHH:mm:ss");
        //             f["price"] = query.value("price").toDouble();
        //             f["remaining_seats"] = query.value("remaining_seats").toInt();
        //             dataList.append(f);
        //         }
        //     }
        //     QJsonObject response; response["status"] = true; response["data"] = dataList;
        //     response["meta"] = QJsonObject{{"page", page}, {"limit", limit}, {"total", total}};
        //     return QHttpServerResponse(response);
        // });


        // =========================================================================
        //  模块二：订单管理 (Order Management) -> [核心优化]
        // =========================================================================

        // 2.1 订单搜索与筛选
        server.route("/api/admin/orders/search", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int page = json.value("page").toInt(1);
            int limit = json.value("limit").toInt(50);
            int offset = (page - 1) * limit;

            // [修改] 增加 f.arrival_time 和 al.airline_name 字段查询
            QString sql = "SELECT o.*, u.username, f.flight_number, f.departure_time, f.arrival_time, "
                          "al.airline_name, "
                          "ap_dep.city_name as dep_city, ap_arr.city_name as arr_city "
                          "FROM `Order` o "
                          "JOIN User u ON o.user_id = u.user_id "
                          "JOIN Flight f ON o.flight_id = f.flight_id "
                          "JOIN Airline al ON f.airline_id = al.airline_id "
                          "JOIN Airport ap_dep ON f.origin_airport_id = ap_dep.airport_id "
                          "JOIN Airport ap_arr ON f.destination_airport_id = ap_arr.airport_id "
                          "WHERE 1=1 ";

            QVariantList args;
            if (json.contains("origin") && !json["origin"].toString().isEmpty()) {
                sql += " AND ap_dep.city_name LIKE ? "; args << "%" + json["origin"].toString() + "%";
            }
            if (json.contains("destination") && !json["destination"].toString().isEmpty()) {
                sql += " AND ap_arr.city_name LIKE ? "; args << "%" + json["destination"].toString() + "%";
            }
            if (json.contains("date") && !json["date"].toString().isEmpty()) {
                sql += " AND DATE(f.departure_time) = ? "; args << json["date"].toString();
            }

            QSqlQuery cQuery; cQuery.prepare("SELECT COUNT(*) FROM (" + sql + ") as t");
            for(const auto &a : args) cQuery.addBindValue(a);
            int total = 0; if (cQuery.exec() && cQuery.next()) total = cQuery.value(0).toInt();

            sql += " ORDER BY o.created_at DESC LIMIT ? OFFSET ?";
            args << limit << offset;

            QSqlQuery query; query.prepare(sql);
            for(const auto &a : args) query.addBindValue(a);

            QJsonArray list;
            if (query.exec()) {
                while(query.next()) {
                    QJsonObject o;
                    o["order_id"] = query.value("order_id").toInt();
                    o["username"] = query.value("username").toString();
                    o["flight_number"] = query.value("flight_number").toString();
                    o["route"] = query.value("dep_city").toString() + " -> " + query.value("arr_city").toString();

                    // [核心修改] 返回到达时间和航司名称，格式化为完整时间字符串
                    o["airline_name"] = query.value("airline_name").toString();
                    o["departure_time"] = query.value("departure_time").toDateTime().toString("yyyy-MM-dd HH:mm:ss");
                    o["arrival_time"] = query.value("arrival_time").toDateTime().toString("yyyy-MM-dd HH:mm:ss");

                    o["total_price"] = query.value("total_price").toDouble();
                    o["order_status"] = query.value("order_status").toInt();
                    o["created_at"] = query.value("created_at").toDateTime().toString("yyyy-MM-dd HH:mm:ss");
                    list.append(o);
                }
            }

            QJsonObject resp;
            resp["status"] = true;
            resp["data"] = list;
            resp["meta"] = QJsonObject{{"page", page}, {"limit", limit}, {"total", total}};
            return QHttpServerResponse(resp);
        });

        // 2.2 强制取消订单
        server.route("/api/admin/orders/force_cancel", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int orderId = json.value("order_id").toInt();

            QSqlQuery query;
            query.prepare("UPDATE `Order` SET order_status = 2 WHERE order_id = ?"); // 2:已取消
            query.addBindValue(orderId);

            if (query.exec() && query.numRowsAffected() > 0) {
                return Utils::makeResponse(true, "订单已被管理员取消", QJsonObject{{"order_id", orderId}});
            }
            return Utils::makeResponse(false, "操作失败：订单不存在");
        });


        // =========================================================================
        //  模块三：用户管理 (User Management)
        // =========================================================================

        server.route("/api/admin/users/list", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int page = json.value("page").toInt(1);
            int limit = json.value("limit").toInt(50);
            int offset = (page - 1) * limit;

            QString where = " WHERE 1=1";
            if (!json.value("username").toString().isEmpty()) where += " AND username LIKE '%" + json["username"].toString() + "%'";
            if (!json.value("phone_number").toString().isEmpty()) where += " AND phone_number LIKE '%" + json["phone_number"].toString() + "%'";
            if (json.contains("is_active") && !json["is_active"].isNull()) where += " AND is_active = " + QString::number(json["is_active"].toInt());

            QSqlQuery cQ("SELECT COUNT(*) FROM User" + where);
            int total = 0; if (cQ.next()) total = cQ.value(0).toInt();

            QSqlQuery q("SELECT user_id, username, phone_number, role, is_active, mileage_points, created_at FROM User"
                        + where + " LIMIT " + QString::number(limit) + " OFFSET " + QString::number(offset));

            QJsonArray data;
            while(q.next()) {
                QJsonObject u;
                u["user_id"] = q.value("user_id").toInt();
                u["username"] = q.value("username").toString();
                u["phone_number"] = q.value("phone_number").toString();
                u["role"] = q.value("role").toInt();
                u["is_active"] = q.value("is_active").toInt();
                u["mileage_points"] = q.value("mileage_points").toInt();
                u["created_at"] = q.value("created_at").toDateTime().toString(Qt::ISODate);
                data.append(u);
            }

            QJsonObject resp; resp["status"] = true; resp["data"] = data;
            resp["meta"] = QJsonObject{{"page", page}, {"limit", limit}, {"total", total}};
            return QHttpServerResponse(resp);
        });

        server.route("/api/admin/users/toggle_status", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int uid = json.value("user_id").toInt();
            int active = json.value("is_active").toInt();

            QSqlQuery q; q.prepare("UPDATE User SET is_active = ? WHERE user_id = ?");
            q.addBindValue(active); q.addBindValue(uid);

            if (q.exec() && q.numRowsAffected() > 0) {
                return Utils::makeResponse(true, "用户状态更新成功", QJsonObject{{"user_id", uid}, {"is_active", active}});
            }
            return Utils::makeResponse(false, "更新失败：用户不存在或无权限");
        });
    }
};

#endif // ADMIN_HANDLER_H
