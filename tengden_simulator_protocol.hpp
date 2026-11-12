#pragma once

#include <core/multicast_encoder.hpp>
#include <core/request_parser.hpp>
#include <datarelay/plugin_api.hpp>

namespace TengdenSimulator {

class TengdenSimulatorProtocol final : public DataRelay::IForwardProtocol
{
    Q_OBJECT
public:
    explicit TengdenSimulatorProtocol(QObject* parent = nullptr);
    explicit TengdenSimulatorProtocol(DataRelay::LoggerPtr logger,
                                      QObject* parent = nullptr);

    bool configure(const QJsonObject& config, QString* error) override;
    bool activate(const DataRelay::ProtocolActivationContext& context,
                  QString* error) override;
    QList<DataRelay::ProtocolOutput> process(
        const DataRelay::MessageEnvelope& message,
        const DataRelay::RouteContext& context) override;

private:
    QString allowedUdpTarget(const DataRelay::RouteContext& context) const;

    RequestParser m_parser;
    MulticastEncoder m_encoder;
    QString m_udpTargetId;
};

}  // namespace TengdenSimulator
