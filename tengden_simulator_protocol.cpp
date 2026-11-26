#include <QDateTime>
#include <QJsonArray>
#include <QSet>
#include <QTimer>
#include <QUuid>
#include <agent_control/launch_plan.hpp>
#include <agent_protocol/message_codec.hpp>
#include <aircraft/ckt0/ckt0_message_encoder.hpp>
#include <core/control_status.hpp>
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
    const auto registered
        = m_encoders.registerEncoder(std::make_unique<Ckt0MessageEncoder>());
    Q_ASSERT(registered);
    Q_UNUSED(registered);
}

TengdenSimulatorProtocol::~TengdenSimulatorProtocol()
{
    m_statusReporter.stop();
    const auto contexts = m_contexts.values();
    m_contexts.clear();
    for (auto* item : contexts)
    {
        item->shutdown();
        delete item;
    }
}

bool TengdenSimulatorProtocol::configure(const QJsonObject& config,
                                         QString* error)
{
    if (!parsePluginConfig(config, &m_config, error))
        return false;
    m_training.configure(m_config.maxConcurrentTrainings);
    m_agents.configure(m_config.agentOfflineAfterMs,
                       m_config.agentHeartbeatIntervalMs);
    m_statusReporter.configure(
        3000,
        [this](qint64 hostId) {
            return m_agents.online(hostId) != nullptr;
        },
        [this](const QByteArray& payload) {
            emit outboundReady({statusOutput(payload)});
        });
    return true;
}

bool TengdenSimulatorProtocol::activate(
    const DataRelay::ProtocolActivationContext& activation,
    QString* error)
{
    QList<DataRelay::ChannelDescriptor> targets;
    QList<DataRelay::ChannelDescriptor> engineTargets;
    QList<DataRelay::ChannelDescriptor> environmentTargets;
    QList<DataRelay::ChannelDescriptor> agents;
    QList<DataRelay::ChannelDescriptor> statusTargets;
    QList<DataRelay::ChannelDescriptor> telemetrySources;
    for (const auto& channel : activation.availableChannels)
        if (channel.pluginId == QStringLiteral("builtin.udp")
            && channel.labels.value("role").toString()
                   == QStringLiteral("tengden-simulator"))
            targets.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.udp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("simulation-engine"))
            engineTargets.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.udp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("environment-control"))
            environmentTargets.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.tcp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("launch-agent"))
            agents.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.tcp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("training-center-status"))
            statusTargets.append(channel);
        else if (channel.pluginId == QStringLiteral("builtin.udp")
                 && channel.labels.value("role").toString()
                        == QStringLiteral("tengden-telemetry"))
            telemetrySources.append(channel);
    if (targets.size() != 1 || engineTargets.size() != 1
        || environmentTargets.size() != 1
        || agents.size() != 1 || statusTargets.size() != 1
        || telemetrySources.size() != 1)
    {
        if (error)
            *error = QStringLiteral(
                         "Tengden Simulator Protocol requires exactly one UDP "
                         "role=tengden-simulator channel, one UDP "
                         "role=simulation-engine channel, one UDP "
                         "role=environment-control channel and one TCP "
                         "role=launch-agent channel and one TCP client "
                         "role=training-center-status channel and one UDP "
                         "role=tengden-telemetry channel in rule %1")
                         .arg(activation.ruleId);
        return false;
    }
    m_udpTargetId = targets.constFirst().instanceId;
    m_engineTargetId = engineTargets.constFirst().instanceId;
    m_environmentTargetId = environmentTargets.constFirst().instanceId;
    m_agentTargetId = agents.constFirst().instanceId;
    m_statusTargetId = statusTargets.constFirst().instanceId;
    m_telemetryTargetId = telemetrySources.constFirst().instanceId;
    return true;
}

