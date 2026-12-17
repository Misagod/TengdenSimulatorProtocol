#include <QtTest>
#include <agent_control/agent_registry.hpp>
#include <agent_control/launch_coordinator.hpp>
#include <agent_control/launch_plan.hpp>
#include <agent_control/stop_coordinator.hpp>
#include <agent_protocol/message_codec.hpp>
#include <algorithm>
#include <core/control_status.hpp>
#include <core/request_validator.hpp>
#include <optional>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TengdenSimulator::AgentProtocol;
using namespace TestSupport;

namespace {

TrainControlRequest parsedPublish(const QJsonObject& publish)
{
    ControlRequest request;
    QString error;
    const auto valid
        = validateRequest(QStringLiteral("/trainControl"),
                          publish,
                          &request,
                          &error);
    Q_ASSERT_X(valid, "parsedPublish", qPrintable(error));
    return std::get<TrainControlRequest>(std::move(request));
}

}  // namespace

class AgentControlTest final : public QObject
{
    Q_OBJECT
private slots:
    void groupsAllPlanesByHost()
    {
        auto publish = validPublish();
        auto planes = publish.value("planes").toArray();
        auto other = planes.first().toObject();
        other.insert("planeId", 1002);
        other.insert("planeCode", "2");
        auto seats = other.value("seats").toArray();
        auto seat = seats.first().toObject();
        auto hosts = seat.value("hosts").toArray();
        auto host = hosts.first().toObject();
        host.insert("id", 3002);
        auto software = host.value("soft").toArray();
        auto soft = software.first().toObject();
        soft.insert("id", 4002);
        software[0] = soft;
        host.insert("soft", software);
        hosts[0] = host;
        seat.insert("hosts", hosts);
        seats[0] = seat;
        other.insert("seats", seats);
        planes.append(other);
        publish.insert("planes", planes);
        LaunchPlan plan;
        QString error;
        QVERIFY2(buildLaunchPlan(parsedPublish(publish), &plan, &error),
                 qPrintable(error));
        QCOMPARE(plan.hosts.size(), 2);
        QVERIFY(plan.hosts.value(3001).aircraft.has_value());
        QVERIFY(plan.hosts.value(3002).aircraft.has_value());
        QCOMPARE(plan.hosts.value(3001).aircraft->planeId, qint64(1001));
        QCOMPARE(plan.hosts.value(3002).aircraft->planeId, qint64(1002));
        QCOMPARE(plan.hosts.value(3001).tasks.size(), 2);
        QCOMPARE(plan.hosts.value(3001).tasks.first().seatId, 2001);
        QCOMPARE(plan.hosts.value(3001).tasks.first().owner,
                 LaunchTaskOwner::Aircraft);
        QCOMPARE(plan.hosts.value(3001).tasks.last().owner,
                 LaunchTaskOwner::EngineSeat);
        QCOMPARE(plan.hosts.value(3001).tasks.first().arguments,
                 QStringLiteral("-p 8080"));
        QCOMPARE(plan.hosts.value(3001).tasks.last().arguments,
                 QStringLiteral(
                     "-p 8080 --training-id 123 --scenario-url "
                     "\"http://127.0.0.1/scenario.zip\""));
    }

    void rejectsDuplicateSoftwareOnHost()
    {
        auto publish = validPublish();
        auto planes = publish.value("planes").toArray();
        auto plane = planes.first().toObject();
        auto seats = plane.value("seats").toArray();
        seats.append(seats.first());
        plane.insert("seats", seats);
        planes[0] = plane;
        publish.insert("planes", planes);
        LaunchPlan plan;
        QString error;
        QVERIFY(!buildLaunchPlan(parsedPublish(publish), &plan, &error));
        QVERIFY(error.contains(QStringLiteral("Duplicate")));
    }

    void rejectsDuplicateSoftwareAcrossAircraftAndEngineSeat()
    {
        auto publish = validPublish();
        auto engineSeat = publish.value("engineSeat").toObject();
        auto hosts = engineSeat.value("hosts").toArray();
        auto host = hosts.first().toObject();
        auto software = host.value("soft").toArray();
        auto soft = software.first().toObject();
        soft.insert("id", 4001);
        software[0] = soft;
        host.insert("soft", software);
        hosts[0] = host;
        engineSeat.insert("hosts", hosts);
        publish.insert("engineSeat", engineSeat);

        LaunchPlan plan;
        QString error;
        QVERIFY(!buildLaunchPlan(parsedPublish(publish), &plan, &error));
        QVERIFY(error.contains(QStringLiteral("softwareId")));
    }

