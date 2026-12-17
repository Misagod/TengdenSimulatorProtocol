#include <QJsonArray>
#include <agent_control/launch_coordinator.hpp>
#include <agent_protocol/message_codec.hpp>

namespace TengdenSimulator {
namespace {

QJsonObject requestBody(const HostLaunchBatch& batch)
{
    QJsonArray tasks;
    for (const auto& task : batch.tasks)
        tasks.append(QJsonObject{{"softwareId", double(task.softwareId)},
                                 {"path", task.path},
                                 {"arguments", task.arguments}});
    return {{"tasks", tasks}};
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

    m_phase = Phase::Preparing;
    m_rejectionReason.clear();

    // Build one idempotent prepare command per host before sending any command.
    for (auto iterator = plan.hosts.cbegin(); iterator != plan.hosts.cend();
         ++iterator)
    {
        const auto* session = registry.online(iterator.key());
        auto request
            = AgentProtocol::makeMessage(QStringLiteral("launch.prepare"),
                                         requestBody(iterator.value()));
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
            PendingHost{iterator.key(), session->peer, request});
    }
    for (const auto& pending : std::as_const(m_pending))
        m_send(pending.peer, pending.prepareRequest);
    m_retryTimer.start(m_retryDelayMs);
    m_timeoutTimer.start(m_acknowledgementTimeoutMs);
    return true;
}

bool LaunchCoordinator::handle(const AgentProtocol::Message& message)
{
    const auto prepareAck = message.type == QStringLiteral("launch.prepare.ack");
    const auto commitAck = message.type == QStringLiteral("launch.commit.ack");
    if (!prepareAck && !commitAck)
        return false;

    auto iterator = m_pending.end();
    for (auto candidate = m_pending.begin(); candidate != m_pending.end();
         ++candidate)
    {
        const auto& request = prepareAck ? candidate->prepareRequest
                                         : candidate->commitRequest;
        if (request.messageId == message.correlationId)
        {
            iterator = candidate;
            break;
        }
    }
    if (iterator == m_pending.end()
        || (prepareAck && m_phase != Phase::Preparing)
        || (commitAck && m_phase != Phase::Committing))
        return false;
    const auto& request = prepareAck ? iterator->prepareRequest
                                     : iterator->commitRequest;
    if (message.sessionId != request.sessionId)
        return true;

    auto& state = prepareAck ? iterator->prepareState : iterator->commitState;
    if (state != AckState::Pending)
        return true;
    if (message.body.value("accepted").toBool())
        state = AckState::Accepted;
    else
    {
        state = AckState::Rejected;
        if (m_rejectionReason.isEmpty())
            m_rejectionReason = message.body.value("message").toString(
                QStringLiteral("Launch Agent rejected the software batch"));
    }

    for (const auto& pending : std::as_const(m_pending))
    {
        const auto pendingState = prepareAck ? pending.prepareState
                                             : pending.commitState;
        if (pendingState == AckState::Pending)
            return true;
    }

    for (const auto& pending : std::as_const(m_pending))
    {
        const auto pendingState = prepareAck ? pending.prepareState
                                             : pending.commitState;
        if (pendingState == AckState::Rejected)
        {
            abort(ControlStatus::Conflict, m_rejectionReason);
            return true;
        }
    }

    if (prepareAck)
    {
        beginCommit();
        return true;
    }

    LaunchCoordinationResult result{true,
                                    ControlStatus::Ok,
                                    QStringLiteral("Accepted")};
    for (const auto& pending : std::as_const(m_pending))
        result.launches.append(
            {pending.hostId, pending.prepareRequest.messageId});
    complete(std::move(result));
    return true;
}

void LaunchCoordinator::abort(int status, const QString& reason)
{
    if (!active())
        return;
    cancelAll();
    complete({false, status, reason});
}

void LaunchCoordinator::reset()
{
    m_retryTimer.stop();
    m_timeoutTimer.stop();
    m_finish = {};
    m_send = {};
    m_pending.clear();
    m_phase = Phase::Preparing;
    m_rejectionReason.clear();
}

bool LaunchCoordinator::active() const
{
    return !m_pending.isEmpty() || bool(m_finish);
}

void LaunchCoordinator::retry()
{
    // Reuse message IDs so an Agent can return its cached acknowledgement.
    for (const auto& pending : std::as_const(m_pending))
        if (m_phase == Phase::Preparing
            && pending.prepareState == AckState::Pending)
            m_send(pending.peer, pending.prepareRequest);
        else if (m_phase == Phase::Committing
                 && pending.commitState == AckState::Pending)
            m_send(pending.peer, pending.commitRequest);
    m_retryTimer.start(m_retryDelayMs);
}

void LaunchCoordinator::beginCommit()
{
    m_phase = Phase::Committing;
    m_retryTimer.stop();
    m_timeoutTimer.stop();
    const auto expires
        = QDateTime::currentDateTimeUtc().addMSecs(m_acknowledgementTimeoutMs);
    for (auto& pending : m_pending)
    {
        pending.commitRequest = AgentProtocol::makeMessage(
            QStringLiteral("launch.commit"),
            QJsonObject{{"launchCommandId",
                         pending.prepareRequest.messageId}});
        pending.commitRequest.sessionId = pending.prepareRequest.sessionId;
        pending.commitRequest.expiresAtUtc = expires;
        m_send(pending.peer, pending.commitRequest);
    }
    m_retryTimer.start(m_retryDelayMs);
    m_timeoutTimer.start(m_acknowledgementTimeoutMs);
}

void LaunchCoordinator::cancelAll()
{
    for (const auto& pending : std::as_const(m_pending))
    {
        auto cancel = AgentProtocol::makeMessage(
            QStringLiteral("launch.cancel"),
            QJsonObject{{"launchCommandId",
                         pending.prepareRequest.messageId}});
        cancel.sessionId = pending.prepareRequest.sessionId;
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
