#include <QFile>
#include <QDate>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <launch_agent/agent_ui_model.hpp>
#include <launch_agent/file_logger.hpp>
#include <launch_agent/language_manager.hpp>
#include <launch_agent/window_chrome_hit_test.hpp>

using namespace TengdenSimulator::LaunchAgent;

class AgentUiTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(
            QStringLiteral("TengdenTests"));
        QCoreApplication::setApplicationName(
            QStringLiteral("tengden_agent_ui_tests"));
    }

    void changesLanguageSelection()
    {
        {
            QSettings settings(QCoreApplication::organizationName(),
                               QCoreApplication::applicationName());
            settings.remove(QStringLiteral("Appearance/language"));
            settings.sync();
        }

        LanguageManager manager;
        QCOMPARE(manager.currentLanguage(), QStringLiteral("system"));
        QSignalSpy changed(&manager,
                           &LanguageManager::currentLanguageChanged);
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(manager.currentLanguage(), QStringLiteral("en"));
        QCOMPARE(changed.count(), 1);

        manager.setLanguage(QStringLiteral("unsupported"));
        QCOMPARE(manager.currentLanguage(), QStringLiteral("en"));
        QCOMPARE(changed.count(), 1);
        QSettings cleanup;
        cleanup.remove(QStringLiteral("Appearance/language"));
        cleanup.sync();
    }

    void tracksIndependentSoftwareInstances()
    {
        AgentConfig config;
        config.hostId = 3001;
        config.serverHost = QStringLiteral("127.0.0.1");
        config.serverPort = 19001;
        AgentUiModel model(config);
        QCOMPARE(model.roleNames().value(AgentUiModel::StateRole),
                 QByteArray("softwareState"));

        const QJsonArray tasks{QJsonObject{{"softwareId", 4001},
                                           {"path", "C:/apps/control.exe"},
                                           {"arguments", "--test"}}};
        model.addLaunchBatch(QStringLiteral("command-a"), tasks);
        model.addLaunchBatch(QStringLiteral("command-b"), tasks);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.softwareCount(), 2);
        QCOMPARE(model.data(model.index(0), AgentUiModel::NameRole).toString(),
                 QStringLiteral("control.exe"));

        model.updateSoftwareStatus(
            QJsonObject{{"launchCommandId", "command-b"},
                        {"softwareId", 4001},
                        {"state", "running"},
                        {"pid", 1234}});
        QCOMPARE(model.data(model.index(0), AgentUiModel::StateRole).toString(),
                 QStringLiteral("queued"));
        QCOMPARE(model.data(model.index(1), AgentUiModel::StateRole).toString(),
                 QStringLiteral("running"));
        QCOMPARE(model.data(model.index(1), AgentUiModel::PidRole).toLongLong(),
                 1234);

        model.removeLaunchCommand(QStringLiteral("command-a"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0),
                            AgentUiModel::LaunchCommandIdRole)
                     .toString(),
                 QStringLiteral("command-b"));
    }

    void exposesConnectionSummary()
    {
        AgentConfig config;
        config.hostId = 42;
        config.serverHost = QStringLiteral("protocol.local");
        config.serverPort = 19001;
        AgentUiModel model(config);
        QSignalSpy changed(&model, &AgentUiModel::connectionStateChanged);
        model.setConnectionState(QStringLiteral("online"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(model.connectionState(), QStringLiteral("online"));
        QCOMPARE(model.hostId(), 42);
        QCOMPARE(model.serverAddress(),
                 QStringLiteral("protocol.local:19001"));
    }

    void hitTestsNativeWindowChrome()
    {
        WindowChromeHitTestInput
            input{QSize(1100, 751), QPoint(300, 16), 8, 31, 46, false};
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::Caption);

        input.position = QPoint(2, 2);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::TopLeft);
        input.position = QPoint(500, 2);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::Top);
        input.position = QPoint(1097, 2);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::TopRight);
        input.position = QPoint(2, 400);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::Left);
        input.position = QPoint(1097, 400);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::Right);
        input.position = QPoint(500, 748);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::Bottom);
        input.position = QPoint(2, 748);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::BottomLeft);
        input.position = QPoint(1097, 748);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::BottomRight);

        input.position = QPoint(15, 16);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::SystemMenu);
        input.position = QPoint(1070, 16);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::CloseButton);
        input.position = QPoint(1020, 16);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::MaximizeButton);
        input.position = QPoint(975, 16);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::MinimizeButton);
        input.position = QPoint(500, 60);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::Client);

        input.maximized = true;
        input.position = QPoint(2, 2);
        QCOMPARE(hitTestWindowChrome(input), WindowChromeHit::SystemMenu);
    }

    void hitTestsScaledNativeWindowChrome()
    {
        const WindowChromeHitTestInput input{QSize(1650, 1127),
                                             QPoint(1530, 24),
                                             12,
                                             47,
                                             69,
                                             false};
        QCOMPARE(hitTestWindowChrome(input),
                 WindowChromeHit::MaximizeButton);
    }

    void writesAndExpiresDailyLogs()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto today = QDate::currentDate();
        const auto expired = directory.filePath(
            QStringLiteral("launch-agent-%1.log")
                .arg(today.addDays(-14).toString(QStringLiteral("yyyy-MM-dd"))));
        const auto retained = directory.filePath(
            QStringLiteral("launch-agent-%1.log")
                .arg(today.addDays(-13).toString(QStringLiteral("yyyy-MM-dd"))));
        for (const auto& path : {expired, retained})
        {
            QFile seed(path);
            QVERIFY(seed.open(QIODevice::WriteOnly));
            seed.write("old\n");
        }

        QVERIFY(FileLogger::initialize(directory.path()));
        qInfo() << "agent-ui-log-test";
        FileLogger::shutdown();

        QVERIFY(!QFile::exists(expired));
        QVERIFY(QFile::exists(retained));
        QFile current(directory.filePath(
            QStringLiteral("launch-agent-%1.log")
                .arg(today.toString(QStringLiteral("yyyy-MM-dd")))));
        QVERIFY(current.open(QIODevice::ReadOnly));
        QVERIFY(current.readAll().contains("agent-ui-log-test"));
    }
};

QTEST_GUILESS_MAIN(AgentUiTest)
#include "test_agent_ui.moc"
