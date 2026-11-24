#pragma once

#include <QTcpSocket>
#include <QTimer>
#include <agent_protocol/frame_codec.hpp>
#include <launch_agent/agent_config.hpp>
#include <launch_agent/launch_executor.hpp>

namespace TengdenSimulator::LaunchAgent {

class ConnectionClient final : public QObject
{
    Q_OBJECT
public:
    explicit ConnectionClient(AgentConfig config, QObject* parent = nullptr);
    ~ConnectionClient() override
    {
        m_socket.disconnect(this);
        m_socket.abort();
    }
    void start();

signals:
    void reconnectScheduled(int delayMs);
    void connectionStateChanged(const QString& state);
    void launchBatchAccepted(const QString& commandId,
                             const QJsonArray& tasks);
    void softwareStatusChanged(const QJsonObject& status);
    void launchCommandFinished(const QString& commandId);

private:
    void connectNow();
    void scheduleReconnect();
    void send(AgentProtocol::Message message);
    void readFrames();
    void handle(const AgentProtocol::Message& message);
    void heartbeat();
    void status(QJsonObject body);

    AgentConfig m_config;
    QTcpSocket m_socket;
    AgentProtocol::FrameDecoder m_decoder;
    LaunchExecutor m_executor;
    QTimer m_reconnectTimer;
    QTimer m_connectTimer;
    QTimer m_handshakeTimer;
    QTimer m_heartbeatTimer;
    QString m_instanceId;
    QString m_helloMessageId;
    QString m_sessionId;
    qint64 m_sequence = 0;
};

}  // namespace TengdenSimulator::LaunchAgent
