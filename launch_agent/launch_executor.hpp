#pragma once

#include <QHash>
#include <QObject>
#include <agent_protocol/agent_messages.hpp>
#include <launch_agent/windows_process_manager.hpp>

namespace TengdenSimulator::LaunchAgent {

class LaunchExecutor final : public QObject
{
    Q_OBJECT
public:
    explicit LaunchExecutor(qint64 hostId, QObject* parent = nullptr);

    bool handle(const AgentProtocol::Message& request,
                AgentProtocol::Message* response);
    QJsonArray statusSnapshot() const;
    qint64 activeTrainId() const;

signals:
    void softwareStatus(const QJsonObject& status);

private:
    AgentProtocol::Message launch(const AgentProtocol::Message& request);
    AgentProtocol::Message cancel(const AgentProtocol::Message& request);
    void recordStatus(const QJsonObject& status);

    qint64 m_hostId;
    qint64 m_activeTrainId = 0;
    QString m_activeCommandId;
    WindowsProcessManager m_processes;
    QHash<QString, AgentProtocol::Message> m_cachedResponses;
    QHash<qint64, QJsonObject> m_statuses;
};

}  // namespace TengdenSimulator::LaunchAgent