QString TengdenSimulatorProtocol::allowedEngineTarget(
    const DataRelay::RouteContext& route) const
{
    for (const auto& channel : route.allowedTargets)
        if (channel.instanceId == m_engineTargetId
            && channel.pluginId == QStringLiteral("builtin.udp")
            && channel.labels.value("role").toString()
                   == QStringLiteral("simulation-engine"))
            return channel.instanceId;
    return {};
}

QString TengdenSimulatorProtocol::allowedEnvironmentTarget(
    const DataRelay::RouteContext& route) const
{
    for (const auto& channel : route.allowedTargets)
        if (channel.instanceId == m_environmentTargetId
            && channel.pluginId == QStringLiteral("builtin.udp")
            && channel.labels.value("role").toString()
                   == QStringLiteral("environment-control"))
            return channel.instanceId;
    return {};
}

QString TengdenSimulatorProtocol::allowedUdpTarget(
    const DataRelay::RouteContext& route) const
{
    for (const auto& channel : route.allowedTargets)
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
    const EncodeResult& encoded,
    int responseStatus,
    const QString& responseMessage,
    TrainingContext* delayedContext)
{
    QList<DataRelay::ProtocolOutput> outputs;
    outputs.reserve(encoded.datagrams.size() + (canRespond ? 1 : 0));
    for (const auto& datagram : encoded.datagrams)
    {
        if (datagram.delayMs <= 0)
        {
            outputs.append(encodedDatagramOutput(datagram));
            continue;
        }
        Q_ASSERT(delayedContext);
        if (!delayedContext)
            continue;
        QTimer::singleShot(
            datagram.delayMs,
            delayedContext,
            [this, datagram] {
                emit outboundReady({encodedDatagramOutput(datagram)});
            });
    }
    if (canRespond)
        outputs.append(controlResponse(message,
                                       completionHandle,
                                       responseStatus,
                                       responseMessage));
    return outputs;
}

DataRelay::ProtocolOutput TengdenSimulatorProtocol::encodedDatagramOutput(
    const EncodedDatagram& datagram) const
{
    DataRelay::MessageEnvelope outbound;
    outbound.kind = DataRelay::MessageKind::Event;
    outbound.payload = datagram.payload;
    outbound.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    outbound.timestampUtc = QDateTime::currentDateTimeUtc();
    outbound.metadata
        = {{"trainId", double(datagram.trainId)},
           {"planeId", double(datagram.planeId)},
           {"typeCode", normalizedHexCode(datagram.aircraft.typeCode)},
           {"planeCode", normalizedHexCode(datagram.aircraft.planeCode)}};
    DataRelay::ProtocolOutput output;
    output.message = std::move(outbound);
    output.targetChannelId = datagram.targetChannelId;
    return output;
}

DataRelay::ProtocolOutput TengdenSimulatorProtocol::engineDatagramOutput(
    qint64 trainId,
    const QByteArray& payload,
    const QString& target) const
{
    DataRelay::MessageEnvelope outbound;
    outbound.kind = DataRelay::MessageKind::Event;
    outbound.payload = payload;
    outbound.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    outbound.timestampUtc = QDateTime::currentDateTimeUtc();
    outbound.metadata = {{"trainId", double(trainId)},
                         {"messageType", "engine-initialization"}};
    DataRelay::ProtocolOutput output;
    output.message = std::move(outbound);
    output.targetChannelId = target;
    return output;
}

TrainingContext* TengdenSimulatorProtocol::context(qint64 trainId) const
{
    return m_contexts.value(trainId, nullptr);
}

void TengdenSimulatorProtocol::removeContext(qint64 trainId)
{
    auto* item = m_contexts.take(trainId);
    if (!item)
        return;
    item->shutdown();
    item->deleteLater();
}

void TengdenSimulatorProtocol::failPublish(qint64 trainId,
                                           int status,
                                           const QString& message)
{
    auto* item = context(trainId);
    if (!item || !item->pendingPublish)
        return;
    auto pending = std::move(*item->pendingPublish);
    item->pendingPublish.reset();
    m_training.rollbackPublish(trainId);
    removeContext(trainId);
    if (pending.canRespond)
        emit outboundReady({controlResponse(pending.message,
                                            pending.completionHandle,
                                            status,
                                            message)});
}