    void rejectsDuplicateExecutablePathOnHost()
    {
        auto publish = validPublish();
        auto engineSeat = publish.value("engineSeat").toObject();
        auto hosts = engineSeat.value("hosts").toArray();
        auto host = hosts.first().toObject();
        auto software = host.value("soft").toArray();
        auto soft = software.first().toObject();
        soft.insert("path", QStringLiteral("c:\\app\\CONTROL.exe"));
        software[0] = soft;
        host.insert("soft", software);
        hosts[0] = host;
        engineSeat.insert("hosts", hosts);
        publish.insert("engineSeat", engineSeat);

        LaunchPlan plan;
        QString error;
        QVERIFY(!buildLaunchPlan(parsedPublish(publish), &plan, &error));
        QVERIFY(error.contains(QStringLiteral("executable path")));
    }

    void rejectsHostSharedByPlanes()
    {
        auto publish = validPublish();
        auto planes = publish.value("planes").toArray();
        auto other = planes.first().toObject();
        other.insert("planeId", 1002);
        other.insert("planeCode", "2");
        planes.append(other);
        publish.insert("planes", planes);
        LaunchPlan plan;
        QString error;
        QVERIFY(!buildLaunchPlan(parsedPublish(publish), &plan, &error));
        QVERIFY(error.contains(QStringLiteral("multiple planes")));
    }

