#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QStringList>
#include <agent_protocol/agent_messages.hpp>

namespace TengdenSimulator {

struct AgentSession
{
    qint64 hostId = 0;
    QString peer;
    QString sessionId;
    QString agentInstanceId;
    QString agentVersion;
    QString hostname;
    QStringList capabilities;
    QDateTime lastSeenUtc;
    qint64 lastSequence = -1;
};

class AgentRegistry final
{
public:
    explicit AgentRegistry(int offlineAfterMs = 10000,
                           int heartbeatIntervalMs = 3000);

    void configure(int offlineAfterMs, int heartbeatIntervalMs);
    bool handle(const QString& peer,
                const AgentProtocol::Message& message,
                AgentProtocol::Message* response,
                QString* error);
    const AgentSession* online(qint64 hostId,
                               QDateTime now
                               = QDateTime::currentDateTimeUtc()) const;
    const AgentSession* byPeer(const QString& peer) const;
    void removePeer(const QString& peer);
    QHash<QString, QJsonObject> softwareStatuses() const;

private:
    int m_offlineAfterMs;
    int m_heartbeatIntervalMs;
    QHash<qint64, AgentSession> m_agents;
    QHash<QString, QJsonObject> m_statuses;
};

}  // namespace TengdenSimulator
