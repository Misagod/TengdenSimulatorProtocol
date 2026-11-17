#pragma once

#include <QHash>
#include <QObject>
#include <QTimer>
#include <agent_control/agent_registry.hpp>
#include <agent_control/launch_coordinator.hpp>
#include <core/control_status.hpp>
#include <functional>

namespace TengdenSimulator {

struct StopCoordinationResult
{
    bool accepted = false;
    int status = ControlStatus::InternalServerError;
    QString message;
};

class StopCoordinator final : public QObject
{
    Q_OBJECT
public:
    using Send = std::function<void(const QString& peer,
                                    const AgentProtocol::Message& message)>;
    using Finish = std::function<void(StopCoordinationResult result)>;

    explicit StopCoordinator(QObject* parent = nullptr);

    void configure(int acknowledgementTimeoutMs, int retryDelayMs);
    bool start(qint64 trainId,
               const QList<ActiveAgentLaunch>& launches,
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
        QString launchCommandId;
        AgentProtocol::Message request;
        bool accepted = false;
    };

    void retry();
    void complete(StopCoordinationResult result);

    int m_acknowledgementTimeoutMs = 3000;
    int m_retryDelayMs = 1000;
    QTimer m_retryTimer;
    QTimer m_timeoutTimer;
    QHash<QString, PendingHost> m_pending;
    Send m_send;
    Finish m_finish;
};

}  // namespace TengdenSimulator
