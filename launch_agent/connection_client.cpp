#include <QCoreApplication>
#include <QDebug>
#include <QHostInfo>
#include <QJsonArray>
#include <QNetworkProxy>
#include <QUuid>
#include <agent_protocol/message_codec.hpp>
#include <launch_agent/connection_client.hpp>

namespace TengdenSimulator::LaunchAgent {
namespace {
constexpr int ReconnectIntervalMs = 1000;
}

ConnectionClient::ConnectionClient(AgentConfig config, QObject* parent)
    : QObject(parent),
      m_config(std::move(config)),
      m_decoder(m_config.maxFrameBytes),
      m_executor(m_config.maxConcurrentLaunches)
{
    m_socket.setProxy(QNetworkProxy::NoProxy);
    m_reconnectTimer.setSingleShot(true);
    m_connectTimer.setSingleShot(true);
    m_handshakeTimer.setSingleShot(true);
    connect(&m_reconnectTimer,
            &QTimer::timeout,
            this,
            &ConnectionClient::connectNow);
    connect(&m_connectTimer, &QTimer::timeout, &m_socket, &QTcpSocket::abort);
    connect(&m_handshakeTimer, &QTimer::timeout, this, [this] {
        if (!m_sessionId.isEmpty()
            || m_socket.state() != QAbstractSocket::ConnectedState)
            return;
        qWarning().noquote()
            << QStringLiteral("Handshake timed out after %1 ms; reconnecting")
                   .arg(m_config.connectTimeoutMs);
        m_socket.abort();
    });
    connect(&m_heartbeatTimer,
            &QTimer::timeout,
            this,
            &ConnectionClient::heartbeat);
    connect(&m_socket, &QTcpSocket::connected, this, [this] {
        m_connectTimer.stop();
        qInfo().noquote() << QStringLiteral("TCP connected: peer=%1:%2")
                                 .arg(m_socket.peerAddress().toString())
                                 .arg(m_socket.peerPort());
        m_instanceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_sessionId.clear();
        m_sequence = 0;
        emit connectionStateChanged(QStringLiteral("handshaking"));
        auto hello = AgentProtocol::makeMessage(
            QStringLiteral("hello"),
            QJsonObject{{"hostId", double(m_config.hostId)},
                        {"agentInstanceId", m_instanceId},
                        {"agentVersion", QStringLiteral("0.8.0")},
                        {"hostname", QHostInfo::localHostName()},
                        {"capabilities",
                         QJsonArray{QStringLiteral("launch-transaction-v3"),
                                    QStringLiteral("cancel-v2"),
                                    QStringLiteral("status-v2")}}});
        m_helloMessageId = hello.messageId;
        send(std::move(hello));
        m_handshakeTimer.start(m_config.connectTimeoutMs);
        qInfo().noquote() << QStringLiteral(
                                 "Handshake hello sent: hostId=%1 messageId=%2")
                                 .arg(m_config.hostId)
                                 .arg(m_helloMessageId);
    });
    connect(&m_socket,
            &QTcpSocket::readyRead,
            this,
            &ConnectionClient::readFrames);
    connect(&m_socket,
            &QTcpSocket::stateChanged,
            this,
            [this](QAbstractSocket::SocketState state) {
                if (state != QAbstractSocket::UnconnectedState)
                    return;
                m_connectTimer.stop();
                m_handshakeTimer.stop();
                m_heartbeatTimer.stop();
                m_sessionId.clear();
                m_decoder.reset();
                emit connectionStateChanged(QStringLiteral("reconnecting"));
                qInfo().noquote()
                    << QStringLiteral("TCP disconnected: server=%1:%2")
                           .arg(m_config.serverHost)
                           .arg(m_config.serverPort);
                scheduleReconnect();
            });
    connect(&m_socket,
            &QTcpSocket::errorOccurred,
            this,
            [this](QAbstractSocket::SocketError) {
                qWarning().noquote()
                    << QStringLiteral("TCP error: server=%1:%2 reason=%3")
                           .arg(m_config.serverHost)
                           .arg(m_config.serverPort)
                           .arg(m_socket.errorString());
            });
    connect(&m_executor,
            &LaunchExecutor::softwareStatus,
            this,
            &ConnectionClient::status);
    connect(&m_executor,
            &LaunchExecutor::softwareStatus,
            this,
            &ConnectionClient::softwareStatusChanged);
    connect(&m_executor,
            &LaunchExecutor::launchBatchAccepted,
            this,
            &ConnectionClient::launchBatchAccepted);
    connect(&m_executor,
            &LaunchExecutor::launchCommandFinished,
            this,
            &ConnectionClient::launchCommandFinished);
}

void ConnectionClient::start()
{
    connectNow();
}

void ConnectionClient::connectNow()
{
    if (m_socket.state() != QAbstractSocket::UnconnectedState)
        return;
    qInfo().noquote() << QStringLiteral("Connecting to Protocol: %1:%2")
                             .arg(m_config.serverHost)
                             .arg(m_config.serverPort);
    emit connectionStateChanged(QStringLiteral("connecting"));
    m_socket.connectToHost(m_config.serverHost, m_config.serverPort);
    m_connectTimer.start(m_config.connectTimeoutMs);
}

void ConnectionClient::scheduleReconnect()
{
    if (m_reconnectTimer.isActive())
        return;
    m_reconnectTimer.start(ReconnectIntervalMs);
    qInfo().noquote() << QStringLiteral("Reconnect scheduled in %1 ms")
                             .arg(ReconnectIntervalMs);
    emit reconnectScheduled(ReconnectIntervalMs);
}

void ConnectionClient::send(AgentProtocol::Message message)
{
    if (m_socket.state() != QAbstractSocket::ConnectedState)
        return;
    m_socket.write(AgentProtocol::frame(AgentProtocol::encodeMessage(message)));
}

void ConnectionClient::readFrames()
{
    QString error;
    const auto frames = m_decoder.append(m_socket.readAll(), &error);
    if (m_decoder.failed())
    {
        qWarning().noquote() << error;
        m_socket.abort();
        return;
    }
    for (const auto& bytes : frames)
    {
        AgentProtocol::Message message;
        if (!AgentProtocol::decodeMessage(bytes, &message, &error))
        {
            qWarning().noquote() << error;
            continue;
        }
        handle(message);
    }
}

void ConnectionClient::handle(const AgentProtocol::Message& message)
{
    if (message.type == QStringLiteral("hello.ack"))
    {
        if (!m_sessionId.isEmpty() || message.correlationId != m_helloMessageId)
            return;
        m_sessionId = message.sessionId;
        m_handshakeTimer.stop();
        const auto heartbeatIntervalMs
            = message.body.value("heartbeatIntervalMs").toInt(3000);
        m_heartbeatTimer.start(heartbeatIntervalMs);
        emit connectionStateChanged(QStringLiteral("online"));
        qInfo().noquote() << QStringLiteral(
                                 "Handshake completed: hostId=%1 sessionId=%2 "
                                 "heartbeatIntervalMs=%3")
                                 .arg(m_config.hostId)
                                 .arg(m_sessionId)
                                 .arg(heartbeatIntervalMs);
        heartbeat();
        return;
    }
    if (m_sessionId.isEmpty() || message.sessionId != m_sessionId)
        return;
    AgentProtocol::Message response;
    if (m_executor.handle(message, &response))
        send(std::move(response));
}

void ConnectionClient::heartbeat()
{
    if (m_sessionId.isEmpty())
        return;
    QJsonArray activeLaunchCommandIds;
    for (const auto& commandId : m_executor.activeLaunchCommandIds())
        activeLaunchCommandIds.append(commandId);
    auto message = AgentProtocol::makeMessage(
        QStringLiteral("heartbeat"),
        QJsonObject{{"sequence", double(++m_sequence)},
                    {"activeLaunchCommandIds", activeLaunchCommandIds},
                    {"software", m_executor.statusSnapshot()}});
    message.sessionId = m_sessionId;
    send(std::move(message));
    if (m_sequence == 1 || m_sequence % 20 == 0)
        qInfo().noquote() << QStringLiteral(
                                 "Heartbeat sent: hostId=%1 sequence=%2 "
                                 "launchCount=%3 softwareCount=%4")
                                 .arg(m_config.hostId)
                                 .arg(m_sequence)
                                 .arg(activeLaunchCommandIds.size())
                                 .arg(m_executor.statusSnapshot().size());
}

void ConnectionClient::status(QJsonObject body)
{
    if (m_sessionId.isEmpty())
        return;
    body.insert("sequence", double(++m_sequence));
    auto message
        = AgentProtocol::makeMessage(QStringLiteral("software.status"), body);
    message.sessionId = m_sessionId;
    send(std::move(message));
}

}  // namespace TengdenSimulator::LaunchAgent
