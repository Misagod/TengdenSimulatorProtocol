#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <agent_protocol/agent_messages.hpp>
#include <launch_agent/windows_process_manager.hpp>

namespace TengdenSimulator::LaunchAgent {

class LaunchExecutor final : public QObject
{
    Q_OBJECT
public:
    explicit LaunchExecutor(int maximumLaunches = 16,
                            QObject* parent = nullptr);

    bool handle(const AgentProtocol::Message& request,
                AgentProtocol::Message* response);
    QJsonArray statusSnapshot() const;
    QStringList activeLaunchCommandIds() const;

signals:
    void softwareStatus(const QJsonObject& status);
    void launchBatchAccepted(const QString& commandId,
                             const QJsonArray& tasks);
    void launchCommandFinished(const QString& commandId);

private:
    AgentProtocol::Message prepare(const AgentProtocol::Message& request);
    AgentProtocol::Message commit(const AgentProtocol::Message& request);
    AgentProtocol::Message cancel(const AgentProtocol::Message& request);
    void recordStatus(const QJsonObject& status);
    void clearCommand(const QString& commandId);

    WindowsProcessManager m_processes;
    QHash<QString, AgentProtocol::Message> m_cachedResponses;
    QSet<QString> m_knownLaunchCommands;
    QSet<QString> m_committedLaunchCommands;
    QSet<QString> m_cancelledLaunchCommands;
    QHash<QString, QJsonObject> m_statuses;
};

}  // namespace TengdenSimulator::LaunchAgent
