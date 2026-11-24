#include <QApplication>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <launch_agent/agent_config.hpp>
#include <launch_agent/agent_ui_model.hpp>
#include <launch_agent/application_controller.hpp>
#include <launch_agent/connection_client.hpp>
#include <launch_agent/file_logger.hpp>
#include <launch_agent/language_manager.hpp>
#include <md3_register.h>

namespace {

void showStartupError(const QString& message)
{
    qCritical().noquote() << message;
    QMessageBox::critical(nullptr,
                          QObject::tr("Launch Agent failed to start"),
                          message);
}

void installInterfaceFont(QApplication& application)
{
    QFontDatabase::setApplicationFallbackFontFamilies(
        QChar::Script_Han,
        {QStringLiteral("Microsoft YaHei UI"),
         QStringLiteral("Microsoft YaHei")});
    QFont font;
    font.setFamilies({QStringLiteral("Segoe UI Variable"),
                      QStringLiteral("Segoe UI"),
                      QStringLiteral("Microsoft YaHei UI")});
    font.setStyleStrategy(QFont::PreferAntialias);
    application.setFont(font);
}

}  // namespace

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Tengden"));
    QCoreApplication::setApplicationName(
        QStringLiteral("tengden_launch_agent"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.7.0"));
    installInterfaceFont(application);
    QApplication::setQuitOnLastWindowClosed(false);
    QIcon applicationIcon;
    applicationIcon.addFile(
        QStringLiteral(":/launch_agent/agent-48.png"));
    applicationIcon.addFile(
        QStringLiteral(":/launch_agent/agent-96.png"));
    QApplication::setWindowIcon(applicationIcon);

    if (!TengdenSimulator::LaunchAgent::FileLogger::initialize())
    {
        QMessageBox::critical(
            nullptr,
            QObject::tr("Launch Agent failed to start"),
            QObject::tr("Cannot create or write to the Agent log directory."));
        return 2;
    }

    TengdenSimulator::LaunchAgent::LanguageManager languageManager;

    const auto configPath
        = TengdenSimulator::LaunchAgent::defaultAgentConfigPath();
    TengdenSimulator::LaunchAgent::AgentConfig config;
    QString error;
    if (!TengdenSimulator::LaunchAgent::loadAgentConfig(
            configPath,
            &config,
            &error))
    {
        showStartupError(QObject::tr("Failed to load the fixed configuration file:\n%1\n\n%2")
                             .arg(QDir::toNativeSeparators(configPath), error));
        TengdenSimulator::LaunchAgent::FileLogger::shutdown();
        return 2;
    }

    qInfo().noquote()
        << QStringLiteral(
               "Launch Agent starting: hostId=%1 server=%2:%3 config=%4")
               .arg(config.hostId)
               .arg(config.serverHost)
               .arg(config.serverPort)
               .arg(configPath);

    int result = 0;
    {
        TengdenSimulator::LaunchAgent::AgentUiModel model(config);
        TengdenSimulator::LaunchAgent::ConnectionClient client(config);
        TengdenSimulator::LaunchAgent::ApplicationController controller(
            &model,
            TengdenSimulator::LaunchAgent::FileLogger::directoryPath());

        QObject::connect(&client,
                         &TengdenSimulator::LaunchAgent::ConnectionClient::
                             connectionStateChanged,
                         &model,
                         &TengdenSimulator::LaunchAgent::AgentUiModel::
                             setConnectionState);
        QObject::connect(&client,
                         &TengdenSimulator::LaunchAgent::ConnectionClient::
                             launchBatchAccepted,
                         &model,
                         &TengdenSimulator::LaunchAgent::AgentUiModel::
                             addLaunchBatch);
        QObject::connect(&client,
                         &TengdenSimulator::LaunchAgent::ConnectionClient::
                             softwareStatusChanged,
                         &model,
                         &TengdenSimulator::LaunchAgent::AgentUiModel::
                             updateSoftwareStatus);
        QObject::connect(&client,
                         &TengdenSimulator::LaunchAgent::ConnectionClient::
                             launchCommandFinished,
                         &model,
                         &TengdenSimulator::LaunchAgent::AgentUiModel::
                             removeLaunchCommand);

        qml_register_types_md3_Core();
        QQmlApplicationEngine engine;
        QObject::connect(
            &languageManager,
            &TengdenSimulator::LaunchAgent::LanguageManager::languageApplied,
            &engine,
            [&engine, &controller] {
                engine.retranslate();
                controller.retranslateUi();
            });
        engine.rootContext()->setContextProperty(QStringLiteral("AgentModel"),
                                                 &model);
        engine.rootContext()->setContextProperty(
            QStringLiteral("AppController"), &controller);
        engine.rootContext()->setContextProperty(
            QStringLiteral("LanguageManager"), &languageManager);
        engine.loadFromModule(QStringLiteral("Tengden.LaunchAgent"),
                              QStringLiteral("Main"));
        if (engine.rootObjects().isEmpty())
        {
            showStartupError(QObject::tr("Failed to load the Agent user interface."));
            result = 2;
        }
        else
        {
            auto* window
                = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
            if (!window)
            {
                showStartupError(QObject::tr("The Agent main window type is invalid."));
                result = 2;
            }
            else
            {
                controller.setMainWindow(window);
                client.start();
                result = application.exec();
            }
        }
        qInfo() << "Launch Agent stopping";
    }

    TengdenSimulator::LaunchAgent::FileLogger::shutdown();
    return result;
}
