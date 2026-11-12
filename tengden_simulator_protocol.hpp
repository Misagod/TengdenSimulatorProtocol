#pragma once

#include <core/multicast_encoder.hpp>
#include <core/request_parser.hpp>
#include <configuration/plugin_config.hpp>
#include <datarelay/plugin_api.hpp>
#include <scenario/scenario_resolver.hpp>
#include <training/training_session.hpp>
#include <optional>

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

    PluginConfig m_config;
    RequestParser m_parser;
    MulticastEncoder m_encoder;
    ScenarioResolver m_resolver;
    TrainingSession m_training;
    std::optional<PendingPublish> m_pendingPublish;
    QString m_udpTargetId;
};

}  // namespace TengdenSimulator
