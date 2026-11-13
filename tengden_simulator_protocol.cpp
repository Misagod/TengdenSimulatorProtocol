#include <QDateTime>
#include <QJsonArray>
#include <QUuid>
#include <agent_control/launch_plan.hpp>
#include <agent_protocol/message_codec.hpp>
#include <core/response_factory.hpp>
#include <tengden_simulator_protocol.hpp>

namespace TengdenSimulator {

TengdenSimulatorProtocol::TengdenSimulatorProtocol(QObject* parent)
    : TengdenSimulatorProtocol(DataRelay::makeNullLogger(), parent)
{
}

TengdenSimulatorProtocol::TengdenSimulatorProtocol(DataRelay::LoggerPtr logger,
                                                   QObject* parent)
    : IForwardProtocol(std::move(logger), parent),
      m_resolver(),
      m_launchCoordinator(),
      m_stopCoordinator()
{
}

TengdenSimulatorProtocol::~TengdenSimulatorProtocol()
{
    m_resolver.cancel();
    m_launchCoordinator.reset();
    m_stopCoordinator.reset();
    m_statusReporter.stop();
}

bool TengdenSimulatorProtocol::configure(const QJsonObject& config,
                                         QString* error)
{
    if (!parsePluginConfig(config, &m_config, error))
        return false;
    m_resolver.configure(m_config);
    m_agents.configure(m_config.agentOfflineAfterMs,
                       m_config.agentHeartbeatIntervalMs);
    m_launchCoordinator.configure(m_config.agentAckTimeoutMs,
                                  m_config.agentRetryDelayMs,
                                  m_config.maxAgentFrameBytes);
    m_stopCoordinator.configure(m_config.agentAckTimeoutMs,
                                m_config.agentRetryDelayMs);
    return true;
}

bool TengdenSimulatorProtocol::activate(
    const DataRelay::ProtocolActivationContext& context,
    QString* error)
{
    QList<DataRelay::ChannelDescriptor> targets;
    QList<DataRelay::ChannelDescriptor> agents;
    QList<DataRelay::ChannelDescriptor> statusTargets;
    for (const auto& channel : context.availableChannels)
        if (channel.pluginId == QStringLiteral("builtin.udp")
            && channel.labels.value("role").toString()
                   == QStringLiteral("tengden-simulator"))
            targets.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.tcp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("launch-agent"))
            agents.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.tcp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("training-center-status"))
            statusTargets.append(channel);
    if (targets.size() != 1 || agents.size() != 1
        || statusTargets.size() != 1)
    {
        if (error)
            *error = QStringLiteral(
                         "Tengden Simulator Protocol requires exactly one UDP "
                         "role=tengden-simulator channel and one TCP "
                         "role=launch-agent channel and one TCP client "
                         "role=training-center-status channel in rule %1")
                         .arg(context.ruleId);
        return false;
    }
    m_udpTargetId = targets.constFirst().instanceId;
    m_agentTargetId = agents.constFirst().instanceId;
    m_statusTargetId = statusTargets.constFirst().instanceId;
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
    if (!m_pendingPublish)
        return;

    // Scenario resolution is the first asynchronous publication stage.
    if (result.error)
    {
        auto pending = std::move(*m_pendingPublish);
        m_pendingPublish.reset();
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

    LaunchPlan plan;
    QString detail;
    if (!buildLaunchPlan(m_pendingPublish->request.source,
                         m_config.aircraft,
                         &plan,
                         &detail))
    {
        auto pending = std::move(*m_pendingPublish);
        m_pendingPublish.reset();
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                422,
                                                detail)});
        return;
    }
    ControlRequest request = m_pendingPublish->request;
    EncodeResult encoded;
    if (!m_encoder.encode(request, &encoded))
    {
        auto pending = std::move(*m_pendingPublish);
        m_pendingPublish.reset();
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(
                pending.message,
                pending.completionHandle,
                501,
                encoded.error.isEmpty()
                    ? QStringLiteral(
                          "Tengden multicast protocol is not implemented")
                    : encoded.error)});
        return;
    }
    if (!m_launchCoordinator.hostsOnline(plan, m_agents, &detail))
    {
        auto pending = std::move(*m_pendingPublish);
        m_pendingPublish.reset();
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                503,
                                                detail)});
        return;
    }

    // Keep simulator output staged until every target Agent accepts its batch.
    const auto sourceScenario
        = m_pendingPublish->request.source.value("scenario").toObject();
    ActiveTraining active;
    active.trainId = m_pendingPublish->request.trainId;
    active.scenarioId = qint64(sourceScenario.value("id").toDouble());
    active.scenarioUrl = result.scenario->url;
    active.airplane = result.scenario->selectedAirplane;
    m_pendingPublish->encoded = std::move(encoded);
    m_pendingPublish->active = std::move(active);
    m_pendingPublish->launchPlan = plan;
    if (!m_launchCoordinator.start(
            plan,
            m_agents,
            [this](const QString& peer,
                   const AgentProtocol::Message& agentMessage) {
                emit outboundReady({agentOutput(peer, agentMessage)});
            },
            [this](LaunchCoordinationResult launchResult) {
                finishAgentLaunch(std::move(launchResult));
            },
            &detail))
    {
        auto pending = std::move(*m_pendingPublish);
        m_pendingPublish.reset();
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(
                pending.message,
                pending.completionHandle,
                detail.contains(QStringLiteral("maxAgentFrameBytes")) ? 422
                                                                      : 503,
                detail)});
        return;
    }
}

