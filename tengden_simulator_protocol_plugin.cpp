#include <datarelay/plugin_api.hpp>
#include <tengden_simulator_protocol.hpp>
#include <utility>

using namespace DataRelay;

class TengdenSimulatorProtocolPlugin final : public QObject,
                                             public IForwardProtocolPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DATARELAY_FORWARD_PROTOCOL_PLUGIN_IID)
    Q_INTERFACES(DataRelay::IForwardProtocolPlugin)

public:
    int sdkApiVersion() const override
    {
        return SdkApiVersion;
    }
    int sdkAbiVersion() const override
    {
        return SdkAbiVersion;
    }
    QString sdkAbiTag() const override
    {
        return currentBuildAbiTag();
    }
    PluginMetadata metadata() const override
    {
        return {QStringLiteral("builtin.tengden-simulator"),
                tr("Tengden Simulator Protocol"),
                QStringLiteral("0.1.0"),
                tr("Bridge training-control HTTP requests to the Tengden "
                   "simulator multicast protocol")};
    }
    bool isBidirectional() const override
    {
        return false;
    }
    QJsonObject configurationSchema() const override
    {
        return {{"type", "object"},
                {"properties", QJsonObject{}},
                {"additionalProperties", false}};
    }
    IForwardProtocol* create(LoggerPtr logger,
                             QObject* parent = nullptr) override
    {
        return new TengdenSimulator::TengdenSimulatorProtocol(std::move(logger),
                                                              parent);
    }
};

#include "tengden_simulator_protocol_plugin.moc"
