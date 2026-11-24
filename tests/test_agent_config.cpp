#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
#include <launch_agent/agent_config.hpp>

using namespace TengdenSimulator::LaunchAgent;

class AgentConfigTest final : public QObject
{
    Q_OBJECT
private slots:
    void usesInstallRootConfigPath()
    {
        const auto path = QDir::fromNativeSeparators(defaultAgentConfigPath());
        const auto expected = QDir::fromNativeSeparators(QDir::cleanPath(
            QDir(QCoreApplication::applicationDirPath())
                .absoluteFilePath(
                    QStringLiteral("../config/launch-agent.json"))));
        QCOMPARE(path, expected);
    }

    void loadsValidConfiguration()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("agent.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            R"({"hostId":3001,"serverHost":"127.0.0.1","serverPort":19001,"connectTimeoutMs":5000,"maxFrameBytes":1048576})");
        file.close();
        AgentConfig config;
        QString error;
        QVERIFY2(loadAgentConfig(path, &config, &error), qPrintable(error));
        QCOMPARE(config.hostId, 3001);
        QCOMPARE(config.serverPort, quint16(19001));
        QCOMPARE(config.maxConcurrentLaunches, 16);
    }

    void rejectsInvalidRange()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("agent.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            R"({"hostId":1,"serverHost":"x","serverPort":0,"connectTimeoutMs":5000,"maxFrameBytes":1048576})");
        file.close();
        AgentConfig config;
        QString error;
        QVERIFY(!loadAgentConfig(path, &config, &error));
    }

    void validatesMaximumConcurrentLaunches()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("agent.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            R"({"hostId":1,"serverHost":"x","serverPort":19001,"connectTimeoutMs":5000,"maxFrameBytes":1048576,"maxConcurrentLaunches":257})");
        file.close();
        AgentConfig config;
        QString error;
        QVERIFY(!loadAgentConfig(path, &config, &error));
    }
};

QTEST_GUILESS_MAIN(AgentConfigTest)
#include "test_agent_config.moc"
