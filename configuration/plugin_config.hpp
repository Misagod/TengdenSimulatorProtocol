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
};

bool parsePluginConfig(const QJsonObject& object,
                       PluginConfig* config,
                       QString* error);

}  // namespace TengdenSimulator
