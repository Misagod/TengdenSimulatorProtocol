#pragma once

#include <QString>

namespace TengdenSimulator::LaunchAgent {

struct AgentConfig
{
    qint64 hostId = 0;
    QString serverHost;
    quint16 serverPort = 0;
    int connectTimeoutMs = 5000;
    qsizetype maxFrameBytes = 1024 * 1024;
    int maxConcurrentLaunches = 16;
};

QString defaultAgentConfigPath();
bool loadAgentConfig(const QString& path, AgentConfig* config, QString* error);

}  // namespace TengdenSimulator::LaunchAgent
