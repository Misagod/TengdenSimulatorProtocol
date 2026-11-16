#pragma once

#include <QJsonObject>
#include <scenario/scenario_types.hpp>

namespace TengdenSimulator {

struct PluginConfig
{
    AircraftCode aircraft;
    int downloadTimeoutMs = 10000;
    qsizetype maxScenarioArchiveBytes = 64 * 1024 * 1024;
    qsizetype maxScenarioXmlBytes = 4 * 1024 * 1024;
    int agentAckTimeoutMs = 3000;
    int agentRetryDelayMs = 1000;
    int agentHeartbeatIntervalMs = 3000;
    int agentOfflineAfterMs = 10000;
    qsizetype maxAgentFrameBytes = 1024 * 1024;
    int maxConcurrentTrainings = 16;
};

bool parsePluginConfig(const QJsonObject& object,
                       PluginConfig* config,
                       QString* error);

}  // namespace TengdenSimulator
