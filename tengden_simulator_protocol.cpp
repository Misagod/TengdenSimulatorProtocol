#include <QDateTime>
#include <QUuid>
#include <core/response_factory.hpp>
#include <tengden_simulator_protocol.hpp>

namespace TengdenSimulator {

TengdenSimulatorProtocol::TengdenSimulatorProtocol(QObject* parent)
    : TengdenSimulatorProtocol(DataRelay::makeNullLogger(), parent)
{
}

TengdenSimulatorProtocol::TengdenSimulatorProtocol(DataRelay::LoggerPtr logger,
                                                   QObject* parent)
    : IForwardProtocol(std::move(logger), parent)
{
}

bool TengdenSimulatorProtocol::configure(const QJsonObject&, QString*)
{
    return true;
}

bool TengdenSimulatorProtocol::activate(
    const DataRelay::ProtocolActivationContext& context,
    QString* error)
{
    QList<DataRelay::ChannelDescriptor> targets;
    for (const auto& channel : context.availableChannels)
        if (channel.pluginId == QStringLiteral("builtin.udp")
            && channel.labels.value("role").toString()
                   == QStringLiteral("tengden-simulator"))
            targets.append(channel);

    if (targets.size() != 1)
    {
        if (error)
            *error = QStringLiteral(
                         "Tengden Simulator Protocol requires exactly one UDP "
                         "channel with role=tengden-simulator in rule %1")
                         .arg(context.ruleId);
        DR_LOG_ERROR("plugin.tengden-simulator", "activation_rejected")
            << "Expected exactly one Tengden simulator UDP channel"
            << DataRelay::field("rule_id", context.ruleId)
            << DataRelay::field("target_count", targets.size());
        return false;
    }

    m_udpTargetId = targets.constFirst().instanceId;
    DR_LOG_INFO("plugin.tengden-simulator", "activated")
        << "Tengden Simulator protocol activated"
        << DataRelay::field("rule_id", context.ruleId)
        << DataRelay::field("udp_channel_id", m_udpTargetId);
    return true;
}

QString TengdenSimulatorProtocol::allowedUdpTarget(
    const DataRelay::RouteContext& context) const
{
    for (const auto& channel : context.allowedTargets)
        if (channel.instanceId == m_udpTargetId
            && channel.pluginId == QStringLiteral("builtin.udp")
            && channel.labels.value("role").toString()
                   == QStringLiteral("tengden-simulator"))
            return channel.instanceId;
    return {};
}

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::process(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& context)
{
    if (context.source.pluginId != QStringLiteral("builtin.http")
        || message.kind != DataRelay::MessageKind::Request)
    {
        DR_LOG_WARNING("plugin.tengden-simulator", "message_ignored")
            << "Ignored a message that is not an HTTP request"
            << DataRelay::field("source_plugin", context.source.pluginId);
        return {};
    }

    ControlRequest request;
    ParseError parseError;
    if (!m_parser.parse(message, &request, &parseError))
    {
        DR_LOG_WARNING("plugin.tengden-simulator", "request_rejected")
            << "Rejected training control request"
            << DataRelay::field("endpoint",
                                message.metadata.value("http.path").toString())
            << DataRelay::field("http_status", parseError.httpStatus)
            << DataRelay::field("reason", parseError.message);
        return {httpResponse(message,
                             context.requestHandle,
                             parseError.httpStatus,
                             parseError.message,
                             parseError.includeAllowPost)};
    }

    DR_LOG_INFO("plugin.tengden-simulator", "request_validated")
        << "Validated training control request"
        << DataRelay::field("endpoint",
                            message.metadata.value("http.path").toString())
        << DataRelay::field("train_id", requestTrainId(request))
        << DataRelay::field("control_type", requestTypeName(request));

    EncodeResult encoded;
    if (!m_encoder.encode(request, &encoded))
    {
        DR_LOG_WARNING("plugin.tengden-simulator", "encoding_unavailable")
            << "Tengden multicast encoding is not available"
            << DataRelay::field("train_id", requestTrainId(request))
            << DataRelay::field("control_type", requestTypeName(request));
        return {httpResponse(
            message,
            context.requestHandle,
            501,
            encoded.error.isEmpty()
                ? QStringLiteral(
                      "Tengden multicast protocol is not implemented")
                : encoded.error)};
    }

    const auto target = allowedUdpTarget(context);
    if (target.isEmpty())
        return {httpResponse(
            message,
            context.requestHandle,
            500,
            QStringLiteral(
                "Configured UDP target is not allowed by this route"))};

    QList<DataRelay::ProtocolOutput> outputs;
    outputs.reserve(encoded.datagrams.size() + 1);
    for (const auto& datagram : encoded.datagrams)
    {
        DataRelay::MessageEnvelope outbound;
        outbound.kind = DataRelay::MessageKind::Event;
        outbound.payload = datagram;
        outbound.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        outbound.timestampUtc = QDateTime::currentDateTimeUtc();
        DataRelay::ProtocolOutput output;
        output.message = std::move(outbound);
        output.targetChannelId = target;
        outputs.append(std::move(output));
    }
    outputs.append(httpResponse(message,
                                context.requestHandle,
                                200,
                                QStringLiteral("Accepted")));
    return outputs;
}

}  // namespace TengdenSimulator
