#include <QJsonArray>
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
                QStringLiteral("0.5.0"),
                tr("Bridge training-control HTTP requests to the Tengden "
                   "simulator multicast protocol")};
    }
    bool isBidirectional() const override
    {
        return true;
    }
    QJsonObject configurationSchema() const override
    {
        return {
            {"type", "object"},
            {"uiOrder",
             QJsonArray{"typeCode",
                        "planeCode",
                        "downloadTimeoutMs",
                        "maxScenarioArchiveBytes",
                        "maxScenarioXmlBytes",
                        "agentAckTimeoutMs",
                        "agentRetryDelayMs",
                        "agentHeartbeatIntervalMs",
                        "agentOfflineAfterMs",
                        "maxAgentFrameBytes",
                        "maxConcurrentTrainings"}},
            {"properties",
             QJsonObject{
                 {"typeCode",
                  QJsonObject{{"type", "string"},
                              {"title", tr("Aircraft type code (hex)")}}},
                 {"planeCode",
                  QJsonObject{{"type", "string"},
                              {"title", tr("Aircraft plane code (hex)")}}},
                 {"downloadTimeoutMs",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 1000},
                              {"maximum", 300000},
                              {"default", 10000},
                              {"title", tr("Scenario download timeout (ms)")}}},
                 {"maxScenarioArchiveBytes",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 1024},
                              {"default", 67108864},
                              {"title", tr("Maximum scenario package bytes")}}},
                 {"maxScenarioXmlBytes",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 1},
                              {"default", 4194304},
                              {"title", tr("Maximum scenario.xml bytes")}}},
                 {"agentAckTimeoutMs",
                  QJsonObject{
                      {"type", "integer"},
                      {"minimum", 500},
                      {"maximum", 60000},
                      {"default", 3000},
                      {"title", tr("Agent acknowledgement timeout (ms)")}}},
                 {"agentRetryDelayMs",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 100},
                              {"maximum", 60000},
                              {"default", 1000},
                              {"title", tr("Agent retry delay (ms)")}}},
                 {"agentHeartbeatIntervalMs",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 500},
                              {"maximum", 60000},
                              {"default", 3000},
                              {"title", tr("Agent heartbeat interval (ms)")}}},
                 {"agentOfflineAfterMs",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 1000},
                              {"maximum", 300000},
                              {"default", 10000},
                              {"title", tr("Agent offline threshold (ms)")}}},
                 {"maxAgentFrameBytes",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 1024},
                              {"maximum", 16777216},
                              {"default", 1048576},
                              {"title", tr("Maximum Agent frame bytes")}}},
                 {"maxConcurrentTrainings",
                  QJsonObject{{"type", "integer"},
                              {"minimum", 1},
                              {"maximum", 256},
                              {"default", 16},
                              {"title", tr("Maximum concurrent trainings")}}}}},
            {"required", QJsonArray{"typeCode", "planeCode"}},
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
