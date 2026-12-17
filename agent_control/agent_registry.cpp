#include <QJsonArray>
#include <QUuid>
#include <agent_control/agent_registry.hpp>
#include <agent_protocol/message_codec.hpp>

namespace TengdenSimulator {
namespace {

QStringList strings(const QJsonArray& array)
{
    QStringList result;
    for (const auto& value : array)
        if (value.isString())
            result.append(value.toString());
    return result;
}

QString statusKey(qint64 hostId,
                  const QString& launchCommandId,
                  qint64 softwareId)
{
    return QStringLiteral("%1:%2:%3")
        .arg(hostId)
        .arg(launchCommandId)
        .arg(softwareId);
}

}  // namespace

AgentRegistry::AgentRegistry(int offlineAfterMs, int heartbeatIntervalMs)
    : m_offlineAfterMs(offlineAfterMs),
      m_heartbeatIntervalMs(heartbeatIntervalMs)
{
}

void AgentRegistry::configure(int offlineAfterMs, int heartbeatIntervalMs)
{
    m_offlineAfterMs = offlineAfterMs;
    m_heartbeatIntervalMs = heartbeatIntervalMs;
}

bool AgentRegistry::handle(const QString& peer,
                           const AgentProtocol::Message& message,
                           AgentProtocol::Message* response,
                           QString* error)
{
    const auto now = QDateTime::currentDateTimeUtc();
    if (message.type == QStringLiteral("hello"))
    {
        const auto hostId = qint64(message.body.value("hostId").toDouble(-1));
        const auto capabilities
            = strings(message.body.value("capabilities").toArray());
        if (hostId < 0
            || message.body.value("agentInstanceId").toString().isEmpty()
            || !capabilities.contains(QStringLiteral("launch-transaction-v3"))
            || !capabilities.contains(QStringLiteral("cancel-v2"))
            || !capabilities.contains(QStringLiteral("status-v2")))
        {
            if (error)
                *error = QStringLiteral("Invalid Agent hello or capabilities");
            return false;
        }
        AgentSession session;
        session.hostId = hostId;
        session.peer = peer;
        session.sessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        session.agentInstanceId
            = message.body.value("agentInstanceId").toString();
        session.agentVersion = message.body.value("agentVersion").toString();
        session.hostname = message.body.value("hostname").toString();
        session.capabilities = capabilities;
        session.lastSeenUtc = now;
        for (auto iterator = m_statuses.begin(); iterator != m_statuses.end();)
            if (qint64(iterator->value("hostId").toDouble(-1)) == hostId)
                iterator = m_statuses.erase(iterator);
            else
                ++iterator;
        m_agents.insert(hostId, session);
        if (response)
        {
            *response = AgentProtocol::makeMessage(
                QStringLiteral("hello.ack"),
                QJsonObject{{"hostId", double(hostId)},
                            {"heartbeatIntervalMs", m_heartbeatIntervalMs}});
            response->correlationId = message.messageId;
            response->sessionId = session.sessionId;
        }
        return true;
    }

    AgentSession* session = nullptr;
    for (auto iterator = m_agents.begin(); iterator != m_agents.end();
         ++iterator)
        if (iterator->peer == peer && iterator->sessionId == message.sessionId)
        {
            session = &iterator.value();
            break;
        }
    if (!session)
    {
        if (error)
            *error = QStringLiteral("Unknown or superseded Agent session");
        return false;
    }
    const auto sequence = qint64(message.body.value("sequence").toDouble(-1));
    if ((message.type == QStringLiteral("heartbeat")
         || message.type == QStringLiteral("software.status"))
        && sequence <= session->lastSequence)
    {
        if (error)
            *error = QStringLiteral("Non-monotonic Agent sequence");
        return false;
    }
    if (sequence >= 0)
        session->lastSequence = sequence;
    session->lastSeenUtc = now;
    if (message.type == QStringLiteral("software.status"))
    {
        auto status = message.body;
        status.insert("hostId", double(session->hostId));
        const auto launchCommandId
            = status.value("launchCommandId").toString();
        const auto softwareId
            = qint64(status.value("softwareId").toDouble(-1));
        if (!launchCommandId.isEmpty() && softwareId >= 0)
            m_statuses.insert(statusKey(session->hostId,
                                        launchCommandId,
                                        softwareId),
                              status);
    }
    else if (message.type == QStringLiteral("heartbeat"))
    {
        // A heartbeat snapshot restores state after a short reconnect.
        for (const auto& value : message.body.value("software").toArray())
        {
            auto status = value.toObject();
            const auto launchCommandId
                = status.value("launchCommandId").toString();
            const auto softwareId
                = qint64(status.value("softwareId").toDouble(-1));
            if (launchCommandId.isEmpty() || softwareId < 0)
                continue;
            status.insert("hostId", double(session->hostId));
            m_statuses.insert(statusKey(session->hostId,
                                        launchCommandId,
                                        softwareId),
                              status);
        }
    }
    return true;
}

const AgentSession* AgentRegistry::online(qint64 hostId, QDateTime now) const
{
    const auto iterator = m_agents.constFind(hostId);
    if (iterator == m_agents.cend()
        || iterator->lastSeenUtc.msecsTo(now) > m_offlineAfterMs)
        return nullptr;
    return &iterator.value();
}

const AgentSession* AgentRegistry::byPeer(const QString& peer) const
{
    for (auto iterator = m_agents.cbegin(); iterator != m_agents.cend();
         ++iterator)
        if (iterator->peer == peer)
            return &iterator.value();
    return nullptr;
}

void AgentRegistry::removePeer(const QString& peer)
{
    for (auto iterator = m_agents.begin(); iterator != m_agents.end();)
        if (iterator->peer == peer)
            iterator = m_agents.erase(iterator);
        else
            ++iterator;
}

QHash<QString, QJsonObject> AgentRegistry::softwareStatuses() const
{
    return m_statuses;
}

}  // namespace TengdenSimulator
