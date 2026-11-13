#pragma once

#include <agent_control/agent_registry.hpp>
#include <agent_control/launch_coordinator.hpp>
#include <agent_control/stop_coordinator.hpp>
#include <agent_protocol/frame_codec.hpp>
#include <configuration/plugin_config.hpp>
#include <core/multicast_encoder.hpp>
#include <core/request_parser.hpp>
#include <datarelay/plugin_api.hpp>
#include <optional>
#include <scenario/scenario_resolver.hpp>
#include <training/training_session.hpp>
#include <training/software_status_reporter.hpp>

namespace TengdenSimulator {

class TengdenSimulatorProtocol final : public DataRelay::IForwardProtocol
{
    Q_OBJECT
public:
    explicit TengdenSimulatorProtocol(QObject* parent = nullptr);
    explicit TengdenSimulatorProtocol(DataRelay::LoggerPtr logger,
                                      QObject* parent = nullptr);
    ~TengdenSimulatorProtocol() override;

    bool configure(const QJsonObject& config, QString* error) override;
    bool activate(const DataRelay::ProtocolActivationContext& context,
                  QString* error) override;
    QList<DataRelay::ProtocolOutput> process(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context) override;

private:
    struct PendingPublish
    {
        TrainControlRequest request;
        DataRelay::MessageEnvelope message;
        DataRelay::RequestHandle completionHandle
            = DataRelay::InvalidRequestHandle;
        QString targetChannelId;
        bool canRespond = false;
        EncodeResult encoded;
        ActiveTraining active;
        LaunchPlan launchPlan;
    };

    struct PendingStop
    {
        TrainControlRequest request;
        DataRelay::MessageEnvelope message;
        DataRelay::RequestHandle completionHandle
            = DataRelay::InvalidRequestHandle;
        QString targetChannelId;
        bool canRespond = false;
        EncodeResult encoded;
    };

    QString allowedUdpTarget(const DataRelay::RouteContext& context) const;
    QList<DataRelay::ProtocolOutput> encodedOutputs(
        const DataRelay::MessageEnvelope& message,
        DataRelay::RequestHandle completionHandle,
        bool canRespond,
        const QString& target,
        const EncodeResult& encoded,
        int responseStatus,
        const QString& responseMessage) const;
    void finishPublish(ScenarioResolveResult result);
    void finishAgentLaunch(LaunchCoordinationResult result);
    void finishAgentStop(StopCoordinationResult result);
    QList<DataRelay::ProtocolOutput> processAgentBytes(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context);
    DataRelay::ProtocolOutput agentOutput(
        const QString& peer,
        const AgentProtocol::Message& message) const;
    DataRelay::ProtocolOutput statusOutput(const QByteArray& payload) const;

    PluginConfig m_config;
    RequestParser m_parser;
    MulticastEncoder m_encoder;
    ScenarioResolver m_resolver;
    TrainingSession m_training;
    AgentRegistry m_agents;
    LaunchCoordinator m_launchCoordinator;
    StopCoordinator m_stopCoordinator;
    SoftwareStatusReporter m_statusReporter;
    std::optional<PendingPublish> m_pendingPublish;
    std::optional<PendingStop> m_pendingStop;
    QList<ActiveAgentLaunch> m_activeAgentLaunches;
    QString m_udpTargetId;
    QString m_agentTargetId;
    QString m_statusTargetId;
    QHash<QString, AgentProtocol::FrameDecoder> m_agentDecoders;
};

}  // namespace TengdenSimulator