    void engineOnlyHostOmitsAircraftMetadata()
    {
        auto publish = validPublish();
        auto engineSeat = publish.value("engineSeat").toObject();
        auto hosts = engineSeat.value("hosts").toArray();
        auto host = hosts.first().toObject();
        host.insert("id", 3002);
        hosts[0] = host;
        engineSeat.insert("hosts", hosts);
        publish.insert("engineSeat", engineSeat);

        LaunchPlan plan;
        QString error;
        QVERIFY2(buildLaunchPlan(parsedPublish(publish), &plan, &error),
                 qPrintable(error));
        QCOMPARE(plan.hosts.size(), 2);
        QVERIFY(!plan.hosts.value(3002).aircraft.has_value());
        QCOMPARE(plan.hosts.value(3002).tasks.size(), 1);
        QCOMPARE(plan.hosts.value(3002).tasks.first().owner,
                 LaunchTaskOwner::EngineSeat);

        AgentRegistry registry;
        const auto session1 = registerAgent(registry, 3001, "peer-1");
        LaunchCoordinator coordinator;
        QVERIFY(!coordinator.hostsOnline(plan, registry, &error));
        QVERIFY(error.contains(QStringLiteral("3002")));
        const auto session2 = registerAgent(registry, 3002, "peer-2");
        QList<QPair<QString, Message>> sent;
        std::optional<LaunchCoordinationResult> result;
        QVERIFY2(coordinator.start(
                     plan,
                     registry,
                     [&](const QString& peer, const Message& message) {
                         sent.append({peer, message});
                     },
                     [&](LaunchCoordinationResult value) {
                         result = std::move(value);
                     },
                     &error),
                 qPrintable(error));
        QCOMPARE(sent.size(), 2);
        const auto engineRequest
            = std::find_if(sent.cbegin(), sent.cend(), [](const auto& item) {
                  return item.first == QStringLiteral("peer-2");
              });
        QVERIFY(engineRequest != sent.cend());
        QCOMPARE(engineRequest->second.body.size(), 1);
        QVERIFY(engineRequest->second.body.contains("tasks"));
        QVERIFY(!engineRequest->second.body.contains("trainId"));
        QVERIFY(!engineRequest->second.body.contains("hostId"));
        QVERIFY(!engineRequest->second.body.contains("planeId"));
        QVERIFY(!engineRequest->second.body.contains("typeCode"));
        QVERIFY(!engineRequest->second.body.contains("planeCode"));
        const auto engineTasks
            = engineRequest->second.body.value("tasks").toArray();
        QCOMPARE(engineTasks.size(), 1);
        const auto engineTask = engineTasks.first().toObject();
        QCOMPARE(engineTask.size(), 3);
        QVERIFY(engineTask.contains("softwareId"));
        QVERIFY(engineTask.contains("path"));
        QVERIFY(engineTask.contains("arguments"));
        QCOMPARE(engineTask.value("arguments").toString(),
                 QStringLiteral(
                     "-p 8080 --training-id 123 --scenario-url "
                     "\"http://127.0.0.1/scenario.zip\""));
        QVERIFY(!engineTask.contains("seatId"));
        QVERIFY(!engineTask.contains("reportFlag"));

        const auto prepareRequests = sent;
        for (const auto& item : prepareRequests)
        {
            auto ack = makeMessage(
                QStringLiteral("launch.prepare.ack"),
                QJsonObject{{"accepted", true}});
            ack.sessionId = item.first == QStringLiteral("peer-1") ? session1
                                                                    : session2;
            ack.correlationId = item.second.messageId;
            QVERIFY(coordinator.handle(ack));
        }
        QCOMPARE(sent.size(), 4);
        int commitAcksHandled = 0;
        for (const auto& item : std::as_const(sent))
        {
            if (item.second.type != QStringLiteral("launch.commit"))
                continue;
            auto ack = makeMessage(
                QStringLiteral("launch.commit.ack"),
                QJsonObject{{"accepted", true}});
            ack.sessionId = item.first == QStringLiteral("peer-1") ? session1
                                                                    : session2;
            ack.correlationId = item.second.messageId;
            QVERIFY(coordinator.handle(ack));
            ++commitAcksHandled;
            QCOMPARE(result.has_value(), commitAcksHandled == 2);
        }
        QVERIFY(result.has_value());
        QVERIFY(result->accepted);
        QVERIFY(std::any_of(result->launches.cbegin(),
                            result->launches.cend(),
                            [](const ActiveAgentLaunch& launch) {
                                return launch.hostId == 3002;
                            }));

        StopCoordinator stop;
        QList<Message> cancellations;
        QVERIFY2(stop.start(
                     result->launches,
                     registry,
                     [&](const QString&, const Message& message) {
                         cancellations.append(message);
                     },
                     [](StopCoordinationResult) {},
                     &error),
                 qPrintable(error));
        const auto engineLaunch
            = std::find_if(result->launches.cbegin(),
                           result->launches.cend(),
                           [](const ActiveAgentLaunch& launch) {
                               return launch.hostId == 3002;
                           });
        QVERIFY(engineLaunch != result->launches.cend());
        QVERIFY(std::any_of(
            cancellations.cbegin(),
            cancellations.cend(),
            [&](const Message& message) {
                return message.body.value("launchCommandId").toString()
                       == engineLaunch->launchCommandId;
            }));
    }

    void handshakeReplacesOldSessionAndChecksSequence()
    {
        AgentRegistry registry;
        auto hello = makeMessage(
            QStringLiteral("hello"),
            QJsonObject{
                {"hostId", 3001},
                {"agentInstanceId", "one"},
                {"agentVersion", "0.3.0"},
                {"hostname", "host"},
                {"capabilities",
                 QJsonArray{"launch-transaction-v3",
                            "cancel-v2",
                            "status-v2"}}});
        Message ack;
        QString error;
        auto legacy = hello;
        legacy.body.insert(
            "capabilities",
            QJsonArray{"launch-batch-v1", "cancel-v1", "status-v1"});
        QVERIFY(!registry.handle("legacy-peer", legacy, &ack, &error));
        QVERIFY2(registry.handle("peer-1", hello, &ack, &error),
                 qPrintable(error));
        const auto oldSession = ack.sessionId;
        hello.messageId = QStringLiteral("new-hello");
        hello.body.insert("agentInstanceId", "two");
        QVERIFY(registry.handle("peer-2", hello, &ack, &error));
        QVERIFY(ack.sessionId != oldSession);
        QVERIFY(!registry.byPeer("peer-1"));

        auto heartbeat = makeMessage(QStringLiteral("heartbeat"),
                                     QJsonObject{{"sequence", 1}});
        heartbeat.sessionId = ack.sessionId;
        QVERIFY(registry.handle("peer-2", heartbeat, nullptr, &error));
        QVERIFY(!registry.handle("peer-2", heartbeat, nullptr, &error));
    }