void TengdenSimulatorProtocol::finishAgentLaunch(
    LaunchCoordinationResult result)
{
    if (!m_pendingPublish)
        return;
    auto pending = std::move(*m_pendingPublish);
    m_pendingPublish.reset();
    if (!result.accepted)
    {
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                result.status,
                                                result.message)});
        return;
    }

    // Publication becomes active only after all Agent acknowledgements arrive.
    QString stateError;
    if (!m_training.commitPublish(pending.active, &stateError))
    {
        m_training.rollbackPublish();
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                409,
                                                stateError)});
        return;
    }
    m_activeAgentLaunches = std::move(result.launches);

    // Online status reporting begins only after the training is committed.
    m_statusReporter.start(
        pending.launchPlan,
        m_agents.softwareStatuses(),
        [this](qint64 hostId) { return m_agents.online(hostId) != nullptr; },
        [this](const QByteArray& payload) {
            emit outboundReady({statusOutput(payload)});
        });

    const auto outputs = encodedOutputs(pending.message,
                                        pending.completionHandle,
                                        pending.canRespond,
                                        pending.targetChannelId,
                                        pending.encoded,
                                        200,
                                        QStringLiteral("Accepted"));
    if (!outputs.isEmpty())
        emit outboundReady(outputs);
}

void TengdenSimulatorProtocol::finishAgentStop(StopCoordinationResult result)
{
    if (!m_pendingStop)
        return;
    auto pending = std::move(*m_pendingStop);
    m_pendingStop.reset();

    // A failed stop keeps the active training intact so state=5 can be retried.
    if (!result.accepted)
    {
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                result.status,
                                                result.message)});
        return;
    }

    // Clear the session only after every Agent confirms process termination.
    QString stateError;
    if (!m_training.completeEnd(pending.request.trainId, &stateError))
    {
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                409,
                                                stateError)});
        return;
    }
    m_activeAgentLaunches.clear();
    m_statusReporter.stop();
    const auto outputs = encodedOutputs(pending.message,
                                        pending.completionHandle,
                                        pending.canRespond,
                                        pending.targetChannelId,
                                        pending.encoded,
                                        200,
                                        QStringLiteral("Accepted"));
    if (!outputs.isEmpty())
        emit outboundReady(outputs);
}

DataRelay::ProtocolOutput TengdenSimulatorProtocol::agentOutput(
    const QString& peer,
    const AgentProtocol::Message& message) const
{
    DataRelay::MessageEnvelope envelope;
    envelope.kind = DataRelay::MessageKind::Event;
    envelope.payload
        = AgentProtocol::frame(AgentProtocol::encodeMessage(message));
    envelope.messageId = message.messageId;
    envelope.timestampUtc = QDateTime::currentDateTimeUtc();
    envelope.metadata = {{"peer", peer}};
    DataRelay::ProtocolOutput output;
    output.message = std::move(envelope);
    output.targetChannelId = m_agentTargetId;
    return output;
}

