#include <QJsonArray>
#include <agent_control/launch_coordinator.hpp>
#include <agent_protocol/message_codec.hpp>

namespace TengdenSimulator {
namespace {

QJsonObject requestBody(const LaunchPlan& plan, const HostLaunchBatch& batch)
{
    QJsonArray tasks;
    for (const auto& task : batch.tasks)
        tasks.append(QJsonObject{{"seatId", double(task.seatId)},
                                 {"softwareId", double(task.softwareId)},
                                 {"name", task.name},
                                 {"path", task.path},
                                 {"arguments", task.arguments},
                                 {"reportFlag", task.reportFlag}});
    return {{"trainId", double(plan.trainId)},
            {"planeId", double(batch.planeId)},
            {"typeCode", normalizedHexCode(batch.aircraft.typeCode)},
            {"planeCode", normalizedHexCode(batch.aircraft.planeCode)},
            {"hostId", double(batch.hostId)},
            {"tasks", tasks}};
}

}  // namespace

LaunchCoordinator::LaunchCoordinator(QObject* parent)
    : QObject(parent)
{
    m_retryTimer.setSingleShot(true);
    m_timeoutTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &LaunchCoordinator::retry);
    connect(&m_timeoutTimer, &QTimer::timeout, this, [this] {
        abort(ControlStatus::GatewayTimeout,
              QStringLiteral(
                  "Timed out waiting for launch Agent acknowledgement"));
    });
}

void LaunchCoordinator::configure(int acknowledgementTimeoutMs,
                                  int retryDelayMs,
                                  qsizetype maximumFrameBytes)
{
    m_acknowledgementTimeoutMs = acknowledgementTimeoutMs;
    m_retryDelayMs = retryDelayMs;
    m_maximumFrameBytes = maximumFrameBytes;
}

bool LaunchCoordinator::hostsOnline(const LaunchPlan& plan,
                                    const AgentRegistry& registry,
                                    QString* error) const
{
    for (auto iterator = plan.hosts.cbegin(); iterator != plan.hosts.cend();
         ++iterator)
        if (!registry.online(iterator.key()))
        {
            if (error)
                *error = QStringLiteral("Launch Agent for host %1 is offline")
                             .arg(iterator.key());
            return false;
        }
    return true;
}

bool LaunchCoordinator::start(const LaunchPlan& plan,
                              const AgentRegistry& registry,
                              Send send,
                              Finish finish,
                              QString* error)
{
    if (active())
    {
        if (error)
            *error = QStringLiteral("A launch operation is already active");
        return false;
    }
    if (!hostsOnline(plan, registry, error))
        return false;
    m_send = std::move(send);
    m_finish = std::move(finish);
    if (plan.hosts.isEmpty())
    {
        complete({true, ControlStatus::Ok, QStringLiteral("Accepted")});
        return true;
    }
    const auto expires
        = QDateTime::currentDateTimeUtc().addMSecs(m_acknowledgementTimeoutMs);

    // Build one idempotent launch command per host before sending any command.
    for (auto iterator = plan.hosts.cbegin(); iterator != plan.hosts.cend();
         ++iterator)
    {
        const auto* session = registry.online(iterator.key());
        auto request
            = AgentProtocol::makeMessage(QStringLiteral("launch.request"),
                                         requestBody(plan, iterator.value()));
        request.sessionId = session->sessionId;
        request.expiresAtUtc = expires;
        if (AgentProtocol::encodeMessage(request).size() > m_maximumFrameBytes)
        {
            reset();
            if (error)
                *error
                    = QStringLiteral(
                          "Launch batch for host %1 exceeds maxAgentFrameBytes")
                          .arg(iterator.key());
            return false;
        }
        m_pending.insert(
            request.messageId,
            PendingHost{iterator.key(), session->peer, request, false});
    }
    for (const auto& pending : std::as_const(m_pending))
        m_send(pending.peer, pending.request);
    m_retryTimer.start(m_retryDelayMs);
    m_timeoutTimer.start(m_acknowledgementTimeoutMs);
    return true;
}

bool LaunchCoordinator::handle(const AgentProtocol::Message& message)
{
    if (message.type != QStringLiteral("launch.ack"))
        return false;
    auto iterator = m_pending.find(message.correlationId);
    if (iterator == m_pending.end())
        return false;
    if (qint64(message.body.value("hostId").toDouble(-1)) != iterator->hostId)
        return true;
    if (!message.body.value("accepted").toBool())
    {
        abort(ControlStatus::Conflict,
              message.body.value("message").toString(
                  QStringLiteral("Launch Agent rejected the software batch")));
        return true;
    }
    iterator->accepted = true;
    for (const auto& pending : std::as_const(m_pending))
        if (!pending.accepted)
            return true;
    LaunchCoordinationResult result{true,
                                    ControlStatus::Ok,
                                    QStringLiteral("Accepted")};
    for (const auto& pending : std::as_const(m_pending))
        result.launches.append({pending.hostId, pending.request.messageId});
    complete(std::move(result));
    return true;
}

void LaunchCoordinator::abort(int status, const QString& reason)
{
    if (!active())
        return;
    cancelAccepted();
    complete({false, status, reason});
}

void LaunchCoordinator::reset()
{
    m_retryTimer.stop();
    m_timeoutTimer.stop();
    m_finish = {};
    m_send = {};
    m_pending.clear();
}

bool LaunchCoordinator::active() const
{
    return !m_pending.isEmpty() || bool(m_finish);
}

void LaunchCoordinator::retry()
{
    // Reuse message IDs so an Agent can return its cached acknowledgement.
    for (const auto& pending : std::as_const(m_pending))
        if (!pending.accepted)
            m_send(pending.peer, pending.request);
}

void LaunchCoordinator::cancelAccepted()
{
    for (const auto& pending : std::as_const(m_pending))
    {
        if (!pending.accepted)
            continue;
        auto cancel = AgentProtocol::makeMessage(
            QStringLiteral("launch.cancel"),
            QJsonObject{{"launchCommandId", pending.request.messageId},
                        {"trainId", pending.request.body.value("trainId")},
                        {"hostId", double(pending.hostId)}});
        cancel.sessionId = pending.request.sessionId;
        cancel.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        m_send(pending.peer, cancel);
    }
}

void LaunchCoordinator::complete(LaunchCoordinationResult result)
{
    m_retryTimer.stop();
    m_timeoutTimer.stop();
    auto finish = std::move(m_finish);
    m_finish = {};
    m_send = {};
    m_pending.clear();
    if (finish)
        finish(std::move(result));
}

}  // namespace TengdenSimulator
