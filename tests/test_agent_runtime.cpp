#include <qt_windows.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>
#include <agent_protocol/message_codec.hpp>
#include <launch_agent/connection_client.hpp>
#include <launch_agent/windows_process_manager.hpp>

using namespace TengdenSimulator;
using namespace TengdenSimulator::AgentProtocol;
using namespace TengdenSimulator::LaunchAgent;

class AgentRuntimeTest final : public QObject
{
    Q_OBJECT
private slots:
    void processIsStartedAndKilledWithJob()
    {
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        QVERIFY2(QFileInfo::exists(helper), qPrintable(helper));
        const QJsonArray tasks{QJsonObject{{"softwareId", 4001},
                                           {"path", helper},
                                           {"arguments", ""}}};
        auto* manager = new WindowsProcessManager;
        QSignalSpy statuses(manager, &WindowsProcessManager::statusChanged);
        QString error;
        QVERIFY2(manager->reserve("command", tasks, &error), qPrintable(error));
        manager->launch("command", 123, 3001);
        QTRY_VERIFY_WITH_TIMEOUT(hasState(statuses, QStringLiteral("running")),
                                 3000);
        DWORD pid = 0;
        for (const auto& call : statuses)
        {
            const auto status = call.first().toJsonObject();
            if (status.value("state").toString() == QStringLiteral("running"))
                pid = DWORD(status.value("pid").toInt());
        }
        QVERIFY(pid != 0);
        const auto process = OpenProcess(SYNCHRONIZE, FALSE, pid);
        QVERIFY(process != nullptr);
        QVERIFY(!manager->validate(tasks, &error));
        delete manager;
        QCOMPARE(WaitForSingleObject(process, 3000), DWORD(WAIT_OBJECT_0));
        CloseHandle(process);
    }

    void cancellationWaitsForProcessExit()
    {
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        const QJsonArray tasks{QJsonObject{{"softwareId", 4002},
                                           {"path", helper},
                                           {"arguments", ""}}};
        WindowsProcessManager manager;
        QSignalSpy statuses(&manager,
                            &WindowsProcessManager::statusChanged);
        QString error;
        QVERIFY2(manager.reserve("cancel-command", tasks, &error),
                 qPrintable(error));
        manager.launch("cancel-command", 123, 3001);
        QTRY_VERIFY_WITH_TIMEOUT(hasState(statuses, QStringLiteral("running")),
                                 3000);
        QVERIFY2(manager.cancel("cancel-command", &error), qPrintable(error));
        QVERIFY(hasState(statuses, QStringLiteral("stopped")));
        QVERIFY(!manager.busy());
    }

    void clientHandshakesAndStartsHeartbeat()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        AgentConfig config;
        config.hostId = 3001;
        config.serverHost = QStringLiteral("127.0.0.1");
        config.serverPort = server.serverPort();
        config.connectTimeoutMs = 1000;
        ConnectionClient client(config);
        client.start();
        QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
        auto* socket = server.nextPendingConnection();
        QVERIFY(socket);
        QByteArray received = socket->readAll();
        QObject readGuard;
        connect(socket,
                &QTcpSocket::readyRead,
                &readGuard,
                [socket, &received] {
                    received += socket->readAll();
                });
        QTRY_VERIFY_WITH_TIMEOUT(!received.isEmpty(), 3000);
        FrameDecoder decoder;
        QString error;
        auto frames = decoder.append(received, &error);
        QCOMPARE(frames.size(), 1);
        Message hello;
        QVERIFY2(decodeMessage(frames.takeFirst(), &hello, &error),
                 qPrintable(error));
        QCOMPARE(hello.type, QStringLiteral("hello"));
        QCOMPARE(hello.body.value("hostId").toInt(), 3001);

        auto ack = makeMessage(
            QStringLiteral("hello.ack"),
            QJsonObject{{"hostId", 3001}, {"heartbeatIntervalMs", 50}});
        ack.correlationId = hello.messageId;
        ack.sessionId = QStringLiteral("session-1");
        received.clear();
        socket->write(frame(encodeMessage(ack)));
        socket->flush();
        QTRY_VERIFY_WITH_TIMEOUT(!received.isEmpty(), 3000);
        frames = decoder.append(received, &error);
        QVERIFY(!frames.isEmpty());
        Message heartbeat;
        QVERIFY2(decodeMessage(frames.first(), &heartbeat, &error),
                 qPrintable(error));
        QCOMPARE(heartbeat.type, QStringLiteral("heartbeat"));
        QCOMPARE(heartbeat.sessionId, QStringLiteral("session-1"));

        QElapsedTimer reconnectElapsed;
        reconnectElapsed.start();
        socket->abort();
        QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 2500);
        QVERIFY(reconnectElapsed.elapsed() >= 800);
        QVERIFY(reconnectElapsed.elapsed() < 2500);
        server.nextPendingConnection()->abort();
    }

    void failedConnectionRetriesAfterOneSecond()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const auto port = server.serverPort();
        server.close();

        AgentConfig config;
        config.hostId = 3001;
        config.serverHost = QStringLiteral("127.0.0.1");
        config.serverPort = port;
        config.connectTimeoutMs = 500;
        ConnectionClient client(config);
        QSignalSpy reconnects(&client, &ConnectionClient::reconnectScheduled);
        client.start();

        QTRY_COMPARE_WITH_TIMEOUT(reconnects.size(), 1, 1000);
        QCOMPARE(reconnects.first().first().toInt(), 1000);
        QVERIFY(server.listen(QHostAddress::LocalHost, port));
        QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 2500);
        server.nextPendingConnection()->abort();
    }

private:
    static bool hasState(const QSignalSpy& spy, const QString& state)
    {
        for (const auto& call : spy)
            if (call.first().toJsonObject().value("state").toString() == state)
                return true;
        return false;
    }
};

QTEST_GUILESS_MAIN(AgentRuntimeTest)
#include "test_agent_runtime.moc"
