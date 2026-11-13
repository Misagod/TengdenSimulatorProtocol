#include <QDebug>
#include <QJsonArray>
#include <QTimer>
#include <agent_protocol/message_codec.hpp>
#include <launch_agent/launch_executor.hpp>

namespace TengdenSimulator::LaunchAgent {

LaunchExecutor::LaunchExecutor(qint64 hostId, QObject* parent)
    : QObject(parent),
      m_hostId(hostId)
{
    connect(&m_processes,
            &WindowsProcessManager::statusChanged,
            this,
            &LaunchExecutor::recordStatus);
}

bool LaunchExecutor::handle(const AgentProtocol::Message& request,
                            AgentProtocol::Message* response)
{
    if (request.type != QStringLiteral("launch.request")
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
    auto result = request.type == QStringLiteral("launch.request")
                      ? launch(request)
                      : cancel(request);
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

qint64 LaunchExecutor::activeTrainId() const
{
    return m_activeTrainId;
}

AgentProtocol::Message LaunchExecutor::launch(
    const AgentProtocol::Message& request)
{
    const auto trainId = qint64(request.body.value("trainId").toDouble(-1));
    const auto hostId = qint64(request.body.value("hostId").toDouble(-1));
    const auto tasks = request.body.value("tasks").toArray();
    QString detail;
    bool accepted = request.expiresAtUtc > QDateTime::currentDateTimeUtc()
                    && trainId >= 0 && hostId == m_hostId && !tasks.isEmpty();
    if (!accepted)
        detail = QStringLiteral(
            "Invalid, expired, empty, or wrong-host launch batch");
    if (accepted && m_activeTrainId != 0 && m_activeTrainId != trainId)
    {
        accepted = false;
        detail = QStringLiteral("Another training is active");
    }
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
        = AgentProtocol::makeMessage(QStringLiteral("launch.ack"),
                                     QJsonObject{{"trainId", double(trainId)},
                                                 {"hostId", double(m_hostId)},
                                                 {"accepted", accepted},
                                                 {"message", detail},
                                                 {"results", results}});
    response.correlationId = request.messageId;
    response.sessionId = request.sessionId;
    if (accepted)
    {
        qInfo().noquote() << QStringLiteral(
                                 "Launch batch accepted: trainId=%1 hostId=%2 "
                                 "commandId=%3 tasks=%4")
                                 .arg(trainId)
                                 .arg(m_hostId)
                                 .arg(request.messageId)
                                 .arg(tasks.size());
        m_activeTrainId = trainId;
        m_activeCommandId = request.messageId;

        // Start only after the acknowledgement has been cached for safe retries.
        QTimer::singleShot(
            0,
            this,
            [this, commandId = request.messageId, trainId] {
                const auto tasks = m_cachedResponses.value(commandId)
                                       .body.value("results")
                                       .toArray();
                for (const auto& value : tasks)
                {
                    QJsonObject queued{
                        {"trainId", double(trainId)},
                        {"hostId", double(m_hostId)},
                        {"softwareId", value.toObject().value("softwareId")},
                        {"launchCommandId", commandId},
                        {"state", QStringLiteral("queued")}};
                    recordStatus(queued);
                }
                m_processes.launch(commandId, trainId, m_hostId);
            });
    }
    else
        qWarning().noquote() << QStringLiteral(
                                    "Launch batch rejected: trainId=%1 "
                                    "hostId=%2 commandId=%3 reason=%4")
                                    .arg(trainId)
                                    .arg(m_hostId)
                                    .arg(request.messageId)
                                    .arg(detail);
    return response;
}

AgentProtocol::Message LaunchExecutor::cancel(
    const AgentProtocol::Message& request)
{
    const auto commandId = request.body.value("launchCommandId").toString();
    const auto trainId = qint64(request.body.value("trainId").toDouble(-1));
    const auto hostId = qint64(request.body.value("hostId").toDouble(-1));
    qInfo().noquote()
        << QStringLiteral(
               "Launch cancellation received: hostId=%1 commandId=%2")
               .arg(m_hostId)
               .arg(commandId);
    QString detail;
    bool accepted
        = !commandId.isEmpty() && trainId >= 0 && hostId == m_hostId;
    if (!accepted)
        detail = QStringLiteral("Invalid or wrong-host launch cancellation");
    if (accepted && commandId == m_activeCommandId
        && trainId != m_activeTrainId)
    {
        accepted = false;
        detail = QStringLiteral(
            "Cancellation trainId does not match the active training");
    }
    if (accepted)
        accepted = m_processes.cancel(commandId, &detail);

    // Do not release the training slot until its own processes have stopped.
    if (accepted && commandId == m_activeCommandId
        && trainId == m_activeTrainId)
    {
        m_activeTrainId = 0;
        m_activeCommandId.clear();
    }
    auto response = AgentProtocol::makeMessage(
        QStringLiteral("launch.cancel.ack"),
        QJsonObject{{"hostId", double(m_hostId)},
                    {"launchCommandId", commandId},
                    {"accepted", accepted},
                    {"message", detail}});
    response.correlationId = request.messageId;
    response.sessionId = request.sessionId;
    return response;
}

void LaunchExecutor::recordStatus(const QJsonObject& status)
{
    const auto softwareId = qint64(status.value("softwareId").toDouble());
    m_statuses.insert(softwareId, status);
    emit softwareStatus(status);
}

}  // namespace TengdenSimulator::LaunchAgent