void TengdenSimulatorProtocol::finishPublish(qint64 trainId,
                                             ScenarioResolveResult result)
{
    auto* item = context(trainId);
    if (!item || !item->pendingPublish)
        return;
    if (result.error)
    {
        DR_LOG_WARNING("plugin.tengden-simulator", "scenario_rejected")
            << "Rejected training scenario"
            << DataRelay::field("train_id", trainId)
            << DataRelay::field("status", result.error->status)
            << DataRelay::field("reason", result.error->message);
        failPublish(trainId, result.error->status, result.error->message);
        return;
    }

    TrainingAircraftCatalog catalog;
    QString detail;
    if (!buildTrainingAircraftCatalog(item->pendingPublish->request,
                                      result.scenario->airplanes,
                                      &catalog,
                                      &detail))
    {
        failPublish(trainId, ControlStatus::UnprocessableContent, detail);
        return;
    }
    LaunchPlan plan;
    if (!buildLaunchPlan(item->pendingPublish->request, &plan, &detail))
    {
        failPublish(trainId, ControlStatus::UnprocessableContent, detail);
        return;
    }
    if (!item->launchCoordinator.hostsOnline(plan, m_agents, &detail))
    {
        failPublish(trainId, ControlStatus::ServiceUnavailable, detail);
        return;
    }

    const auto sourceScenario
        = item->pendingPublish->request.source.value("scenario").toObject();
    ActiveTraining active;
    active.trainId = trainId;
    active.scenarioId = qint64(sourceScenario.value("id").toDouble());
    active.scenarioUrl = result.scenario->url;
    active.aircraft = std::move(catalog);
    item->pendingPublish->active = std::move(active);
    item->pendingPublish->launchPlan = plan;
    if (!item->launchCoordinator.start(
            plan,
            m_agents,
            [this](const QString& peer,
                   const AgentProtocol::Message& agentMessage) {
                emit outboundReady({agentOutput(peer, agentMessage)});
            },
            [this, trainId](LaunchCoordinationResult launchResult) {
                finishAgentLaunch(trainId, std::move(launchResult));
            },
            &detail))
        failPublish(trainId,
                    detail.contains(QStringLiteral("maxAgentFrameBytes"))
                        ? ControlStatus::UnprocessableContent
                        : ControlStatus::ServiceUnavailable,
                    detail);
}

void TengdenSimulatorProtocol::finishAgentLaunch(
    qint64 trainId,
    LaunchCoordinationResult result)
{
    auto* item = context(trainId);
    if (!item || !item->pendingPublish)
        return;
    if (!result.accepted)
    {
        failPublish(trainId, result.status, result.message);
        return;
    }

    auto pending = std::move(*item->pendingPublish);
    item->pendingPublish.reset();
    QString stateError;
    if (!m_training.commitPublish(trainId, pending.active, &stateError))
    {
        m_training.rollbackPublish(trainId);
        removeContext(trainId);
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                ControlStatus::Conflict,
                                                stateError)});
        return;
    }
    item->snapshots.apply(
        m_encoders.initialSnapshots(pending.active.aircraft.all()));
    item->activeAgentLaunches = std::move(result.launches);
    item->launchPlan = pending.launchPlan;
    QHash<qint64, QString> launchCommandIdsByHost;
    for (const auto& launch : item->activeAgentLaunches)
        launchCommandIdsByHost.insert(launch.hostId, launch.launchCommandId);
    m_statusReporter.addTraining(pending.launchPlan,
                                 launchCommandIdsByHost,
                                 m_agents.softwareStatuses());
    const EncodeResult noDatagrams;
    const auto outputs = encodedOutputs(pending.message,
                                        pending.completionHandle,
                                        pending.canRespond,
                                        noDatagrams,
                                        ControlStatus::Ok,
                                        QStringLiteral("Accepted"),
                                        item);
    if (!outputs.isEmpty())
        emit outboundReady(outputs);
}

