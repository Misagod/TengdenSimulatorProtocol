#include <QDebug>
#include <QJsonArray>
#include <agent_protocol/message_codec.hpp>
#include <launch_agent/launch_executor.hpp>

namespace TengdenSimulator::LaunchAgent {

LaunchExecutor::LaunchExecutor(int maximumLaunches, QObject* parent)
    : QObject(parent),
      m_processes(maximumLaunches)
{
    connect(&m_processes,
            &WindowsProcessManager::statusChanged,
            this,
            &LaunchExecutor::recordStatus);
    connect(&m_processes,
            &WindowsProcessManager::commandFinished,
            this,
            &LaunchExecutor::clearCommand);
}

bool LaunchExecutor::handle(const AgentProtocol::Message& request,
                            AgentProtocol::Message* response)
{
    if (request.type != QStringLiteral("launch.prepare")
        && request.type != QStringLiteral("launch.commit")
        && request.type != QStringLiteral("launch.cancel"))
        return false;
    const auto cached = m_cachedResponses.constFind(request.messageId);
    if (cached != m_cachedResponses.cend())
    {
        if (response)
        {
            *response = cached.value();
            response->sessionId = request.sessionId;
        }
        return true;
    }
    AgentProtocol::Message result;
    if (request.type == QStringLiteral("launch.prepare"))
        result = prepare(request);
    else if (request.type == QStringLiteral("launch.commit"))
        result = commit(request);
    else
        result = cancel(request);
    m_cachedResponses.insert(request.messageId, result);
    if (response)
        *response = std::move(result);
    return true;
}

QJsonArray LaunchExecutor::statusSnapshot() const
{
    QJsonArray snapshot;
    for (const auto& status : m_statuses)
        snapshot.append(status);
    return snapshot;
}

QStringList LaunchExecutor::activeLaunchCommandIds() const
{
    return m_processes.activeCommandIds();
}

AgentProtocol::Message LaunchExecutor::prepare(
    const AgentProtocol::Message& request)
{
    const auto tasks = request.body.value("tasks").toArray();
    QString detail;
    bool accepted = request.expiresAtUtc > QDateTime::currentDateTimeUtc()
                    && !tasks.isEmpty();
    if (!accepted)
        detail = QStringLiteral(
            "Invalid, expired, or empty launch batch");
    if (accepted)
        accepted = m_processes.reserve(request.messageId, tasks, &detail);

    // Acknowledgement means the complete batch is validated and reserved.
    QJsonArray results;
    for (const auto& value : tasks)
        results.append(QJsonObject{
            {"softwareId", value.toObject().value("softwareId")},
            {"accepted", accepted},
            {"code",
             accepted ? QStringLiteral("OK") : QStringLiteral("REJECTED")},
            {"message", accepted ? QString() : detail}});
    auto response
        = AgentProtocol::makeMessage(QStringLiteral("launch.prepare.ack"),
                                     QJsonObject{{"accepted", accepted},
                                                 {"message", detail},
                                                 {"results", results}});
    response.correlationId = request.messageId;
    response.sessionId = request.sessionId;
    if (accepted)
    {
        qInfo().noquote() << QStringLiteral(
                                 "Launch batch accepted: commandId=%1 tasks=%2")
                                 .arg(request.messageId)
                                 .arg(tasks.size());
        m_knownLaunchCommands.insert(request.messageId);
        emit launchBatchAccepted(request.messageId, tasks);
    }
    else
        qWarning().noquote() << QStringLiteral(
                                    "Launch batch rejected: commandId=%1 "
                                    "reason=%2")
                                    .arg(request.messageId)
                                    .arg(detail);
    return response;
}

AgentProtocol::Message LaunchExecutor::commit(
    const AgentProtocol::Message& request)
{
    const auto commandId = request.body.value("launchCommandId").toString();
    QString detail;
    bool accepted = request.expiresAtUtc > QDateTime::currentDateTimeUtc()
                    && !commandId.isEmpty()
                    && m_knownLaunchCommands.contains(commandId)
                    && !m_cancelledLaunchCommands.contains(commandId);
    if (!accepted)
        detail = QStringLiteral("Unknown, cancelled, or expired launch command");

    if (accepted && !m_committedLaunchCommands.contains(commandId))
    {
        m_committedLaunchCommands.insert(commandId);
        const auto tasks = m_cachedResponses.value(commandId)
                               .body.value("results")
                               .toArray();
        for (const auto& value : tasks)
            recordStatus(
                QJsonObject{{"softwareId",
                             value.toObject().value("softwareId")},
                            {"launchCommandId", commandId},
                            {"state", QStringLiteral("queued")}});
        m_processes.launch(commandId);
    }

    auto response = AgentProtocol::makeMessage(
        QStringLiteral("launch.commit.ack"),
        QJsonObject{{"launchCommandId", commandId},
                    {"accepted", accepted},
                    {"message", detail}});
    response.correlationId = request.messageId;
    response.sessionId = request.sessionId;
    return response;
}

AgentProtocol::Message LaunchExecutor::cancel(
    const AgentProtocol::Message& request)
{
    const auto commandId = request.body.value("launchCommandId").toString();
    qInfo().noquote()
        << QStringLiteral(
               "Launch cancellation received: commandId=%1")
               .arg(commandId);
    QString detail;
    bool accepted = !commandId.isEmpty()
                    && m_knownLaunchCommands.contains(commandId);
    if (!accepted)
        detail = QStringLiteral("Unknown launch command");
    if (accepted)
        accepted = m_processes.cancel(commandId, &detail);
    if (accepted)
        m_cancelledLaunchCommands.insert(commandId);
    auto response = AgentProtocol::makeMessage(
        QStringLiteral("launch.cancel.ack"),
        QJsonObject{{"launchCommandId", commandId},
                    {"accepted", accepted},
                    {"message", detail}});
    response.correlationId = request.messageId;
    response.sessionId = request.sessionId;
    return response;
}

void LaunchExecutor::recordStatus(const QJsonObject& status)
{
    const auto softwareId = qint64(status.value("softwareId").toDouble());
    const auto key = status.value("launchCommandId").toString()
                     + QStringLiteral(":") + QString::number(softwareId);
    m_statuses.insert(key, status);
    emit softwareStatus(status);
}

void LaunchExecutor::clearCommand(const QString& commandId)
{
    const auto prefix = commandId + QStringLiteral(":");
    for (auto iterator = m_statuses.begin(); iterator != m_statuses.end();)
        if (iterator.key().startsWith(prefix))
            iterator = m_statuses.erase(iterator);
        else
            ++iterator;
    emit launchCommandFinished(commandId);
}

}  // namespace TengdenSimulator::LaunchAgent
