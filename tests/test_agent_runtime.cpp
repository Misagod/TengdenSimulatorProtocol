#include <qt_windows.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QProcess>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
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
        manager->launch("command");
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
        QVERIFY2(manager->validate(tasks, &error), qPrintable(error));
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
        manager.launch("cancel-command");
        QTRY_VERIFY_WITH_TIMEOUT(hasState(statuses, QStringLiteral("running")),
                                 3000);
        QVERIFY2(manager.cancel("cancel-command", &error), qPrintable(error));
        QVERIFY(hasState(statuses, QStringLiteral("stopped")));
        QVERIFY(!manager.busy());
    }

    void cancellationTracksAndStopsChildProcessTree()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        const auto childPidFile = directory.filePath("child-pid.txt");
        const QJsonArray tasks{
            QJsonObject{{"softwareId", 4003},
                        {"path", helper},
                        {"arguments",
                         QStringLiteral("spawn-child \"") + childPidFile
                             + QStringLiteral("\"")}}};
        WindowsProcessManager manager;
        QSignalSpy statuses(&manager, &WindowsProcessManager::statusChanged);
        QString error;
        QVERIFY2(manager.reserve("process-tree", tasks, &error),
                 qPrintable(error));
        manager.launch("process-tree");
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(childPidFile), 3000);

        QFile pidFile(childPidFile);
        QVERIFY(pidFile.open(QIODevice::ReadOnly));
        const auto childPid = pidFile.readAll().trimmed().toULong();
        QVERIFY(childPid != 0);
        const auto child = OpenProcess(SYNCHRONIZE, FALSE, DWORD(childPid));
        QVERIFY(child != nullptr);

        QTest::qWait(500);
        QVERIFY(manager.busy());
        QVERIFY(!hasState(statuses, QStringLiteral("exited")));
        QVERIFY2(manager.cancel("process-tree", &error), qPrintable(error));
        QCOMPARE(WaitForSingleObject(child, 3000), DWORD(WAIT_OBJECT_0));
        CloseHandle(child);
        QVERIFY(hasState(statuses, QStringLiteral("stopping")));
        QVERIFY(hasState(statuses, QStringLiteral("stopped")));
        QVERIFY(!manager.busy());
    }

    void sharesSoftwareAcrossBatchesAndEnforcesBatchLimit()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        const auto firstPath = directory.filePath("first.exe");
        const auto secondPath = directory.filePath("second.exe");
        QVERIFY(QFile::copy(helper, firstPath));
        QVERIFY(QFile::copy(helper, secondPath));
        WindowsProcessManager manager(2);
        QString error;
        const QJsonArray first{QJsonObject{{"softwareId", 4001},
                                           {"path", firstPath},
                                           {"arguments", ""}}};
        QVERIFY2(manager.reserve("one", first, &error), qPrintable(error));
        QVERIFY2(manager.reserve(
                     "two",
                     {QJsonObject{{"softwareId", 4001},
                                  {"path", firstPath},
                                  {"arguments", ""}}},
                     &error),
                 qPrintable(error));
        QCOMPARE(manager.activeCommandIds(), QStringList({"one", "two"}));
        QVERIFY(!manager.reserve(
            "three",
            {QJsonObject{{"softwareId", 4003},
                         {"path", secondPath},
                         {"arguments", ""}}},
            &error));
        QVERIFY(manager.cancel("one", &error));
        QVERIFY(manager.cancel("two", &error));
        QVERIFY(!manager.busy());
    }

    void rejectsDuplicatesOnlyWithinOneBatch()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        const auto firstPath = directory.filePath("first.exe");
        const auto secondPath = directory.filePath("second.exe");
        QVERIFY(QFile::copy(helper, firstPath));
        QVERIFY(QFile::copy(helper, secondPath));
        WindowsProcessManager manager;
        QString error;
        QVERIFY(!manager.validate(
            {QJsonObject{{"softwareId", 4001},
                         {"path", firstPath},
                         {"arguments", ""}},
             QJsonObject{{"softwareId", 4001},
                         {"path", secondPath},
                         {"arguments", ""}}},
            &error));
        QVERIFY(!manager.validate(
            {QJsonObject{{"softwareId", 4001},
                         {"path", firstPath},
                         {"arguments", ""}},
             QJsonObject{{"softwareId", 4002},
                         {"path", firstPath},
                         {"arguments", ""}}},
            &error));
    }

    void acceptsSoftwareAlreadyRunningOutsideAgent()
    {
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        QProcess external;
        external.start(helper, {});
        QVERIFY(external.waitForStarted(3000));

        WindowsProcessManager manager;
        QString error;
        const QJsonArray tasks{QJsonObject{{"softwareId", 4001},
                                           {"path", helper},
                                           {"arguments", ""}}};
        QVERIFY2(manager.reserve("managed", tasks, &error), qPrintable(error));
        manager.launch("managed");
        QVERIFY2(manager.cancel("managed", &error), qPrintable(error));
        QCOMPARE(external.state(), QProcess::Running);
        external.kill();
        QVERIFY(external.waitForFinished(3000));
    }

    void executorRunsAndCancelsMultipleBatchesIndependently()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        const auto firstPath = directory.filePath("first.exe");
        QVERIFY(QFile::copy(helper, firstPath));
        LaunchExecutor executor(2);
        AgentProtocol::Message firstResponse;
        auto first = launchRequest(4001, firstPath);
        QVERIFY(executor.handle(first, &firstResponse));
        QVERIFY(firstResponse.body.value("accepted").toBool());
        AgentProtocol::Message secondResponse;
        auto second = launchRequest(4001, firstPath);
        QVERIFY(executor.handle(second, &secondResponse));
        QVERIFY(secondResponse.body.value("accepted").toBool());
        QCOMPARE(executor.activeLaunchCommandIds().size(), 2);
        QVERIFY(executor.statusSnapshot().isEmpty());

        AgentProtocol::Message commitResponse;
        QVERIFY(executor.handle(commitRequest(first.messageId),
                                &commitResponse));
        QVERIFY(commitResponse.body.value("accepted").toBool());
        QVERIFY(executor.handle(commitRequest(second.messageId),
                                &commitResponse));
        QVERIFY(commitResponse.body.value("accepted").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(executor.activeLaunchCommandIds().size(),
                                  2,
                                  3000);
        QTRY_COMPARE_WITH_TIMEOUT(executor.statusSnapshot().size(), 2, 3000);

        AgentProtocol::Message cancelResponse;
        auto cancel = makeMessage(
            QStringLiteral("launch.cancel"),
            QJsonObject{{"launchCommandId", first.messageId}});
        cancel.sessionId = QStringLiteral("session");
        cancel.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        QVERIFY(executor.handle(cancel, &cancelResponse));
        QVERIFY(cancelResponse.body.value("accepted").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(executor.activeLaunchCommandIds(),
                                  QStringList({second.messageId}),
                                  3000);

        auto unknown = makeMessage(
            QStringLiteral("launch.cancel"),
            QJsonObject{{"launchCommandId", "unknown"}});
        unknown.sessionId = QStringLiteral("session");
        unknown.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        QVERIFY(executor.handle(unknown, &cancelResponse));
        QVERIFY(!cancelResponse.body.value("accepted").toBool());

        cancel = makeMessage(
            QStringLiteral("launch.cancel"),
            QJsonObject{{"launchCommandId", second.messageId}});
        cancel.sessionId = QStringLiteral("session");
        cancel.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        QVERIFY(executor.handle(cancel, &cancelResponse));
        QVERIFY(cancelResponse.body.value("accepted").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(executor.activeLaunchCommandIds().isEmpty(),
                                 3000);
    }

    void naturallyExitedBatchBecomesInactive()
    {
        const auto helper = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/tengden_process_helper.exe");
        LaunchExecutor executor;
        QSignalSpy statuses(&executor, &LaunchExecutor::softwareStatus);
        AgentProtocol::Message response;
        auto request = launchRequest(4010, helper, QStringLiteral("50"));
        QVERIFY(executor.handle(request, &response));
        QVERIFY(response.body.value("accepted").toBool());
        QVERIFY(executor.handle(commitRequest(request.messageId), &response));
        QVERIFY(response.body.value("accepted").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(hasState(statuses, QStringLiteral("exited")),
                                 3000);
        QVERIFY(executor.activeLaunchCommandIds().isEmpty());
        QVERIFY(executor.statusSnapshot().isEmpty());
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
        QSignalSpy connectionStates(
            &client, &ConnectionClient::connectionStateChanged);
        const auto hasConnectionState = [&connectionStates](
                                            const QString& expected) {
            for (const auto& arguments : connectionStates)
                if (!arguments.isEmpty()
                    && arguments.first().toString() == expected)
                    return true;
            return false;
        };
        client.start();
        QVERIFY(hasConnectionState(QStringLiteral("connecting")));
        QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(
            hasConnectionState(QStringLiteral("handshaking")), 3000);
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
        const auto capabilities = hello.body.value("capabilities").toArray();
        QVERIFY(capabilities.contains(QStringLiteral("launch-transaction-v3")));
        QVERIFY(capabilities.contains(QStringLiteral("cancel-v2")));
        QVERIFY(capabilities.contains(QStringLiteral("status-v2")));

        auto ack = makeMessage(
            QStringLiteral("hello.ack"),
            QJsonObject{{"hostId", 3001}, {"heartbeatIntervalMs", 50}});
        ack.correlationId = hello.messageId;
        ack.sessionId = QStringLiteral("session-1");
        received.clear();
        socket->write(frame(encodeMessage(ack)));
        socket->flush();
        QTRY_VERIFY_WITH_TIMEOUT(
            hasConnectionState(QStringLiteral("online")), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!received.isEmpty(), 3000);
        frames = decoder.append(received, &error);
        QVERIFY(!frames.isEmpty());
        Message heartbeat;
        QVERIFY2(decodeMessage(frames.first(), &heartbeat, &error),
                 qPrintable(error));
        QCOMPARE(heartbeat.type, QStringLiteral("heartbeat"));
        QCOMPARE(heartbeat.sessionId, QStringLiteral("session-1"));
        QVERIFY(heartbeat.body.value("activeLaunchCommandIds")
                    .toArray()
                    .isEmpty());
        QVERIFY(!heartbeat.body.contains("trainId"));

        QElapsedTimer reconnectElapsed;
        reconnectElapsed.start();
        socket->abort();
        QTRY_VERIFY_WITH_TIMEOUT(
            hasConnectionState(QStringLiteral("reconnecting")), 1000);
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
    static AgentProtocol::Message launchRequest(
        qint64 softwareId,
        const QString& path,
        const QString& arguments = {})
    {
        auto request = makeMessage(
            QStringLiteral("launch.prepare"),
            QJsonObject{{"tasks",
                         QJsonArray{QJsonObject{{"softwareId",
                                                double(softwareId)},
                                               {"path", path},
                                               {"arguments", arguments}}}}});
        request.sessionId = QStringLiteral("session");
        request.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        return request;
    }

    static AgentProtocol::Message commitRequest(const QString& commandId)
    {
        auto request = makeMessage(
            QStringLiteral("launch.commit"),
            QJsonObject{{"launchCommandId", commandId}});
        request.sessionId = QStringLiteral("session");
        request.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        return request;
    }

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
