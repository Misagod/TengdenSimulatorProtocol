#pragma once

#include <QString>

namespace TengdenSimulator::LaunchAgent::FileLogger {

bool initialize(const QString& directory = {});
QString directoryPath();
void shutdown();

}  // namespace TengdenSimulator::LaunchAgent::FileLogger
