#ifndef AUTH_HANDLER_H
#define AUTH_HANDLER_H

#include <QHttpServer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QDateTime>
#include "utils.h"
#include <QRandomGenerator>

class AuthHandler {
public:
    static void registerRoutes(QHttpServer &server) {

        // ==========================================
        //   用户注册
        // ==========================================
        server.route("/api/register", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();

            // 获取参数
            QString username = json["username"].toString().trimmed();
            QString rawPassword = json["password"].toString();
            QString secQ = json["security_question"].toString();
            QString secA = json["security_answer"].toString();
            QString phone = json["phone_number"].toString().trimmed();

            if (username.isEmpty() || rawPassword.isEmpty()) {
                return Utils::makeResponse(false, "用户名和密码不能为空");
            }

            // 自动生成手机号防止数据库报错
            if (phone.isEmpty()) {
                quint32 randPart = QRandomGenerator::global()->bounded(100000000, 999999999);
                phone = "138" + QString::number(randPart);
            }

            // 密码哈希
            QString pwdHash = Utils::hashPassword(rawPassword);
            QString ansHash = Utils::hashPassword(secA);

            QSqlQuery query;
            // 默认 role=0 (普通用户)
            query.prepare("INSERT INTO User (username, password_hash, phone_number, security_question, security_answer_hash, role, created_at) "
                          "VALUES (?, ?, ?, ?, ?, 0, NOW())");

            query.addBindValue(username);
            query.addBindValue(pwdHash);
            query.addBindValue(phone);
            query.addBindValue(secQ);
            query.addBindValue(ansHash);

            if (query.exec()) {
                return Utils::makeResponse(true, "注册成功");
            } else {
                // 【适配前端】处理重复注册错误，返回 field 字段
                QString err = query.lastError().text();
                if (err.contains("Duplicate")) {
                    if (err.contains("phone")) {
                        // 告诉前端：是 phone 输入框错了
                        return Utils::makeResponse(false, "该手机号已被注册", QJsonObject{{"field", "phone"}});
                    } else {
                        // 告诉前端：是 username 输入框错了
                        return Utils::makeResponse(false, "用户名已存在", QJsonObject{{"field", "username"}});
                    }
                }
                return Utils::makeResponse(false, "注册失败: " + err);
            }
        });

        // ==========================================
        //  2. 登录验证
        // ==========================================
        server.route("/api/login", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QString username = json["username"].toString().trimmed();
            QString password = json["password"].toString();
            int requestRole = json["role"].toInt(); // 前端传来的: 0=用户登录, 1=管理员登录

            // 1. 查询用户
            QSqlQuery query;
            query.prepare("SELECT user_id, username, password_hash, role, is_active FROM User WHERE username = ?");
            query.addBindValue(username);

            if (!query.exec() || !query.next()) {
                // 用户不存在 -> field: username
                return Utils::makeResponse(false, "用户不存在", QJsonObject{{"field", "username"}});
            }

            // 2. 验证密码
            QString dbHash = query.value("password_hash").toString();
            if (dbHash != Utils::hashPassword(password)) {
                // 密码错误 -> field: password
                return Utils::makeResponse(false, "密码错误", QJsonObject{{"field", "password"}});
            }

            // 3. 验证账号状态
            if (query.value("is_active").toInt() == 0) {
                return Utils::makeResponse(false, "账号已被禁用，请联系管理员");
            }

            // 4. 验证角色
            int dbRole = query.value("role").toInt(); // 数据库里的真实角色

            // 情况A: 前端选管理员(1)，但实际是普通用户(0) -> 报错
            if (requestRole == 1 && dbRole != 1) {
                return Utils::makeResponse(false, "您不是管理员账号，请切换角色登录", QJsonObject{{"field", "role"}});
            }

            // 情况B: 前端选普通用户(0)，但实际是管理员(1) -> 报错
            if (requestRole == 0 && dbRole == 1) {
                // 这里的 field 设为 "role"，前端 loginwindow.cpp 就会自动显示在 lblError_Role 上
                return Utils::makeResponse(false, "管理员账号请选择管理员登录", QJsonObject{{"field", "role"}});
            }

            // 登录成功
            QJsonObject data;
            data["user_id"] = query.value("user_id").toInt();
            data["username"] = query.value("username").toString();
            data["role"] = dbRole;
            return Utils::makeResponse(true, "登录成功", data);
        });

        // ==========================================
        //  3. 获取密保问题
        // ==========================================
        server.route("/api/get_question", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QString username = json["username"].toString().trimmed();

            QSqlQuery query;
            query.prepare("SELECT security_question FROM User WHERE username = ?");
            query.addBindValue(username);

            if (query.exec() && query.next()) {
                QString q = query.value("security_question").toString();
                if(q.isEmpty()) q = "未设置密保问题";
                QJsonObject data;
                data["question"] = q;
                return Utils::makeResponse(true, "获取成功", data);
            }
            return Utils::makeResponse(false, "用户不存在");
        });

        // ==========================================
        //  4. 重置密码
        // ==========================================
        server.route("/api/reset_password", QHttpServerRequest::Method::Post, [](const QHttpServerRequest &request) {
            QJsonObject json = QJsonDocument::fromJson(request.body()).object();
            QString username = json["username"].toString();
            QString answer = json["answer"].toString();
            QString newPwd = json["new_password"].toString();

            QString ansHash = Utils::hashPassword(answer);

            QSqlQuery query;
            query.prepare("SELECT user_id FROM User WHERE username = ? AND security_answer_hash = ?");
            query.addBindValue(username);
            query.addBindValue(ansHash);

            if (query.exec() && query.next()) {
                QString newPwdHash = Utils::hashPassword(newPwd);
                QSqlQuery updateQuery;
                updateQuery.prepare("UPDATE User SET password_hash = ? WHERE username = ?");
                updateQuery.addBindValue(newPwdHash);
                updateQuery.addBindValue(username);

                if (updateQuery.exec()) {
                    return Utils::makeResponse(true, "密码重置成功");
                }
            }
            return Utils::makeResponse(false, "密保答案错误");
        });
    }
};

#endif // AUTH_HANDLER_H
