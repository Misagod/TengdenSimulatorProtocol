#pragma once

#include <zlib.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <datarelay/types.hpp>

namespace TestSupport {

inline QJsonObject validConfig()
{
    return {{"downloadTimeoutMs", 2000},
            {"maxScenarioArchiveBytes", 1024 * 1024},
            {"maxScenarioXmlBytes", 256 * 1024}};
}

inline void append16(QByteArray* bytes, quint16 value)
{
    bytes->append(char(value & 0xff));
    bytes->append(char((value >> 8) & 0xff));
}

inline void append32(QByteArray* bytes, quint32 value)
{
    append16(bytes, quint16(value & 0xffff));
    append16(bytes, quint16(value >> 16));
}

inline QByteArray storedZip(const QList<QPair<QByteArray, QByteArray>>& entries)
{
    struct Central
    {
        QByteArray name;
        QByteArray data;
        quint32 crc = 0;
        quint32 offset = 0;
    };
    QList<Central> central;
    QByteArray out;
    for (const auto& pair : entries)
    {
        Central item{pair.first,
                     pair.second,
                     quint32(crc32(0,
                                   reinterpret_cast<const Bytef*>(
                                       pair.second.constData()),
                                   uInt(pair.second.size()))),
                     quint32(out.size())};
        append32(&out, 0x04034b50);
        append16(&out, 20);
        append16(&out, 0);
        append16(&out, 0);
        append16(&out, 0);
        append16(&out, 0);
        append32(&out, item.crc);
        append32(&out, quint32(item.data.size()));
        append32(&out, quint32(item.data.size()));
        append16(&out, quint16(item.name.size()));
        append16(&out, 0);
        out += item.name;
        out += item.data;
        central.append(item);
    }
    const auto directoryOffset = quint32(out.size());
    for (const auto& item : central)
    {
        append32(&out, 0x02014b50);
        append16(&out, 20);
        append16(&out, 20);
        append16(&out, 0);
        append16(&out, 0);
        append16(&out, 0);
        append16(&out, 0);
        append32(&out, item.crc);
        append32(&out, quint32(item.data.size()));
        append32(&out, quint32(item.data.size()));
        append16(&out, quint16(item.name.size()));
        append16(&out, 0);
        append16(&out, 0);
        append16(&out, 0);
        append16(&out, 0);
        append32(&out, 0);
        append32(&out, item.offset);
        out += item.name;
    }
    const auto directorySize = quint32(out.size()) - directoryOffset;
    append32(&out, 0x06054b50);
    append16(&out, 0);
    append16(&out, 0);
    append16(&out, quint16(central.size()));
    append16(&out, quint16(central.size()));
    append32(&out, directorySize);
    append32(&out, directoryOffset);
    append16(&out, 0);
    return out;
}

inline QByteArray scenarioXml(const QByteArray& airplanes)
{
    return QByteArray("<?xml version=\"1.0\"?><scenario><enitys>") + airplanes
           + "</enitys></scenario>";
}

inline QByteArray airplaneXml(const QByteArray& type = "0X7696",
                              const QByteArray& plane = "0X1",
                              const QByteArray& name = "uav1")
{
    return QByteArray("<airplane><typeCode>") + type
           + "</typeCode><name>" + name + "</name><planeCode>" + plane
           + "</planeCode><position><longitude>119</longitude></position></airplane>";
}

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
    context.allowedTargets.append(
        channel("engine-1", "builtin.udp", "simulation-engine"));
    context.allowedTargets.append(
        channel("environment-1", "builtin.udp", "environment-control"));
    context.allowedTargets.append(
        channel("agent-1", "builtin.tcp", "launch-agent"));
    context.allowedTargets.append(
        channel("status-1", "builtin.tcp", "training-center-status"));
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
    context.availableChannels.append(
        channel("engine-1", "builtin.udp", "simulation-engine"));
    context.availableChannels.append(
        channel("environment-1", "builtin.udp", "environment-control"));
    context.availableChannels.append(
        channel("agent-1", "builtin.tcp", "launch-agent"));
    context.availableChannels.append(
        channel("status-1", "builtin.tcp", "training-center-status"));
    context.availableChannels.append(
        channel("telemetry-1", "builtin.udp", "tengden-telemetry"));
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
    auto engineSoftware = software;
    engineSoftware.insert("id", 4100);
    engineSoftware.insert("name", "Engine control");
    engineSoftware.insert("path", "C:/app/engine.exe");
    const QJsonObject engineHost{{"id", 3001},
                                 {"name", "Host"},
                                 {"ipv4Addr", "192.0.2.10"},
                                 {"proxyPort", 8081},
                                 {"soft", QJsonArray{engineSoftware}}};
    const QJsonObject seat{
        {"id", 2001},
        {"name", "Pilot seat"},
        {"hosts", QJsonArray{host}},
        {"user", QJsonArray{QJsonObject{{"id", 5001}, {"name", "Operator"}}}}};
    const QJsonObject engineSeat{{"id", 2100},
                                 {"name", "Engine seat"},
                                 {"hosts", QJsonArray{engineHost}},
                                 {"user", QJsonArray{}}};
    const QJsonObject plane{{"planeId", 1001},
                            {"typeCode", "7696"},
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
                         {"url", "http://127.0.0.1/scenario.zip"}}},
            {"engineSeat", engineSeat},
            {"planes", QJsonArray{plane}}};
}

}  // namespace TestSupport
