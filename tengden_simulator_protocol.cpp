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
    : IForwardProtocol(std::move(logger), parent), m_resolver(this)
{
}

TengdenSimulatorProtocol::~TengdenSimulatorProtocol()
{
    m_resolver.cancel();
}

bool TengdenSimulatorProtocol::configure(const QJsonObject& config,
                                         QString* error)
{
    if (!parsePluginConfig(config, &m_config, error)) return false;
    m_resolver.configure(m_config);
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
        return false;
    }
    m_udpTargetId = targets.constFirst().instanceId;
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

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::encodedOutputs(
    const DataRelay::MessageEnvelope& message,
    DataRelay::RequestHandle completionHandle,
    bool canRespond,
    const QString& target,
    const EncodeResult& encoded,
    int responseStatus,
    const QString& responseMessage) const
{
    QList<DataRelay::ProtocolOutput> outputs;
    outputs.reserve(encoded.datagrams.size() + (canRespond ? 1 : 0));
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
    if (canRespond)
        outputs.append(controlResponse(message,
                                       completionHandle,
                                       responseStatus,
                                       responseMessage));
    return outputs;
}

void TengdenSimulatorProtocol::finishPublish(ScenarioResolveResult result)
{
    if (!m_pendingPublish) return;
    auto pending = std::move(*m_pendingPublish);
    m_pendingPublish.reset();
    if (result.error)
    {
        m_training.rollbackPublish();
        DR_LOG_WARNING("plugin.tengden-simulator", "scenario_rejected")
            << "Rejected training scenario"
            << DataRelay::field("train_id", pending.request.trainId)
            << DataRelay::field("status", result.error->status)
            << DataRelay::field("reason", result.error->message);
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                result.error->status,
                                                result.error->message)});
        return;
    }

    ControlRequest request = pending.request;
    EncodeResult encoded;
    if (!m_encoder.encode(request, &encoded))
    {
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(
                pending.message,
                pending.completionHandle,
                501,
                encoded.error.isEmpty()
                    ? QStringLiteral("Tengden multicast protocol is not implemented")
                    : encoded.error)});
        return;
    }

    const auto sourceScenario = pending.request.source.value("scenario").toObject();
    ActiveTraining active;
    active.trainId = pending.request.trainId;
    active.scenarioId = qint64(sourceScenario.value("id").toDouble());
    active.scenarioUrl = result.scenario->url;
    active.airplane = result.scenario->selectedAirplane;
    QString stateError;
    if (!m_training.commitPublish(active, &stateError))
    {
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                409,
                                                stateError)});
        return;
    }

    const auto outputs = encodedOutputs(pending.message,
                                        pending.completionHandle,
                                        pending.canRespond,
                                        pending.targetChannelId,
                                        encoded,
                                        200,
                                        QStringLiteral("Accepted"));
    if (!outputs.isEmpty()) emit outboundReady(outputs);
}

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::process(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& context)
{
    if (message.kind != DataRelay::MessageKind::Request
        && message.kind != DataRelay::MessageKind::Event)
        return {};
    if (!RequestParser::supportsTopic(message.topic)) return {};

    const auto canRespond
        = message.kind == DataRelay::MessageKind::Request
          && context.requestHandle != DataRelay::InvalidRequestHandle;
    ControlRequest request;
    ParseError parseError;
    if (!m_parser.parse(message, &request, &parseError))
    {
        if (!canRespond) return {};
        return {controlResponse(message,
                                context.requestHandle,
                                parseError.code,
                                parseError.message)};
    }

    const auto* train = std::get_if<TrainControlRequest>(&request);
    if (train && train->state == 1)
    {
        QString detail;
        if (!m_training.beginPublish(train->trainId, &detail))
        {
            if (!canRespond) return {};
            return {controlResponse(message, context.requestHandle, 409, detail)};
        }
        const auto target = allowedUdpTarget(context);
        if (target.isEmpty())
        {
            m_training.rollbackPublish();
            if (!canRespond) return {};
            return {controlResponse(
                message,
                context.requestHandle,
                500,
                QStringLiteral("Configured UDP target is not allowed by this route"))};
        }

        const auto url = QUrl(train->source.value("scenario")
                                  .toObject()
                                  .value("url")
                                  .toString());
        m_pendingPublish = PendingPublish{*train,
                                          message,
                                          context.requestHandle,
                                          target,
                                          canRespond};
        if (!m_resolver.resolve(
                url,
                [this](ScenarioResolveResult result) {
                    finishPublish(std::move(result));
                },
                &detail))
        {
            m_pendingPublish.reset();
            m_training.rollbackPublish();
            if (!canRespond) return {};
            return {controlResponse(message, context.requestHandle, 400, detail)};
        }
        return {};
    }

    QString stateError;
    if (!m_training.authorize(requestTrainId(request), &stateError))
    {
        if (!canRespond) return {};
        return {controlResponse(message,
                                context.requestHandle,
                                409,
                                stateError)};
    }

    EncodeResult encoded;
    if (!m_encoder.encode(request, &encoded))
    {
        if (!canRespond) return {};
        return {controlResponse(
            message,
            context.requestHandle,
            501,
            encoded.error.isEmpty()
                ? QStringLiteral("Tengden multicast protocol is not implemented")
                : encoded.error)};
    }
    const auto target = allowedUdpTarget(context);
    if (target.isEmpty())
    {
        if (!canRespond) return {};
        return {controlResponse(
            message,
            context.requestHandle,
            500,
            QStringLiteral("Configured UDP target is not allowed by this route"))};
    }
    if (train && train->state == 5)
        m_training.completeEnd(train->trainId, nullptr);
    return encodedOutputs(message,
                          context.requestHandle,
                          canRespond,
                          target,
                          encoded,
                          200,
                          QStringLiteral("Accepted"));
}

}  // namespace TengdenSimulator