void TengdenSimulatorProtocol::finishAgentStop(qint64 trainId,
                                               StopCoordinationResult result)
{
    auto* item = context(trainId);
    if (!item || !item->pendingStop)
        return;
    auto pending = std::move(*item->pendingStop);
    item->pendingStop.reset();
    if (!result.accepted)
    {
        QString ignored;
        m_training.restoreActive(trainId, &ignored);
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                result.status,
                                                result.message)});
        return;
    }

    QString stateError;
    if (!m_training.completeEnd(trainId, &stateError))
    {
        QString ignored;
        m_training.restoreActive(trainId, &ignored);
        if (pending.canRespond)
            emit outboundReady({controlResponse(pending.message,
                                                pending.completionHandle,
                                                ControlStatus::Conflict,
                                                stateError)});
        return;
    }
    m_statusReporter.removeTraining(trainId);
    const EncodeResult noDatagrams;
    const auto outputs = encodedOutputs(pending.message,
                                        pending.completionHandle,
                                        pending.canRespond,
                                        noDatagrams,
                                        ControlStatus::Ok,
                                        QStringLiteral("Accepted"),
                                        item);
    removeContext(trainId);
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
    auto decoder = m_agentDecoders.find(peer);
    if (decoder == m_agentDecoders.end())
        decoder = m_agentDecoders.insert(
            peer,
            AgentProtocol::FrameDecoder(m_config.maxAgentFrameBytes));
    QString error;
    const auto frames = decoder->append(message.payload, &error);
    if (decoder->failed())
    {
        DR_LOG_WARNING("plugin.tengden-simulator", "agent_frame_rejected")
            << "Rejected launch Agent frame" << DataRelay::field("peer", peer)
            << DataRelay::field("reason", error);
        decoder->reset();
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
            DR_LOG_INFO("plugin.tengden-simulator", "agent_software_status")
                << "Launch Agent software status"
                << DataRelay::field("peer", peer)
                << DataRelay::field("host_id", session->hostId)
                << DataRelay::field("software_id",
                                    status.value("softwareId").toDouble())
                << DataRelay::field("state", status.value("state").toString());
        }
        else if (agentMessage.type == QStringLiteral("heartbeat") && session)
            for (const auto& value :
                 agentMessage.body.value("software").toArray())
            {
                auto status = value.toObject();
                status.insert("hostId", double(session->hostId));
                m_statusReporter.update(status);
            }

        const auto contexts = m_contexts.values();
        for (auto* item : contexts)
            if (item->launchCoordinator.handle(agentMessage)
                || item->stopCoordinator.handle(agentMessage))
                break;
    }
    if (!outputs.isEmpty())
        emit outboundReady(outputs);
    return {};
}

QList<DataRelay::ProtocolOutput>
TengdenSimulatorProtocol::processTelemetryBytes(
    const DataRelay::MessageEnvelope&,
    const DataRelay::RouteContext&)
{
    return {};
}

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::process(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& route)
{
    if (route.source.instanceId == m_agentTargetId
        && route.source.pluginId == QStringLiteral("builtin.tcp"))
        return processAgentBytes(message, route);
    if (route.source.instanceId == m_telemetryTargetId
        && route.source.pluginId == QStringLiteral("builtin.udp"))
        return processTelemetryBytes(message, route);

    return processControlMessage(message, route);
}

