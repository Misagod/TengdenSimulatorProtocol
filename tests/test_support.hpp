#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <datarelay/types.hpp>

namespace TestSupport {

inline DataRelay::MessageEnvelope controlMessage(
    const QString& topic,
    const QJsonObject& body,
    DataRelay::MessageKind kind = DataRelay::MessageKind::Request)
{
    DataRelay::MessageEnvelope message;
    message.kind = kind;
    message.messageId = QStringLiteral("request-1");
    message.correlationId = QStringLiteral("correlation-1");
    message.topic = topic;
    message.payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return message;
}

inline DataRelay::MessageEnvelope httpRequest(
    const QString& topic,
    const QJsonObject& body,
    const QString& method = "POST",
    const QString& contentType = "application/json; charset=utf-8")
{
    auto message = controlMessage(topic, body);
    message.metadata = {{"http.method", method},
                        {"http.path", topic},
                        {"http.headers",
                         QJsonArray{QJsonObject{{"name", "Content-Type"},
                                                {"value", contentType}}}}};
    return message;
}

inline DataRelay::ChannelDescriptor channel(const QString& id,
                                            const QString& pluginId,
                                            const QString& role = {})
{
    DataRelay::ChannelDescriptor channel;
    channel.instanceId = id;
    channel.pluginId = pluginId;
    if (!role.isEmpty())
        channel.labels.insert("role", role);
    return channel;
}

inline DataRelay::RouteContext routeContext(
    const QString& sourcePluginId = QStringLiteral("builtin.http"),
    DataRelay::RequestHandle requestHandle = 42)
{
    DataRelay::RouteContext context;
    context.source = channel("source-1", sourcePluginId);
    context.allowedTargets.append(
        channel("udp-1", "builtin.udp", "tengden-simulator"));
    context.requestHandle = requestHandle;
    return context;
}

inline DataRelay::ProtocolActivationContext activationContext()
{
    DataRelay::ProtocolActivationContext context;
    context.sessionId = "session-1";
    context.ruleId = "rule-1";
    context.availableChannels.append(channel("http-1", "builtin.http"));
    context.availableChannels.append(
        channel("udp-1", "builtin.udp", "tengden-simulator"));
    return context;
}

inline QJsonObject validWeather()
{
    return {{"guid", 101},
            {"trainId", 123},
            {"cloud", 1},
            {"fog", 0},
            {"rain", 0},
            {"snow", 0},
            {"points",
             QJsonArray{QJsonObject{{"lon", 118.5}, {"lat", 24.8}},
                        QJsonObject{{"lon", 118.8}, {"lat", 24.9}},
                        QJsonObject{{"lon", 118.7}, {"lat", 24.7}}}}};
}

inline QJsonObject validEmi()
{
    return {{"guid", 201},
            {"trainId", 123},
            {"side", 1},
            {"type", 1},
            {"emiBand", 1},
            {"lon", 118.6},
            {"lat", 24.85}};
}

inline QJsonObject validVirtualTroops()
{
    return {{"seqs", 301},
            {"trainId", 123},
            {"type", 16},
            {"side", 1},
            {"name", "Force A"},
            {"entityId", QJsonValue::Null},
            {"points", QJsonArray{QJsonObject{{"lon", 118.5}, {"lat", 24.8}}}}};
}

inline QJsonObject validEmergency()
{
    return {{"guid", 5001},
            {"trainId", 123},
            {"airplaneId", 1001},
            {"name", "Engine failure"},
            {"code", "ENG_FAIL"},
            {"state", 1}};
}

inline QJsonObject validPublish()
{
    const QJsonObject software{
        {"id", 4001},
        {"name", "Flight control"},
        {"path", "C:/app/control.exe"},
        {"paras", "-p 8080"},
        {"reportFlag", "1"},
        {"statusFeatures",
         QJsonObject{{"len", 16},
                     {"sourceAddr", "239.1.1.1"},
                     {"sourcePort", 9000},
                     {"criterion",
                      QJsonArray{QJsonObject{{"index", 0}, {"value", 170}}}}}}};
    const QJsonObject host{{"id", 3001},
                           {"name", "Host"},
                           {"ipv4Addr", "192.0.2.10"},
                           {"proxyPort", 8081},
                           {"soft", QJsonArray{software}}};
    const QJsonObject seat{
        {"id", 2001},
        {"name", "Pilot seat"},
        {"hosts", QJsonArray{host}},
        {"user", QJsonArray{QJsonObject{{"id", 5001}, {"name", "Operator"}}}}};
    const QJsonObject engineSeat{{"id", 2100},
                                 {"name", "Engine seat"},
                                 {"hosts", QJsonArray{host}},
                                 {"user", QJsonArray{}}};
    const QJsonObject plane{{"planeId", 1001},
                            {"typeCode", "10"},
                            {"planeCode", "01"},
                            {"name", "Aircraft A"},
                            {"seats", QJsonArray{seat}}};
    return {{"trainId", 123},
            {"state", 1},
            {"speed", 1},
            {"subject",
             QJsonObject{{"id", 1},
                         {"name", "Subject"},
                         {"type", 1},
                         {"code", "SUB-1"}}},
            {"scenario",
             QJsonObject{{"id", 10},
                         {"name", "Scenario"},
                         {"url", "/scenario.zip"}}},
            {"engineSeat", engineSeat},
            {"planes", QJsonArray{plane}}};
}

}  // namespace TestSupport
