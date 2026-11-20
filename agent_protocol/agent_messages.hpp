#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>

namespace TengdenSimulator::AgentProtocol {

inline constexpr auto ProtocolName = "tengden-launch-agent";
inline constexpr int ProtocolVersion = 2;
inline constexpr qsizetype DefaultMaximumFrameBytes = 1024 * 1024;

struct Message
{
    QString type;
    QString messageId;
    QString correlationId;
    QString sessionId;
    QDateTime sentAtUtc;
    QDateTime expiresAtUtc;
    QJsonObject body;
};

bool isCommandType(const QString& type);
bool isKnownType(const QString& type);

}  // namespace TengdenSimulator::AgentProtocol
