#ifndef USER_HANDLER_H
#define USER_HANDLER_H

#include <QHttpServer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QJsonArray>
#include <QSqlQuery>
#include <QDateTime>
#include "utils.h"

class UserHandler {
public:
    static void registerRoutes(QHttpServer &server) {

        // ==========================================
        //  1. 个人中心 (Profile)
        // ==========================================

        // 1.1 获取个人信息
        server.route("/api/users/profile", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int userId = json.value("user_id").toInt();

            QSqlQuery query;
            // 匹配字段：phone_number, mileage_points, email, gender, birthday, created_at
            query.prepare("SELECT user_id, username, phone_number, mileage_points, email, gender, birthday, created_at FROM User WHERE user_id = ?");
            query.addBindValue(userId);

            if (query.exec() && query.next()) {
                QJsonObject data;
                data["user_id"] = query.value("user_id").toInt();
                data["username"] = query.value("username").toString();
                data["phone_number"] = query.value("phone_number").toString();
                data["mileage_points"] = query.value("mileage_points").toInt();
                data["email"] = query.value("email").toString();
                data["gender"] = query.value("gender").toString();
                data["birthday"] = query.value("birthday").toString();
                data["created_at"] = query.value("created_at").toDateTime().toString("yyyy-MM-ddTHH:mm:ss");
                return Utils::makeResponse(true, "获取成功", data);
            }
            return Utils::makeResponse(false, "用户不存在");
        });

        // 1.2 更新个人信息
        server.route("/api/users/profile/update", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int userId = json.value("user_id").toInt();

            QStringList updates;
            QVariantList args;

            // 动态构建更新语句，处理 null 或 string 逻辑
            if (json.contains("username") && !json.value("username").isNull()) { updates << "username = ?"; args << json.value("username").toString(); }
            if (json.contains("phone_number") && !json.value("phone_number").isNull()) { updates << "phone_number = ?"; args << json.value("phone_number").toString(); }
            if (json.contains("email")) { updates << "email = ?"; args << json.value("email").toString(); }
            if (json.contains("gender")) { updates << "gender = ?"; args << json.value("gender").toString(); }
            if (json.contains("birthday")) { updates << "birthday = ?"; args << json.value("birthday").toString(); }

            if (updates.isEmpty()) return Utils::makeResponse(false, "无内容更新");

            QSqlQuery query;
            query.prepare("UPDATE User SET " + updates.join(", ") + " WHERE user_id = ?");
            for(auto &arg : args) query.addBindValue(arg);
            query.addBindValue(userId);

            if (query.exec()) return Utils::makeResponse(true, "个人信息保存成功", QJsonObject{{"user_id", userId}});
            return Utils::makeResponse(false, "保存失败: " + query.lastError().text());
        });


        // ==========================================
        //  2. 常用乘客管理 (Frequent Passenger)
        // ==========================================

        // 2.1 添加常用乘客
        server.route("/api/passengers/frequent/add", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QSqlQuery query;
            // 增加手机号(phone)和类型(type)的支持
            query.prepare("INSERT INTO FrequentPassenger (user_id, name, id_card_number, phone, type) VALUES (?, ?, ?, ?, ?)");
            query.addBindValue(json.value("user_id").toInt());
            query.addBindValue(json.value("name").toString());
            query.addBindValue(json.value("id_card_number").toString());
            query.addBindValue(json.value("phone").toString()); // 对应前端“手机号码”
            query.addBindValue(json.value("type").toString());  // 对应前端“类型”

            if (query.exec()) {
                QJsonObject data = json;
                data["frequent_passenger_id"] = query.lastInsertId().toInt();
                return Utils::makeResponse(true, "常用乘客添加成功", data, QHttpServerResponse::StatusCode::Created);
            }
            return Utils::makeResponse(false, "添加失败");
        });

        // 2.2 获取列表
        server.route("/api/passengers/frequent/list", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            int userId = QJsonDocument::fromJson(request.body()).object().value("user_id").toInt();
            QSqlQuery query;
            query.prepare("SELECT * FROM FrequentPassenger WHERE user_id = ?");
            query.addBindValue(userId);

            QJsonArray list;
            if (query.exec()) {
                while (query.next()) {
                    QJsonObject p;
                    p["frequent_passenger_id"] = query.value("frequent_passenger_id").toInt();
                    p["user_id"] = query.value("user_id").toInt();
                    p["name"] = query.value("name").toString();
                    p["phone"] = query.value("phone").toString();
                    p["type"] = query.value("type").toString();
                    p["id_card_number"] = query.value("id_card_number").toString();
                    list.append(p);
                }
            }
            return Utils::makeResponse(true, "获取成功", list);
        });

        // 2.3 删除常用乘客 (按信息匹配删除)
        server.route("/api/passengers/frequent/delete", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QSqlQuery query;
            query.prepare("DELETE FROM FrequentPassenger WHERE user_id = ? AND name = ? AND id_card_number = ?");
            query.addBindValue(json.value("user_id").toInt());
            query.addBindValue(json.value("name").toString());
            query.addBindValue(json.value("id_card_number").toString());

            if (query.exec() && query.numRowsAffected() > 0) return Utils::makeResponse(true, "删除成功");
            return Utils::makeResponse(false, "删除失败：未找到该乘客信息");
        });


        // ==========================================
        //  3. 安全设置 (Security & Password)
        // ==========================================

        // 3.1 获取密保问题
        server.route("/api/users/security/question", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            int userId = QJsonDocument::fromJson(request.body()).object().value("user_id").toInt();
            QSqlQuery query;
            query.prepare("SELECT security_question FROM User WHERE user_id = ?");
            query.addBindValue(userId);

            if (query.exec() && query.next()) {
                QString q = query.value(0).toString();
                return Utils::makeResponse(true, "获取成功", QJsonObject{{"question", q.isEmpty() ? "未设置密保问题" : q}});
            }
            return Utils::makeResponse(false, "用户不存在");
        });

        // 3.2 核对密保答案
        server.route("/api/users/security/verify", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int userId = json.value("user_id").toInt();
            QString answerHash = Utils::hashPassword(json.value("answer").toString());

            QSqlQuery query;
            query.prepare("SELECT 1 FROM User WHERE user_id = ? AND security_answer_hash = ?");
            query.addBindValue(userId);
            query.addBindValue(answerHash);

            if (query.exec() && query.next()) return Utils::makeResponse(true, "校验成功");
            return Utils::makeResponse(false, "密保答案错误");
        });

        // 3.3 修改密码 (含旧密码校验)
        server.route("/api/users/security/password", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            int userId = json.value("user_id").toInt();
            QString oldHash = Utils::hashPassword(json.value("old_password").toString());
            QString newHash = Utils::hashPassword(json.value("new_password").toString());

            // 1. 验证旧密码
            QSqlQuery check;
            check.prepare("SELECT 1 FROM User WHERE user_id = ? AND password_hash = ?");
            check.addBindValue(userId);
            check.addBindValue(oldHash);
            if (!check.exec() || !check.next()) return Utils::makeResponse(false, "原密码不正确");

            // 2. 更新新密码
            QSqlQuery update;
            update.prepare("UPDATE User SET password_hash = ? WHERE user_id = ?");
            update.addBindValue(newHash);
            update.addBindValue(userId);

            if (update.exec()) return Utils::makeResponse(true, "修改成功");
            return Utils::makeResponse(false, "修改失败");
        });
    }
};

#endif