QList<DataRelay::ProtocolOutput>
TengdenSimulatorProtocol::processControlMessage(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& route)
{
    if (message.kind != DataRelay::MessageKind::Request
        && message.kind != DataRelay::MessageKind::Event)
        return {};
    if (!RequestParser::supportsTopic(message.topic))
        return {};

    const auto canRespond
        = message.kind == DataRelay::MessageKind::Request
          && route.requestHandle != DataRelay::InvalidRequestHandle;
    ControlRequest request;
    ParseError parseError;
    if (!m_parser.parse(message, &request, &parseError))
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                parseError.code,
                                parseError.message)};
    }
    const auto* train = std::get_if<TrainControlRequest>(&request);
    if (train && train->state == 1)
        return processTrainingPublish(*train, message, route, canRespond);

    const auto trainId = requestTrainId(request);
    QString stateError;
    if (!m_training.authorize(trainId, &stateError))
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::Conflict,
                                stateError)};
    }

    const auto* active = m_training.active(trainId);
    if (!active)
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::Conflict,
                                QStringLiteral("Training is not active"))};
    }
    RoutedControlRequest routed;
    int routeStatus = ControlStatus::Ok;
    QString routeError;
    if (!m_requestRouter
             .route(request, *active, &routed, &routeStatus, &routeError))
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                routeStatus,
                                routeError)};
    }

    switch (routed.action)
    {
    case ControlAction::StopTraining:
        if (!train)
        {
            if (!canRespond)
                return {};
            return {controlResponse(message,
                                    route.requestHandle,
                                    ControlStatus::InternalServerError,
                                    QStringLiteral(
                                        "Stop action requires train control"))};
        }
        return processTrainingStop(*train, message, route, canRespond);
    case ControlAction::RestartSoftware:
        return processSoftwareRestart(message, route, canRespond);
    case ControlAction::SimulatorCommand:
        return processSimulatorCommand(
            request, routed, message, route, canRespond);
    case ControlAction::PublishTraining:
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::InternalServerError,
                                QStringLiteral(
                                    "Publish action was not dispatched"))};
    }
    return {};
}

QList<DataRelay::ProtocolOutput>
TengdenSimulatorProtocol::processTrainingPublish(
    const TrainControlRequest& request,
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& route,
    bool canRespond)
{
    for (const auto& aircraft : request.aircraft)
    {
        if (!m_encoders.supports(aircraft.code.typeCode,
                                 ControlRequestKind::TrainControl))
        {
            if (!canRespond)
                return {};
            return {controlResponse(
                message,
                route.requestHandle,
                ControlStatus::NotImplemented,
                QStringLiteral("No simulator encoder supports aircraft %1 "
                               "with typeCode %2")
                    .arg(aircraft.planeId)
                    .arg(normalizedHexCode(aircraft.code.typeCode)))};
        }
    }
    QString detail;
    int status = ControlStatus::Conflict;
    if (!m_training.beginPublish(request.trainId, &status, &detail))
    {
        if (!canRespond)
            return {};
        return {controlResponse(message, route.requestHandle, status, detail)};
    }
    auto resolveConfig = m_config;
    if (message.deadlineUtc.isValid())
    {
        const auto downloadBudget
            = QDateTime::currentDateTimeUtc().msecsTo(message.deadlineUtc)
              - m_config.agentAckTimeoutMs - 500;
        if (downloadBudget < 1)
        {
            m_training.rollbackPublish(request.trainId);
            if (!canRespond)
                return {};
            return {controlResponse(
                message,
                route.requestHandle,
                ControlStatus::GatewayTimeout,
                QStringLiteral("Request deadline leaves no time for Agent "
                               "acknowledgement"))};
        }
        resolveConfig.downloadTimeoutMs
            = qMin(resolveConfig.downloadTimeoutMs, int(downloadBudget));
    }

    auto* item = new TrainingContext(request.trainId, m_config, this);
    item->resolver.configure(resolveConfig);
    item->pendingPublish = PendingPublish{request,
                                          message,
                                          route.requestHandle,
                                          canRespond};
    m_contexts.insert(request.trainId, item);
    const auto url = QUrl(
        request.source.value("scenario").toObject().value("url").toString());
    if (!item->resolver.resolve(
            url,
            [this, trainId = request.trainId](ScenarioResolveResult result) {
                finishPublish(trainId, std::move(result));
            },
            &detail))
    {
        m_training.rollbackPublish(request.trainId);
        removeContext(request.trainId);
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::BadRequest,
                                detail)};
    }
    return {};
}

