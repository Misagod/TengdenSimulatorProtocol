#include <QtTest>
#include <configuration/plugin_config.hpp>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

class PluginConfigTest final : public QObject
{
    Q_OBJECT
private slots:
    void parsesDefaultsAndEquivalentHex()
    {
        PluginConfig config;
        QString error;
        QVERIFY2(parsePluginConfig(
                     {{"typeCode", "00007696"}, {"planeCode", "0x0001"}},
                     &config,
                     &error),
                 qPrintable(error));
        QCOMPARE(config.aircraft.typeCode, quint32(0x7696));
        QCOMPARE(config.aircraft.planeCode, quint32(1));
        QCOMPARE(config.downloadTimeoutMs, 10000);
        QCOMPARE(config.agentAckTimeoutMs, 3000);
        QCOMPARE(config.agentRetryDelayMs, 1000);
        QCOMPARE(config.maxAgentFrameBytes, qsizetype(1024 * 1024));
        QCOMPARE(config.maxConcurrentTrainings, 16);
    }

    void rejectsInvalid_data()
    {
        QTest::addColumn<QJsonObject>("config");
        QTest::newRow("missing") << QJsonObject{};
        QTest::newRow("not-hex")
            << QJsonObject{{"typeCode", "xyz"}, {"planeCode", "1"}};
        QTest::newRow("overflow")
            << QJsonObject{{"typeCode", "100000000"}, {"planeCode", "1"}};
        auto limits = validConfig();
        limits.insert("maxScenarioXmlBytes", 2000000);
        limits.insert("maxScenarioArchiveBytes", 1000000);
        QTest::newRow("limits") << limits;
        auto retry = validConfig();
        retry.insert("agentAckTimeoutMs", 1000);
        retry.insert("agentRetryDelayMs", 1000);
        QTest::newRow("retry-after-timeout") << retry;
        auto heartbeat = validConfig();
        heartbeat.insert("agentHeartbeatIntervalMs", 3000);
        heartbeat.insert("agentOfflineAfterMs", 3000);
        QTest::newRow("offline-before-heartbeat") << heartbeat;
        auto trainings = validConfig();
        trainings.insert("maxConcurrentTrainings", 257);
        QTest::newRow("too-many-trainings") << trainings;
    }

    void rejectsInvalid()
    {
        QFETCH(QJsonObject, config);
        PluginConfig parsed;
        QString error;
        QVERIFY(!parsePluginConfig(config, &parsed, &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_APPLESS_MAIN(PluginConfigTest)
#include "test_plugin_config.moc"
