#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <agent_control/agent_registry.hpp>
#include <agent_control/launch_plan.hpp>
#include <core/control_status.hpp>
#include <functional>

namespace TengdenSimulator {

struct ActiveAgentLaunch
{
    qint64 hostId = 0;
    QString launchCommandId;
};

struct LaunchCoordinationResult
{
    bool accepted = false;
    int status = ControlStatus::InternalServerError;
    QString message;
    QList<ActiveAgentLaunch> launches;
};

class LaunchCoordinator final : public QObject
{
    Q_OBJECT
public:
    using Send = std::function<void(const QString& peer,
                                    const AgentProtocol::Message& message)>;
    using Finish = std::function<void(LaunchCoordinationResult result)>;

    explicit LaunchCoordinator(QObject* parent = nullptr);

    void configure(int acknowledgementTimeoutMs,
                   int retryDelayMs,
                   qsizetype maximumFrameBytes = 1024 * 1024);
    bool hostsOnline(const LaunchPlan& plan,
                     const AgentRegistry& registry,
                     QString* error) const;
    bool start(const LaunchPlan& plan,
               const AgentRegistry& registry,
               Send send,
               Finish finish,
               QString* error);
    bool handle(const AgentProtocol::Message& message);
    void abort(int status, const QString& reason);
    void reset();
    bool active() const;

private:
    struct PendingHost
    {
        qint64 hostId = 0;
        QString peer;
        AgentProtocol::Message request;
        bool accepted = false;
    };

    void retry();
    void complete(LaunchCoordinationResult result);
    void cancelAccepted();

    int m_acknowledgementTimeoutMs = 3000;
    int m_retryDelayMs = 1000;
    qsizetype m_maximumFrameBytes = 1024 * 1024;
    QTimer m_retryTimer;
    QTimer m_timeoutTimer;
    QHash<QString, PendingHost> m_pending;
    Send m_send;
    Finish m_finish;
};

}  // namespace TengdenSimulator