    void coordinatorRetriesIdempotentlyAndCompletes()
    {
        AgentRegistry registry;
        const auto session = registerAgent(registry, 3001, "peer-1");
        LaunchPlan plan;
        plan.trainId = 123;
        plan.hosts.insert(
            3001,
            HostLaunchBatch{
                3001,
                AircraftLaunchContext{1001, {0x7696, 1}},
                {{LaunchTaskOwner::Aircraft,
                  2001,
                  4001,
                  "soft",
                  "x.exe",
                  "",
                  "0"}}});
        LaunchCoordinator coordinator;
        coordinator.configure(500, 20, 1024 * 1024);
        QList<Message> sent;
        std::optional<LaunchCoordinationResult> result;
        QString error;
        QVERIFY2(coordinator.start(
                     plan,
                     registry,
                     [&](const QString&, const Message& message) {
                         sent.append(message);
                     },
                     [&](LaunchCoordinationResult value) {
                         result = value;
                     },
                     &error),
                 qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(sent.size() >= 2, 200);
        QCOMPARE(sent.at(0).messageId, sent.at(1).messageId);
        auto ack
            = makeMessage(QStringLiteral("launch.prepare.ack"),
                          QJsonObject{{"accepted", true}});
        ack.sessionId = session;
        ack.correlationId = sent.first().messageId;
        QVERIFY(coordinator.handle(ack));
        QVERIFY(!result.has_value());
        const auto commit = std::find_if(
            sent.cbegin(), sent.cend(), [](const Message& message) {
                return message.type == QStringLiteral("launch.commit");
            });
        QVERIFY(commit != sent.cend());
        ack = makeMessage(QStringLiteral("launch.commit.ack"),
                          QJsonObject{{"accepted", true}});
        ack.sessionId = session;
        ack.correlationId = commit->messageId;
        QVERIFY(coordinator.handle(ack));
        QVERIFY(result.has_value());
        QVERIFY(result->accepted);
    }

    void heartbeatCachesSoftwareSnapshotAndNewSessionClearsIt()
    {
        AgentRegistry registry;
        const auto session = registerAgent(registry, 3001, "peer-1");
        auto heartbeat = makeMessage(
            QStringLiteral("heartbeat"),
            QJsonObject{{"sequence", 1},
                        {"software",
                         QJsonArray{QJsonObject{{"launchCommandId", "launch-1"},
                                                {"softwareId", 4001},
                                                {"state", "running"}},
                                    QJsonObject{{"launchCommandId", "launch-2"},
                                                {"softwareId", 4001},
                                                {"state", "running"}}}}});
        heartbeat.sessionId = session;
        QString error;
        QVERIFY2(registry.handle("peer-1", heartbeat, nullptr, &error),
                 qPrintable(error));
        const auto cached = registry.softwareStatuses();
        QCOMPARE(cached.size(), 2);
        QCOMPARE(cached.value("3001:launch-1:4001").value("hostId").toInt(),
                 3001);
        QCOMPARE(cached.value("3001:launch-1:4001").value("state").toString(),
                 QStringLiteral("running"));
        QCOMPARE(cached.value("3001:launch-2:4001").value("state").toString(),
                 QStringLiteral("running"));

        QVERIFY(!registerAgent(registry, 3001, "peer-2").isEmpty());
        QVERIFY(registry.softwareStatuses().isEmpty());
    }

    void coordinatorWaitsForAllPrepareAcksThenCancelsEveryHost()
    {
        AgentRegistry registry;
        const auto session1 = registerAgent(registry, 3001, "peer-1");
        const auto session2 = registerAgent(registry, 3002, "peer-2");
        LaunchPlan plan;
        plan.trainId = 123;
        plan.hosts.insert(3001,
                          HostLaunchBatch{
                              3001,
                              AircraftLaunchContext{1001, {0x7696, 1}},
                              {{LaunchTaskOwner::Aircraft,
                                1,
                                11,
                                "a",
                                "a.exe",
                                "",
                                "0"}}});
        plan.hosts.insert(3002,
                          HostLaunchBatch{
                              3002,
                              AircraftLaunchContext{1002, {0x7696, 2}},
                              {{LaunchTaskOwner::Aircraft,
                                2,
                                22,
                                "b",
                                "b.exe",
                                "",
                                "0"}}});
        LaunchCoordinator coordinator;
        QList<QPair<QString, Message>> sent;
        std::optional<LaunchCoordinationResult> result;
        QString error;
        QVERIFY(coordinator.start(
            plan,
            registry,
            [&](const QString& peer, const Message& message) {
                sent.append({peer, message});
            },
            [&](LaunchCoordinationResult value) {
                result = value;
            },
            &error));
        QCOMPARE(sent.size(), 2);
        const auto first
            = std::find_if(sent.cbegin(), sent.cend(), [](const auto& item) {
                  return item.first == QStringLiteral("peer-1");
              });
        const auto second
            = std::find_if(sent.cbegin(), sent.cend(), [](const auto& item) {
                  return item.first == QStringLiteral("peer-2");
              });
        QVERIFY(first != sent.cend());
        QVERIFY(second != sent.cend());
        const auto firstMessageId = first->second.messageId;
        const auto secondMessageId = second->second.messageId;
        Message accepted
            = makeMessage(QStringLiteral("launch.prepare.ack"),
                          QJsonObject{{"accepted", true}});
        accepted.sessionId = session1;
        accepted.correlationId = firstMessageId;
        Message rejected = makeMessage(QStringLiteral("launch.prepare.ack"),
                                       QJsonObject{{"accepted", false},
                                                   {"message", "busy"}});
        rejected.sessionId = session2;
        rejected.correlationId = secondMessageId;
        QVERIFY(coordinator.handle(rejected));
        QVERIFY(!result.has_value());
        QCOMPARE(sent.size(), 2);
        QVERIFY(coordinator.handle(accepted));
        QVERIFY(result.has_value());
        QCOMPARE(result->status, ControlStatus::Conflict);
        QCOMPARE(sent.size(), 4);
        QSet<QString> cancelledCommands;
        for (const auto& item : std::as_const(sent))
            if (item.second.type == QStringLiteral("launch.cancel"))
                cancelledCommands.insert(
                    item.second.body.value("launchCommandId").toString());
        QCOMPARE(cancelledCommands,
                 QSet<QString>({firstMessageId, secondMessageId}));
    }

    void stopCoordinatorWaitsForEveryAgent()
    {
        AgentRegistry registry;
        const auto session1 = registerAgent(registry, 3001, "peer-1");
        const auto session2 = registerAgent(registry, 3002, "peer-2");
        StopCoordinator coordinator;
        coordinator.configure(500, 20);
        QList<QPair<QString, Message>> sent;
        std::optional<StopCoordinationResult> result;
        QString error;
        QVERIFY2(coordinator.start(
                     {{3001, "launch-1"}, {3002, "launch-2"}},
                     registry,
                     [&](const QString& peer, const Message& message) {
                         sent.append({peer, message});
                     },
                     [&](StopCoordinationResult value) {
                         result = value;
                     },
                     &error),
                 qPrintable(error));
        QCOMPARE(sent.size(), 2);
        for (const auto& item : std::as_const(sent))
        {
            Message ack = makeMessage(
                QStringLiteral("launch.cancel.ack"),
                QJsonObject{{"launchCommandId",
                             item.second.body.value("launchCommandId")},
                            {"accepted", true}});
            ack.sessionId
                = item.first == QStringLiteral("peer-1") ? session1 : session2;
            ack.correlationId = item.second.messageId;
            QVERIFY(coordinator.handle(ack));
        }
        QVERIFY(result.has_value());
        QVERIFY(result->accepted);
    }

private:
    static QString registerAgent(AgentRegistry& registry,
                                 qint64 hostId,
                                 const QString& peer)
    {
        auto hello = makeMessage(
            QStringLiteral("hello"),
            QJsonObject{
                {"hostId", double(hostId)},
                {"agentInstanceId", peer},
                {"agentVersion", "0.3.0"},
                {"hostname", peer},
                {"capabilities",
                 QJsonArray{"launch-transaction-v3",
                            "cancel-v2",
                            "status-v2"}}});
        Message ack;
        QString error;
        if (!registry.handle(peer, hello, &ack, &error))
            return {};
        return ack.sessionId;
    }
};

QTEST_GUILESS_MAIN(AgentControlTest)
#include "test_agent_control.moc"
