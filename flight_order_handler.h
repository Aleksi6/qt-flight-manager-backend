#ifndef FLIGHT_ORDER_HANDLER_H
#define FLIGHT_ORDER_HANDLER_H

#include <QHttpServer>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include "utils.h"
#include <QDateTime>
#include <QDate>



class FlightOrderHandler {
public:
    static void registerRoutes(QHttpServer &server) {
        // 1.5 查询航班列表 (完全修正版：基于你的 SQL 验证结果)
        // 1.5 查询航班列表 (调试增强版：显示错误信息)
        server.route("/api/admin/flights/list", QHttpServerRequest::Method::Post,
                     [](const QHttpServerRequest &request) {


                         // 0) 解析 JSON（必须检查 parse error）
                         QJsonParseError pe;
                         QJsonDocument doc = QJsonDocument::fromJson(request.body(), &pe);
                         if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
                             QJsonObject err;
                             err["parse_error"] = pe.errorString();
                             err["raw_body"] = QString::fromUtf8(request.body());
                             return Utils::makeResponse(false, "请求体不是合法 JSON", err);
                         }
                         QJsonObject json = doc.object();

                         // 1) 检查数据库连接
                         if (!QSqlDatabase::database().isOpen()) {
                             return Utils::makeResponse(false, "数据库未连接");
                         }

                         // 2) 取参数
                         QString origin = json.value("origin").toString().trimmed();
                         QString destination = json.value("destination").toString().trimmed();
                         QString dateRaw = json.value("date").toString().trimmed();   // ✅ 这里叫 dateRaw，下面就不会报错

                         int page = json.value("page").toInt(1);
                         int limit = json.value("limit").toInt(50);
                         if (page < 1) page = 1;
                         if (limit < 1) limit = 50;
                         int offset = (page - 1) * limit;

                         // 3) 基础 SQL（JOIN 维表）
                         QString sqlBase =
                             "FROM Flight f "
                             "LEFT JOIN Airline al ON f.airline_id = al.airline_id "
                             "LEFT JOIN Airport ap1 ON f.origin_airport_id = ap1.airport_id "
                             "LEFT JOIN Airport ap2 ON f.destination_airport_id = ap2.airport_id "
                             "LEFT JOIN Aircraft ac ON f.aircraft_id = ac.aircraft_id "
                             "WHERE 1=1 ";

                         QVariantList whereArgs;

                         // 4) origin 条件（城市/机场名/IATA）
                         if (!origin.isEmpty() && origin != "不限") {
                             sqlBase += " AND (ap1.city_name LIKE ? OR ap1.airport_name LIKE ? OR ap1.iata_code LIKE ?)";
                             QString p = "%" + origin + "%";
                             whereArgs << p << p << p;
                         }

                         // 5) destination 条件（城市/机场名/IATA）✅补齐 iata_code
                         if (!destination.isEmpty() && destination != "不限") {
                             sqlBase += " AND (ap2.city_name LIKE ? OR ap2.airport_name LIKE ? OR ap2.iata_code LIKE ?)";
                             QString p = "%" + destination + "%";
                             whereArgs << p << p << p;
                         }

                         // 6) date 条件：用“当天区间”而不是 DATE()
                         // 兼容前端传：2025-12-27 / 2025-12-27T00:00:00 / 2025-12-27 00:00:00
                         QDate qdate;
                         if (!dateRaw.isEmpty()) {
                             QString dateOnly = dateRaw.left(10);
                             qdate = QDate::fromString(dateOnly, "yyyy-MM-dd");
                             if (qdate.isValid()) {
                                 QDateTime startDT(qdate, QTime(0,0,0));
                                 QDateTime endDT(qdate.addDays(1), QTime(0,0,0));
                                 sqlBase += " AND f.departure_time >= ? AND f.departure_time < ? ";
                                 whereArgs << startDT << endDT;
                             }
                         }

                         // 7) 先查总数
                         QSqlQuery countQuery;
                         QString countSql = "SELECT COUNT(*) " + sqlBase;
                         countQuery.prepare(countSql);
                         for (const auto &arg : whereArgs) countQuery.addBindValue(arg);

                         int total = 0;
                         if (!countQuery.exec()) {
                             QJsonObject errObj;
                             errObj["sql_error"] = countQuery.lastError().text();
                             errObj["executed_sql"] = countSql;
                             // 回显参数，判断到底传了啥
                             errObj["echo_origin"] = origin;
                             errObj["echo_destination"] = destination;
                             errObj["echo_date"] = dateRaw;
                             return Utils::makeResponse(false, "查询总数失败", errObj);
                         }
                         if (countQuery.next()) total = countQuery.value(0).toInt();

                         // 8) 查列表（分页）
                         QString listSql =
                             "SELECT f.*, "
                             "al.airline_name, "
                             "ap1.city_name AS dep_city, ap1.airport_name AS dep_airport, ap1.iata_code AS dep_iata, "
                             "ap2.city_name AS arr_city, ap2.airport_name AS arr_airport, ap2.iata_code AS arr_iata, "
                             "ac.model_name "
                             + sqlBase +
                             " ORDER BY f.departure_time ASC LIMIT ? OFFSET ?";

                         QSqlQuery query;
                         query.prepare(listSql);

                         QVariantList listArgs = whereArgs;
                         listArgs << limit << offset;
                         for (const auto &arg : listArgs) query.addBindValue(arg);

                         QJsonArray dataList;
                         if (!query.exec()) {
                             QJsonObject errObj;
                             errObj["sql_error"] = query.lastError().text();
                             errObj["executed_sql"] = listSql;
                             errObj["echo_origin"] = origin;
                             errObj["echo_destination"] = destination;
                             errObj["echo_date"] = dateRaw;
                             return Utils::makeResponse(false, "查询列表失败", errObj);
                         }

                         while (query.next()) {
                             QJsonObject f;
                             f["flight_id"] = query.value("flight_id").toInt();
                             f["flight_number"] = query.value("flight_number").toString();
                             f["price"] = query.value("price").toDouble();
                             f["remaining_seats"] = query.value("remaining_seats").toInt();

                             f["airline_name"] = query.value("airline_name").toString();

                             f["dep_city"] = query.value("dep_city").toString();
                             f["dep_airport"] = query.value("dep_airport").toString();
                             f["dep_iata"] = query.value("dep_iata").toString();

                             f["arr_city"] = query.value("arr_city").toString();
                             f["arr_airport"] = query.value("arr_airport").toString();
                             f["arr_iata"] = query.value("arr_iata").toString();

                             f["aircraft_model"] = query.value("model_name").toString();

                             // 时间输出：按你现有格式
                             f["departure_time"] = query.value("departure_time").toDateTime().toString("yyyy-MM-dd HH:mm:ss");
                             f["arrival_time"] = query.value("arrival_time").toDateTime().toString("yyyy-MM-dd HH:mm:ss");

                             dataList.append(f);
                         }

                         // 9) 返回
                         QJsonObject response;
                         response["status"] = true;
                         response["data"] = dataList;

                         QJsonObject echo;
                         echo["origin"] = origin;
                         echo["destination"] = destination;
                         echo["date_raw"] = dateRaw;
                         echo["date_only"] = dateRaw.left(10);
                         echo["qdate_valid"] = qdate.isValid();
                         echo["page"] = page;
                         echo["limit"] = limit;
                         response["echo"] = echo;

                         // db信息（关键：判断是不是连错库）
                         QSqlQuery dbg;
                         dbg.exec("SELECT DATABASE()");
                         if (dbg.next()) response["db_name"] = dbg.value(0).toString();

                         QSqlQuery dbg2;
                         dbg2.exec("SELECT COUNT(*) FROM Flight");
                         if (dbg2.next()) response["flight_count"] = dbg2.value(0).toInt();

                         // 把最终 SQL 和绑定参数也回显出来（调试期用）
                         response["debug_list_sql"] = listSql;
                         QJsonArray argArr;
                         for (const auto &a : listArgs) argArr.append(QJsonValue::fromVariant(a));
                         response["debug_bind_args"] = argArr;

                         // 没数据时给提示
                         if (dataList.isEmpty()) {
                             response["debug_message"] = "无数据：可能是连错库/Flight无数据/筛选条件不匹配(城市名/日期)";
                         }

                         response["meta"] = QJsonObject{
                             {"page", page},
                             {"limit", limit},
                             {"total", total}
                         };

                         return QHttpServerResponse(response);



                         return QHttpServerResponse(response);
                     });


