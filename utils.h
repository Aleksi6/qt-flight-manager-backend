#ifndef UTILS_H
#define UTILS_H

#include <QHttpServerResponse>
#include <QJsonObject>
#include <QJsonDocument>
#include <QCryptographicHash>
#include <QString>

namespace Utils {

inline QHttpServerResponse makeResponse(bool status, const QString& message, const QJsonValue& data = QJsonValue::Null, QHttpServerResponse::StatusCode code = QHttpServerResponse::StatusCode::Ok) {
    QJsonObject json;
    json["status"] = status;
    json["message"] = message;
    if (!data.isNull()) {
        json["data"] = data;
    }
    return QHttpServerResponse(json, code);
}


inline QString hashPassword(const QString& rawPassword) {
    return QString(QCryptographicHash::hash(rawPassword.toUtf8(), QCryptographicHash::Sha256).toHex());
}
}

#endif // UTILS_H
