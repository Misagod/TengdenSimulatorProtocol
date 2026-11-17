#include <agent_control/stop_coordinator.hpp>
#include <agent_protocol/message_codec.hpp>

namespace TengdenSimulator {

StopCoordinator::StopCoordinator(QObject* parent)
    : QObject(parent)
{
    m_retryTimer.setSingleShot(true);
    m_timeoutTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &StopCoordinator::retry);
    connect(&m_timeoutTimer, &QTimer::timeout, this, [this] {
        abort(ControlStatus::GatewayTimeout,
              QStringLiteral("Timed out waiting for launch Agent cancellation "
                             "acknowledgement"));
    });
}

void StopCoordinator::configure(int acknowledgementTimeoutMs, int retryDelayMs)
{
    m_acknowledgementTimeoutMs = acknowledgementTimeoutMs;
    m_retryDelayMs = retryDelayMs;
}

bool StopCoordinator::start(qint64 trainId,
                            const QList<ActiveAgentLaunch>& launches,
                            const AgentRegistry& registry,
                            Send send,
                            Finish finish,
                            QString* error)
{
    if (active())
    {
        if (error)
            *error
                = QStringLiteral("A software stop operation is already active");
        return false;
    }
    for (const auto& launch : launches)
        if (!registry.online(launch.hostId))
        {
            if (error)
                *error = QStringLiteral("Launch Agent for host %1 is offline")
                             .arg(launch.hostId);
            return false;
        }

    m_send = std::move(send);
    m_finish = std::move(finish);
    if (launches.isEmpty())
    {
        complete({true, ControlStatus::Ok, QStringLiteral("Accepted")});
        return true;
    }

    const auto expires
        = QDateTime::currentDateTimeUtc().addMSecs(m_acknowledgementTimeoutMs);

    // Cancel the exact launch command previously accepted by each host.
    for (const auto& launch : launches)
    {
        const auto* session = registry.online(launch.hostId);
        auto request = AgentProtocol::makeMessage(
            QStringLiteral("launch.cancel"),
            QJsonObject{{"launchCommandId", launch.launchCommandId},
                        {"trainId", double(trainId)},
                        {"hostId", double(launch.hostId)}});
        request.sessionId = session->sessionId;
        request.expiresAtUtc = expires;
        m_pending.insert(request.messageId,
                         PendingHost{launch.hostId,
                                     session->peer,
                                     launch.launchCommandId,
                                     request,
                                     false});
    }
    for (const auto& pending : std::as_const(m_pending))
        m_send(pending.peer, pending.request);
    m_retryTimer.start(m_retryDelayMs);
    m_timeoutTimer.start(m_acknowledgementTimeoutMs);
    return true;
}

bool StopCoordinator::handle(const AgentProtocol::Message& message)
{
    if (message.type != QStringLiteral("launch.cancel.ack"))
        return false;
    auto iterator = m_pending.find(message.correlationId);
    if (iterator == m_pending.end())
        return false;
    if (qint64(message.body.value("hostId").toDouble(-1)) != iterator->hostId
        || message.body.value("launchCommandId").toString()
               != iterator->launchCommandId)
        return true;
    if (!message.body.value("accepted").toBool())
    {
        abort(ControlStatus::Conflict,
              message.body.value("message").toString(QStringLiteral(
                  "Launch Agent rejected software cancellation")));
        return true;
    }
    iterator->accepted = true;
    for (const auto& pending : std::as_const(m_pending))
        if (!pending.accepted)
            return true;
    complete({true, ControlStatus::Ok, QStringLiteral("Accepted")});
    return true;
}

void StopCoordinator::abort(int status, const QString& reason)
{
    if (!active())
        return;
    complete({false, status, reason});
}

void StopCoordinator::reset()
{
    m_retryTimer.stop();
    m_timeoutTimer.stop();
    m_pending.clear();
    m_send = {};
    m_finish = {};
}

bool StopCoordinator::active() const
{
    return !m_pending.isEmpty() || bool(m_finish);
}

void StopCoordinator::retry()
{
    // Retries preserve message IDs and therefore remain idempotent on the
    // Agent.
    for (const auto& pending : std::as_const(m_pending))
        if (!pending.accepted)
            m_send(pending.peer, pending.request);
}

void StopCoordinator::complete(StopCoordinationResult result)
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
