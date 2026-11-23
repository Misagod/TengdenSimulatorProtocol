#pragma once

#include <QHash>
#include <agent_control/agent_registry.hpp>
#include <agent_protocol/frame_codec.hpp>
#include <configuration/plugin_config.hpp>
#include <core/aircraft_encoder_registry.hpp>
#include <core/control_request_router.hpp>
#include <core/request_parser.hpp>
#include <datarelay/plugin_api.hpp>
#include <engine/engine_message_encoder.hpp>
#include <training/software_status_reporter.hpp>
#include <training/training_context.hpp>
#include <training/training_manager.hpp>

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
    QList<DataRelay::ProtocolOutput> processControlMessage(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context);
    QList<DataRelay::ProtocolOutput> processTrainingPublish(
        const TrainControlRequest& request,
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context,
        bool canRespond);
    QList<DataRelay::ProtocolOutput> processTrainingStop(
        const TrainControlRequest& request,
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context,
        bool canRespond);
    QList<DataRelay::ProtocolOutput> processSoftwareRestart(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context,
        bool canRespond);
    QList<DataRelay::ProtocolOutput> processSimulatorCommand(
        const ControlRequest& request,
        const RoutedControlRequest& routed,
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context,
        bool canRespond);
    QString allowedUdpTarget(const DataRelay::RouteContext& context) const;
    QString allowedEngineTarget(const DataRelay::RouteContext& context) const;
    QString allowedEnvironmentTarget(
        const DataRelay::RouteContext& context) const;
    QList<DataRelay::ProtocolOutput> encodedOutputs(
        const DataRelay::MessageEnvelope& message,
        DataRelay::RequestHandle completionHandle,
        bool canRespond,
        const EncodeResult& encoded,
        int responseStatus,
        const QString& responseMessage,
        TrainingContext* delayedContext);
    DataRelay::ProtocolOutput encodedDatagramOutput(
        const EncodedDatagram& datagram) const;
    DataRelay::ProtocolOutput engineDatagramOutput(
        qint64 trainId,
        const QByteArray& payload,
        const QString& target) const;
    TrainingContext* context(qint64 trainId) const;
    void removeContext(qint64 trainId);
    void failPublish(qint64 trainId, int status, const QString& message);
    void finishPublish(qint64 trainId, ScenarioResolveResult result);
    void finishAgentLaunch(qint64 trainId, LaunchCoordinationResult result);
    void finishAgentStop(qint64 trainId, StopCoordinationResult result);
    QList<DataRelay::ProtocolOutput> processAgentBytes(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context);
    QList<DataRelay::ProtocolOutput> processTelemetryBytes(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context);
    DataRelay::ProtocolOutput agentOutput(
        const QString& peer,
        const AgentProtocol::Message& message) const;
    DataRelay::ProtocolOutput statusOutput(const QByteArray& payload) const;

    PluginConfig m_config;
    RequestParser m_parser;
    ControlRequestRouter m_requestRouter;
    AircraftEncoderRegistry m_encoders;
    EngineMessageEncoder m_engineEncoder;
    TrainingManager m_training;
    AgentRegistry m_agents;
    SoftwareStatusReporter m_statusReporter;
    QHash<qint64, TrainingContext*> m_contexts;
    QString m_udpTargetId;
    QString m_engineTargetId;
    QString m_environmentTargetId;
    QString m_agentTargetId;
    QString m_statusTargetId;
    QString m_telemetryTargetId;
    QHash<QString, AgentProtocol::FrameDecoder> m_agentDecoders;
};

}  // namespace TengdenSimulator