QList<DataRelay::ProtocolOutput> TengdenSimulatorProtocol::processTrainingStop(
    const TrainControlRequest& request,
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& route,
    bool canRespond)
{
    auto* item = context(request.trainId);
    if (!item)
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::Conflict,
                                QStringLiteral("Training context is missing"))};
    }
    QString stateError;
    if (!m_training.beginStop(request.trainId, &stateError))
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::Conflict,
                                stateError)};
    }
    item->pendingStop = PendingStop{request,
                                    message,
                                    route.requestHandle,
                                    canRespond};
    QString detail;
    if (!item->stopCoordinator.start(
            item->activeAgentLaunches,
            m_agents,
            [this](const QString& peer,
                   const AgentProtocol::Message& agentMessage) {
                emit outboundReady({agentOutput(peer, agentMessage)});
            },
            [this, trainId = request.trainId](StopCoordinationResult result) {
                finishAgentStop(trainId, std::move(result));
            },
            &detail))
    {
        item->pendingStop.reset();
        QString ignored;
        m_training.restoreActive(request.trainId, &ignored);
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::ServiceUnavailable,
                                detail)};
    }
    return {};
}

QList<DataRelay::ProtocolOutput>
TengdenSimulatorProtocol::processSoftwareRestart(
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& route,
    bool canRespond)
{
    if (!canRespond)
        return {};
    return {controlResponse(
        message,
        route.requestHandle,
        ControlStatus::NotImplemented,
        QStringLiteral("Launch Agent software restart is not implemented"))};
}

QList<DataRelay::ProtocolOutput>
TengdenSimulatorProtocol::processSimulatorCommand(
    const ControlRequest& request,
    const RoutedControlRequest& routed,
    const DataRelay::MessageEnvelope& message,
    const DataRelay::RouteContext& route,
    bool canRespond)
{
    const auto trainId = requestTrainId(request);

    // encode simulator internal protocol
    auto* item = context(trainId);
    if (!item)
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                ControlStatus::Conflict,
                                QStringLiteral("Training context is missing"))};
    }
    ChannelBindings channels;
    channels.bind(OutputChannel::Simulator, allowedUdpTarget(route));
    channels.bind(OutputChannel::SimulationEngine,
                  allowedEngineTarget(route));
    channels.bind(OutputChannel::EnvironmentControl,
                  allowedEnvironmentTarget(route));

    const auto encoded = m_encoders.encode(request,
                                           routed.targets,
                                           channels,
                                           item->snapshots);
    if (!encoded.error.isEmpty())
    {
        if (!canRespond)
            return {};
        return {controlResponse(message,
                                route.requestHandle,
                                encoded.status,
                                encoded.error)};
    }
    const auto enginePayload = m_engineEncoder.encode(request);
    QString engineTarget;
    if (enginePayload)
    {
        engineTarget = channels.resolve(enginePayload->channel);
        if (engineTarget.isEmpty())
        {
            if (!canRespond)
                return {};
            return {controlResponse(
                message,
                route.requestHandle,
                ControlStatus::InternalServerError,
                QStringLiteral(
                    "Configured simulation engine UDP target is not allowed "
                    "by this route"))};
        }
    }

    item->snapshots.apply(encoded.pendingSnapshotUpdates);

    auto outputs = encodedOutputs(message,
                                  route.requestHandle,
                                  false,
                                  encoded,
                                  ControlStatus::Ok,
                                  QStringLiteral("Accepted"),
                                  item);
    if (enginePayload)
        outputs.append(engineDatagramOutput(trainId,
                                            enginePayload->payload,
                                            engineTarget));
    if (canRespond)
        outputs.append(controlResponse(message,
                                       route.requestHandle,
                                       ControlStatus::Ok,
                                       QStringLiteral("Accepted")));
    return outputs;
}

}  // namespace TengdenSimulator
