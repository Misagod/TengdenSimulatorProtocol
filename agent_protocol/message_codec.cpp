#include <QJsonDocument>
#include <QJsonParseError>
#include <QUuid>
#include <agent_protocol/message_codec.hpp>

namespace TengdenSimulator::AgentProtocol {
namespace {

bool fail(QString* error, const QString& detail)
{
    if (error)
        *error = detail;
    return false;
}

QDateTime utcDate(const QJsonObject& object, const QString& key)
{
    const auto value = object.value(key);
    if (!value.isString())
        return {};
    return QDateTime::fromString(value.toString(), Qt::ISODateWithMs).toUTC();
}

}  // namespace

QByteArray encodeMessage(const Message& message)
{
    QJsonObject object{
        {"protocol", ProtocolName},
        {"version", ProtocolVersion},
        {"type", message.type},
        {"messageId", message.messageId},
        {"sentAtUtc", message.sentAtUtc.toUTC().toString(Qt::ISODateWithMs)},
        {"body", message.body}};
    if (!message.correlationId.isEmpty())
        object.insert("correlationId", message.correlationId);
    if (!message.sessionId.isEmpty())
        object.insert("sessionId", message.sessionId);
    if (message.expiresAtUtc.isValid())
        object.insert("expiresAtUtc",
                      message.expiresAtUtc.toUTC().toString(Qt::ISODateWithMs));
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

bool decodeMessage(const QByteArray& json, Message* message, QString* error)
{
    if (!message)
        return fail(error, QStringLiteral("Missing output message"));
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return fail(
            error,
            QStringLiteral("Malformed JSON: %1").arg(parseError.errorString()));
    const auto object = document.object();
    if (object.value("protocol").toString()
        != QString::fromLatin1(ProtocolName))
        return fail(error, QStringLiteral("Unknown protocol"));
    if (object.value("version").toInt(-1) != ProtocolVersion)
        return fail(error, QStringLiteral("Unsupported protocol version"));

    Message parsed;
    parsed.type = object.value("type").toString();
    parsed.messageId = object.value("messageId").toString();
    parsed.correlationId = object.value("correlationId").toString();
    parsed.sessionId = object.value("sessionId").toString();
    parsed.sentAtUtc = utcDate(object, QStringLiteral("sentAtUtc"));
    parsed.expiresAtUtc = utcDate(object, QStringLiteral("expiresAtUtc"));
    parsed.body = object.value("body").toObject();
    if (!isKnownType(parsed.type))
        return fail(error, QStringLiteral("Unknown message type"));
    if (QUuid(parsed.messageId).isNull() || !parsed.sentAtUtc.isValid()
        || !object.value("body").isObject())
        return fail(error, QStringLiteral("Missing or invalid envelope field"));
    if (parsed.type != QStringLiteral("hello") && parsed.sessionId.isEmpty())
        return fail(error,
                    QStringLiteral("sessionId is required after handshake"));
    if (isCommandType(parsed.type) && !parsed.expiresAtUtc.isValid())
        return fail(error, QStringLiteral("Command expiry is required"));
    *message = std::move(parsed);
    return true;
}

Message makeMessage(const QString& type, const QJsonObject& body)
{
    Message message;
    message.type = type;
    message.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    message.sentAtUtc = QDateTime::currentDateTimeUtc();
    message.body = body;
    return message;
}

}  // namespace TengdenSimulator::AgentProtocol
