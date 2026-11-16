#include <QtTest>
#include <training/software_status_reporter.hpp>

#include <utility>

using namespace TengdenSimulator;

namespace {

LaunchPlan reportPlan()
{
    LaunchPlan plan;
    plan.trainId = 123;
    plan.hosts.insert(
        3001,
        HostLaunchBatch{1001,
                        {0x7696, 1},
                        3001,
                        {{2001, 4001, "one", "one.exe", "", "1"},
                         {2001, 4002, "excluded", "two.exe", "", "0"}}});
    plan.hosts.insert(
        3002,
        HostLaunchBatch{1001,
                        {0x7696, 1},
                        3002,
                        {{2002, 4001, "same-id", "three.exe", "", "1"}}});
    return plan;
}

QJsonObject status(qint64 hostId,
                   qint64 softwareId,
                   const QString& state,
                   qint64 trainId = 123)
{
    return {{"trainId", double(trainId)},
            {"hostId", double(hostId)},
            {"softwareId", double(softwareId)},
            {"state", state}};
}

}  // namespace

class SoftwareStatusReporterTest final : public QObject
{
    Q_OBJECT
private slots:
    void reportsCachedRunningImmediatelyAndPeriodically()
    {
        SoftwareStatusReporter reporter;
        QList<QByteArray> sent;
        reporter.configure(40,
                           [](qint64) { return true; },
                           [&](const QByteArray& payload) {
                               sent.append(payload);
                           });
        const QHash<QString, QJsonObject> cached{
            {"3001:4001", status(3001, 4001, "running")},
            {"3001:4002", status(3001, 4002, "running")}};
        reporter.addTraining(reportPlan(), cached);

        QCOMPARE(sent.size(), 1);
        QCOMPARE(sent.first(),
                 QByteArray("{\"trainId\":123,\"planeId\":1001,"
                            "\"seatId\":2001,\"softId\":4001}\n"));
        QTRY_VERIFY_WITH_TIMEOUT(sent.size() >= 2, 250);
    }

    void tracksHostsIndependentlyAndStopsNonRunning()
    {
        SoftwareStatusReporter reporter;
        QList<QByteArray> sent;
        reporter.configure(40,
                           [](qint64) { return true; },
                           [&](const QByteArray& payload) {
                               sent.append(payload);
                           });
        reporter.addTraining(reportPlan());
        reporter.update(status(3001, 4001, "starting"));
        QCOMPARE(sent.size(), 0);
        reporter.update(status(3001, 4001, "running"));
        reporter.update(status(3002, 4001, "running"));
        QCOMPARE(sent.size(), 2);
        QVERIFY(sent.at(0).contains("\"seatId\":2001"));
        QVERIFY(sent.at(1).contains("\"seatId\":2002"));

        reporter.update(status(3001, 4001, "exited"));
        sent.clear();
        QTRY_VERIFY_WITH_TIMEOUT(!sent.isEmpty(), 250);
        for (const auto& payload : std::as_const(sent))
            QVERIFY(payload.contains("\"seatId\":2002"));
    }

    void pausesOfflineHostAndRestoresFromSnapshot()
    {
        SoftwareStatusReporter reporter;
        bool online = false;
        QList<QByteArray> sent;
        reporter.configure(40,
                           [&](qint64) { return online; },
                           [&](const QByteArray& payload) {
                               sent.append(payload);
                           });
        reporter.addTraining(reportPlan());
        reporter.update(status(3001, 4001, "running"));
        QTest::qWait(80);
        QCOMPARE(sent.size(), 0);

        online = true;
        QTRY_VERIFY_WITH_TIMEOUT(!sent.isEmpty(), 250);
        reporter.clearHost(3001);
        sent.clear();
        QTest::qWait(80);
        QCOMPARE(sent.size(), 0);
        reporter.update(status(3001, 4001, "running"));
        QCOMPARE(sent.size(), 1);
    }

    void stopClearsAllPeriodicReports()
    {
        SoftwareStatusReporter reporter;
        QList<QByteArray> sent;
        reporter.configure(40,
                           [](qint64) { return true; },
                           [&](const QByteArray& payload) {
                               sent.append(payload);
                           });
        reporter.addTraining(reportPlan());
        reporter.update(status(3001, 4001, "running"));
        QCOMPARE(sent.size(), 1);
        reporter.stop();
        sent.clear();
        QTest::qWait(100);
        QVERIFY(sent.isEmpty());
        QVERIFY(!reporter.active());
    }

    void keepsTrainingsIndependent()
    {
        SoftwareStatusReporter reporter;
        QList<QByteArray> sent;
        reporter.configure(40,
                           [](qint64) { return true; },
                           [&](const QByteArray& payload) {
                               sent.append(payload);
                           });
        auto second = reportPlan();
        second.trainId = 124;
        second.hosts.clear();
        second.hosts.insert(
            3002,
            HostLaunchBatch{1002,
                            {0x7696, 2},
                            3002,
                            {{2100, 4001, "two", "two.exe", "", "1"}}});
        reporter.addTraining(reportPlan());
        reporter.addTraining(second);
        reporter.update(status(3001, 4001, "running", 123));
        reporter.update(status(3002, 4001, "running", 124));
        QCOMPARE(sent.size(), 2);
        reporter.removeTraining(123);
        sent.clear();
        QTRY_VERIFY_WITH_TIMEOUT(!sent.isEmpty(), 250);
        for (const auto& payload : std::as_const(sent))
            QVERIFY(payload.contains("\"trainId\":124"));
    }
};

QTEST_GUILESS_MAIN(SoftwareStatusReporterTest)
#include "test_software_status_reporter.moc"