DataRelay::ProtocolOutput TengdenSimulatorProtocol::statusOutput(
    const QByteArray& payload) const
{
    DataRelay::MessageEnvelope envelope;
    envelope.kind = DataRelay::MessageKind::Event;
    envelope.payload = payload;
    envelope.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    envelope.timestampUtc = QDateTime::currentDateTimeUtc();
    DataRelay::ProtocolOutput output;
    output.message = std::move(envelope);
    output.targetChannelId = m_statusTargetId;
    return output;
}

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::processAgentBytes(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext&)
{
    const auto peer = message.metadata.value("sourcePeer").toString();
    if (peer.isEmpty())
        return {};
    auto iterator = m_agentDecoders.find(peer);
    if (iterator == m_agentDecoders.end())
        iterator = m_agentDecoders.insert(
            peer,
            AgentProtocol::FrameDecoder(m_config.maxAgentFrameBytes));
    QString error;
    const auto frames = iterator->append(message.payload, &error);
    if (iterator->failed())
    {
        DR_LOG_WARNING("plugin.tengden-simulator", "agent_frame_rejected")
            << "Rejected launch Agent frame" << DataRelay::field("peer", peer)
            << DataRelay::field("reason", error);
        iterator->reset();
        m_agents.removePeer(peer);
        return {};
    }
    QList<DataRelay::ProtocolOutput> outputs;
    for (const auto& bytes : frames)
    {
        AgentProtocol::Message agentMessage;
        if (!AgentProtocol::decodeMessage(bytes, &agentMessage, &error))
        {
            DR_LOG_WARNING("plugin.tengden-simulator", "agent_message_rejected")
                << "Rejected launch Agent message"
                << DataRelay::field("peer", peer)
                << DataRelay::field("reason", error);
            continue;
        }
        AgentProtocol::Message response;
        if (!m_agents.handle(peer, agentMessage, &response, &error))
        {
            DR_LOG_WARNING("plugin.tengden-simulator", "agent_session_rejected")
                << "Rejected launch Agent session message"
                << DataRelay::field("peer", peer)
                << DataRelay::field("reason", error);
            continue;
        }
        if (!response.type.isEmpty())
            outputs.append(agentOutput(peer, response));
        const auto* session = m_agents.byPeer(peer);
        if (agentMessage.type == QStringLiteral("hello") && session)
            m_statusReporter.clearHost(session->hostId);
        else if (agentMessage.type == QStringLiteral("software.status")
                 && session)
        {
            auto status = agentMessage.body;
            status.insert("hostId", double(session->hostId));
            m_statusReporter.update(status);
        }
        else if (agentMessage.type == QStringLiteral("heartbeat") && session)
            for (const auto& value : agentMessage.body.value("software").toArray())
            {
                auto status = value.toObject();
                status.insert("hostId", double(session->hostId));
                m_statusReporter.update(status);
            }
        if (agentMessage.type == QStringLiteral("software.status"))
            DR_LOG_INFO("plugin.tengden-simulator", "agent_software_status")
                << "Launch Agent software status"
                << DataRelay::field("peer", peer)
                << DataRelay::field(
                       "host_id",
                       agentMessage.body.value("hostId").toDouble())
                << DataRelay::field(
                       "software_id",
                       agentMessage.body.value("softwareId").toDouble())
                << DataRelay::field(
                       "state",
                       agentMessage.body.value("state").toString());
        m_launchCoordinator.handle(agentMessage);
        m_stopCoordinator.handle(agentMessage);
    }
    if (!outputs.isEmpty())
        emit outboundReady(outputs);
    return {};
}

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::process(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& context)
{
    if (context.source.instanceId == m_agentTargetId
        && context.source.pluginId == QStringLiteral("builtin.tcp"))
        return processAgentBytes(message, context);
    if (message.kind != DataRelay::MessageKind::Request
        && message.kind != DataRelay::MessageKind::Event)
        return {};
    if (!RequestParser::supportsTopic(message.topic))
        return {};

    const auto canRespond
        = message.kind == DataRelay::MessageKind::Request
          && context.requestHandle != DataRelay::InvalidRequestHandle;
    ControlRequest request;
    ParseError parseError;
    if (!m_parser.parse(message, &request, &parseError))
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                context.requestHandle,
                                parseError.code,
                                parseError.message)};
    }

    const auto* train = std::get_if<TrainControlRequest>(&request);
    if (m_pendingStop)
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                context.requestHandle,
                                409,
                                QStringLiteral(
                                    "Training software shutdown is in progress"))};
    }
    if (train && train->state == 1)
    {
        // Reserve the session before starting asynchronous scenario resolution.
        QString detail;
        if (!m_training.beginPublish(train->trainId, &detail))
        {
            if (!canRespond)
                return {};
            return {
                controlResponse(message, context.requestHandle, 409, detail)};
        }
        const auto target = allowedUdpTarget(context);
        if (target.isEmpty())
        {
            m_training.rollbackPublish();
            if (!canRespond)
                return {};
            return {controlResponse(
                message,
                context.requestHandle,
                500,
                QStringLiteral(
                    "Configured UDP target is not allowed by this route"))};
        }

        const auto url = QUrl(
            train->source.value("scenario").toObject().value("url").toString());
        auto resolveConfig = m_config;
        if (message.deadlineUtc.isValid())
        {
            const auto downloadBudget
                = QDateTime::currentDateTimeUtc().msecsTo(message.deadlineUtc)
                  - m_config.agentAckTimeoutMs - 500;
            if (downloadBudget < 1)
            {
                m_training.rollbackPublish();
                if (!canRespond)
                    return {};
                return {controlResponse(
                    message,
                    context.requestHandle,
                    504,
                    QStringLiteral("Request deadline leaves no time for Agent "
                                   "acknowledgement"))};
            }
            resolveConfig.downloadTimeoutMs
                = qMin(resolveConfig.downloadTimeoutMs, int(downloadBudget));
        }
        m_resolver.configure(resolveConfig);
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
            if (!canRespond)
                return {};
            return {
                controlResponse(message, context.requestHandle, 400, detail)};
        }
        return {};
    }

    QString stateError;
    if (!m_training.authorize(requestTrainId(request), &stateError))
    {
        if (!canRespond)
            return {};
        return {
            controlResponse(message, context.requestHandle, 409, stateError)};
    }

    EncodeResult encoded;
    if (!m_encoder.encode(request, &encoded))
    {
        if (!canRespond)
            return {};
        return {controlResponse(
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
    {
        if (!canRespond)
            return {};
        return {controlResponse(
            message,
            context.requestHandle,
            500,
            QStringLiteral(
                "Configured UDP target is not allowed by this route"))};
    }
    if (train && train->state == 5)
    {
        // Hold the final response until all recorded launch commands are stopped.
        m_pendingStop = PendingStop{*train,
                                    message,
                                    context.requestHandle,
                                    target,
                                    canRespond,
                                    std::move(encoded)};
        QString detail;
        if (!m_stopCoordinator.start(
                train->trainId,
                m_activeAgentLaunches,
                m_agents,
                [this](const QString& peer,
                       const AgentProtocol::Message& agentMessage) {
                    emit outboundReady({agentOutput(peer, agentMessage)});
                },
                [this](StopCoordinationResult stopResult) {
                    finishAgentStop(std::move(stopResult));
                },
                &detail))
        {
            m_pendingStop.reset();
            if (!canRespond)
                return {};
            return {
                controlResponse(message, context.requestHandle, 503, detail)};
        }
        return {};
    }
    return encodedOutputs(message,
                          context.requestHandle,
                          canRespond,
                          target,
                          encoded,
                          200,
                          QStringLiteral("Accepted"));
}

}  // namespace TengdenSimulator