        // ==========================================
        // 2. 简易航班搜索 (主页用：仅起点终点)
        // ==========================================
        server.route("/api/flights/quick_search", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int originId = json.value("origin_airport_id").toInt();
            int destId = json.value("destination_airport_id").toInt();

            QSqlQuery query;
            query.prepare("SELECT * FROM flight WHERE origin_airport_id = ? AND destination_airport_id = ? AND departure_time > NOW() ORDER BY departure_time ASC");
            query.addBindValue(originId);
            query.addBindValue(destId);

            QJsonArray list;
            if(query.exec()){
                qDebug() << "[/api/admin/flights/list] query exec failed:"
                         << query.lastError().text()
                         << " sql=" << query.lastQuery();
                while(query.next()){
                    QJsonObject f;
                    f["flight_id"] = query.value("flight_id").toInt();
                    f["flight_number"] = query.value("flight_number").toString();
                    f["departure_time"] = query.value("departure_time").toDateTime().toString("yyyy-MM-dd HH:mm");
                    f["price"] = query.value("price").toDouble();
                    list.append(f);
                }
            }
            return Utils::makeResponse(true, "获取成功", list);
        });

        // ==========================================
        // 3. 复杂订单创建 (含乘客、服务、积分、常用联系人)
        // ==========================================
        server.route("/api/orders/create", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QSqlDatabase db = QSqlDatabase::database();
            db.transaction();

            // A. 校验库存
            int flightId = json.value("flight_id").toInt();
            QJsonArray passengers = json.value("passengers").toArray();
            int pCount = passengers.size();

            QSqlQuery checkQuery;
            checkQuery.prepare("SELECT remaining_seats FROM Flight WHERE flight_id = ? FOR UPDATE");
            checkQuery.addBindValue(flightId);
            if (!checkQuery.exec() || !checkQuery.next() || checkQuery.value(0).toInt() < pCount) {
                db.rollback();
                return Utils::makeResponse(false, "创建失败：剩余座位不足或航班不存在", QJsonValue::Null, QHttpServerResponse::StatusCode::BadRequest);
            }

            // B. 插入订单主表
            QSqlQuery qOrder;
            qOrder.prepare("INSERT INTO `Order` (user_id, flight_id, order_status, total_price, points_used, points_earned, created_at, expires_at) "
                           "VALUES (?, ?, ?, ?, ?, ?, NOW(), ?)");
            qOrder.addBindValue(json.value("user_id").toInt());
            qOrder.addBindValue(flightId);
            qOrder.addBindValue(json.value("order_status").toInt(0));
            qOrder.addBindValue(json.value("total_price").toDouble());
            qOrder.addBindValue(json.value("points_used").toInt());
            qOrder.addBindValue(json.value("points_earned").toInt());
            qOrder.addBindValue(json.value("expires_at").toString().replace("T", " "));

            if (!qOrder.exec()) { db.rollback(); return Utils::makeResponse(false, "订单创建失败"); }
            int orderId = qOrder.lastInsertId().toInt();

            // C. 插入乘客并处理常用联系人
            QJsonArray resPassengers;
            for (int i = 0; i < passengers.size(); ++i) {
                QJsonObject pObj = passengers[i].toObject();
                QSqlQuery qP;
                qP.prepare("INSERT INTO Passenger (order_id, passenger_name, id_card_number, seat_number) VALUES (?, ?, ?, ?)");
                qP.addBindValue(orderId);
                qP.addBindValue(pObj.value("passenger_name").toString());
                qP.addBindValue(pObj.value("id_card_number").toString());
                qP.addBindValue(pObj.value("seat_number").toString());

                if (!qP.exec()) { db.rollback(); return Utils::makeResponse(false, "乘客登记失败"); }

                pObj["passenger_id"] = qP.lastInsertId().toInt();
                resPassengers.append(pObj);

                // 若勾选保存为常用旅客
                if (json.value("save_as_frequent").toBool()) {
                    QSqlQuery qF;
                    qF.prepare("INSERT IGNORE INTO FrequentPassenger (user_id, name, id_card_number) VALUES (?, ?, ?)");
                    qF.addBindValue(json.value("user_id").toInt());
                    qF.addBindValue(pObj.value("passenger_name").toString());
                    qF.addBindValue(pObj.value("id_card_number").toString());
                    qF.exec();
                }
            }

            // D. 插入增值服务
            QJsonArray resServices;
            QJsonArray services = json.value("order_services").toArray();
            for (int i = 0; i < services.size(); ++i) {
                QJsonObject sObj = services[i].toObject();
                QSqlQuery qS;
                qS.prepare("INSERT INTO OrderService (order_id, service_name, price) VALUES (?, ?, ?)");
                qS.addBindValue(orderId);
                qS.addBindValue(sObj.value("service_name").toString());
                qS.addBindValue(sObj.value("price").toDouble());
                qS.exec();
                sObj["order_service_id"] = qS.lastInsertId().toInt();
                resServices.append(sObj);
            }

            // E. 扣减库存
            QSqlQuery qUpdate;
            qUpdate.prepare("UPDATE Flight SET remaining_seats = remaining_seats - ? WHERE flight_id = ?");
            qUpdate.addBindValue(pCount);
            qUpdate.addBindValue(flightId);
            qUpdate.exec();

            db.commit();

            // 构造完整响应数据
            QJsonObject resData = json;
            resData["order_id"] = orderId;
            resData["created_at"] = QDateTime::currentDateTime().toString("yyyy-MM-ddTHH:mm:ss");
            resData["passengers"] = resPassengers;
            resData["order_services"] = resServices;

            return Utils::makeResponse(true, "订单创建成功", resData, QHttpServerResponse::StatusCode::Created);
        });

        // ==========================================
        // 4. 获取订单乘客
        // ==========================================
        server.route("/api/orders/passengers", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            int orderId = QJsonDocument::fromJson(request.body()).object().value("order_id").toInt();
            QSqlQuery query;
            query.prepare("SELECT * FROM Passenger WHERE order_id = ?");
            query.addBindValue(orderId);

            QJsonArray list;
            if (query.exec()) {
                while (query.next()) {
                    QJsonObject p;
                    p["passenger_id"] = query.value("passenger_id").toInt();
                    p["order_id"] = query.value("order_id").toInt();
                    p["passenger_name"] = query.value("passenger_name").toString();
                    p["id_card_number"] = query.value("id_card_number").toString();
                    p["seat_number"] = query.value("seat_number").toString();
                    list.append(p);
                }
            }
            return Utils::makeResponse(true, "获取成功", list);
        });

        // ==========================================
        // 5. 详细订单查询 (适配前端卡片显示：含航班、机场、乘客信息)
        // ==========================================
        server.route("/api/orders/search", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QString username = json.value("username").toString();
            QString statusStr = json.value("status").toString(); // "待支付", "已支付", "已取消"

            // 1. 状态码映射
            int statusInt = -1;
            if (statusStr == "待支付") statusInt = 0;
            else if (statusStr == "已支付" || statusStr == "已完成") statusInt = 1;
            else if (statusStr == "已取消") statusInt = 2;

            // 2. 构建 SQL (多表联查)
            // 关联逻辑: Order -> Flight -> Airline/Airport
            //          Order -> User
            //          Order -> Passenger (子查询取第一个乘客用于展示)
            QString sql = R"(
                SELECT
                    o.order_id, o.total_price, o.order_status, o.created_at,
                    f.flight_number, f.departure_time, f.arrival_time,
                    al.airline_name,
                    ap_dep.airport_name AS dep_airport,
                    ap_arr.airport_name AS arr_airport,
                    (SELECT passenger_name FROM Passenger WHERE order_id = o.order_id LIMIT 1) AS first_passenger_name
                FROM `Order` o
                JOIN User u ON o.user_id = u.user_id
                JOIN Flight f ON o.flight_id = f.flight_id
                LEFT JOIN Airline al ON f.airline_id = al.airline_id
                LEFT JOIN Airport ap_dep ON f.origin_airport_id = ap_dep.airport_id
                LEFT JOIN Airport ap_arr ON f.destination_airport_id = ap_arr.airport_id
                WHERE 1=1
            )";

            QVariantList args;

            // 3. 动态添加过滤条件
            if (!username.isEmpty()) {
                sql += " AND u.username = ?";
                args << username;
            }
            if (statusInt != -1) {
                sql += " AND o.order_status = ?";
                args << statusInt;
            }

            // 按时间倒序排列（最新的订单在上面）
            sql += " ORDER BY o.created_at DESC";

            QSqlQuery query;
            query.prepare(sql);
            for (const auto &arg : args) query.addBindValue(arg);

            QJsonArray list;
            if (query.exec()) {
                while (query.next()) {
                    QJsonObject o;

                    // --- 基础信息 ---
                    int orderId = query.value("order_id").toInt();
                    o["order_id"] = orderId;

                    // --- 修改：修复了 arg 编译错误 ---
                    QDateTime createdAt = query.value("created_at").toDateTime();
                    o["display_order_no"] = QString("ORD%1%2")
                                                .arg(createdAt.toString("yyyyMMdd"))  // 字符串参数，不带进制
                                                .arg(orderId, 3, 10, QChar('0'));     // 整数参数，带宽度3、10进制、0填充

                    o["total_price"] = query.value("total_price").toDouble();

                    // --- 状态文本转换 ---
                    int status = query.value("order_status").toInt();
                    o["order_status"] = status;
                    if(status == 0) o["status_text"] = "待支付";
                    else if(status == 1) o["status_text"] = "已支付";
                    else if(status == 2) o["status_text"] = "已取消";

                    // --- 航班信息 ---
                    QDateTime depTime = query.value("departure_time").toDateTime();
                    QDateTime arrTime = query.value("arrival_time").toDateTime();

                    o["airline_name"] = query.value("airline_name").toString();
                    o["flight_number"] = query.value("flight_number").toString();
                    o["dep_time_str"] = depTime.toString("HH:mm");
                    o["arr_time_str"] = arrTime.toString("HH:mm");
                    o["dep_airport"] = query.value("dep_airport").toString();
                    o["arr_airport"] = query.value("arr_airport").toString();

                    // --- 计算时长 (2h30m) ---
                    qint64 secs = depTime.secsTo(arrTime);
                    int hours = secs / 3600;
                    int mins = (secs % 3600) / 60;
                    o["duration"] = QString("%1h%2m").arg(hours).arg(mins);

                    // --- 乘客信息 ---
                    o["passenger_name"] = query.value("first_passenger_name").toString();

                    list.append(o);
                }
            }
            return Utils::makeResponse(true, "搜索成功", list);
        });
    }
};

#endif
