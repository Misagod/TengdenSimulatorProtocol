#include <QApplication>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <qt_windows.h>
#include <cstring>
#include <optional>
#include <string>
#include <shellapi.h>
#include <launch_agent/agent_config.hpp>
#include <launch_agent/agent_ui_model.hpp>
#include <launch_agent/application_controller.hpp>
#include <launch_agent/connection_client.hpp>
#include <launch_agent/file_logger.hpp>
#include <launch_agent/language_manager.hpp>
#include <md3_register.h>

namespace {

std::optional<int> requestElevation(int argc, char* argv[])
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return 2;
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const BOOL queried = GetTokenInformation(
        token, TokenElevation, &elevation, sizeof(elevation), &size);
    CloseHandle(token);
    if (!queried)
        return 2;
    if (elevation.TokenIsElevated)
        return std::nullopt;

    // Keep the Run entry launchable by Explorer and prevent a relaunch loop.
    bool background = false;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--elevation-requested") == 0)
            return 2;
        if (std::strcmp(argv[i], "--background") == 0)
            background = true;
    }

    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(
        nullptr, executable.data(), DWORD(executable.size()));
    if (!length || length >= executable.size())
        return 2;
    executable.resize(length);

    const auto initialized = CoInitializeEx(
        nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(initialized))
        return 2;
    SHELLEXECUTEINFOW launch{};
    launch.cbSize = sizeof(launch);
    launch.fMask = SEE_MASK_NOASYNC;
    launch.lpVerb = L"runas";
    launch.lpFile = executable.c_str();
    launch.lpParameters = background ? L"--elevation-requested --background"
                                     : L"--elevation-requested";
    launch.nShow = SW_SHOWNORMAL;
    const BOOL started = ShellExecuteExW(&launch);
    const DWORD error = started ? ERROR_SUCCESS : GetLastError();
    CoUninitialize();
    if (error == ERROR_CANCELLED)
        return 1;
    if (!started)
    {
        const auto message = L"Cannot start Launch Agent as administrator (Win32 error "
                             + std::to_wstring(error) + L").";
        MessageBoxW(nullptr, message.c_str(), L"Tengden Launch Agent",
                    MB_OK | MB_ICONERROR);
        return 2;
    }
    return 0;
}

void showStartupError(const QString& message)
{
    qCritical().noquote() << message;
    QMessageBox::critical(nullptr,
                          QObject::tr("Launch Agent failed to start"),
                          message);
}

void installInterfaceFont(QApplication& application)
{
    const auto registerFont = [](const QString& resource) {
        const int fontId = QFontDatabase::addApplicationFont(resource);
        if (fontId < 0) return QString{};
        const auto families = QFontDatabase::applicationFontFamilies(fontId);
        return families.isEmpty() ? QString{} : families.constFirst();
    };

    const QString robotoFamily
        = registerFont(QStringLiteral(":/fonts/Roboto-Variable.ttf"));
    QString harmonyFamily;
    const QStringList harmonyFontResources{
        QStringLiteral(":/fonts/HarmonyOS_Sans_SC_Regular.ttf"),
        QStringLiteral(":/fonts/HarmonyOS_Sans_SC_Medium.ttf"),
        QStringLiteral(":/fonts/HarmonyOS_Sans_SC_Bold.ttf")};
    for (const auto& fontResource : harmonyFontResources)
    {
        const auto family = registerFont(fontResource);
        if (harmonyFamily.isEmpty()) harmonyFamily = family;
    }
    if (robotoFamily.isEmpty()) return;

    if (!harmonyFamily.isEmpty())
        QFontDatabase::setApplicationFallbackFontFamilies(
            QChar::Script_Han,
            {harmonyFamily});
    QFont interfaceFont(
        harmonyFamily.isEmpty()
            ? QStringList{robotoFamily}
            : QStringList{robotoFamily, harmonyFamily});
    interfaceFont.setStyleStrategy(QFont::PreferAntialias);
    application.setFont(interfaceFont);
}

}  // namespace

int main(int argc, char* argv[])
{
    if (const auto result = requestElevation(argc, argv))
        return *result;

    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Tengden"));
    QCoreApplication::setApplicationName(
        QStringLiteral("tengden_launch_agent"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.8.0"));
    const bool startHidden
        = QCoreApplication::arguments().contains(
            QStringLiteral("--background"));
    installInterfaceFont(application);
    QApplication::setQuitOnLastWindowClosed(false);
    QIcon applicationIcon;
    applicationIcon.addFile(QStringLiteral(":/launch_agent/agent.ico"));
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
        engine.setInitialProperties(
            {{QStringLiteral("productVersion"),
              QCoreApplication::applicationVersion()},
             {QStringLiteral("startHidden"), startHidden}});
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
                if (startHidden && !controller.trayAvailable())
                    controller.showMainWindow();
                client.start();
                result = application.exec();
            }
        }
        qInfo() << "Launch Agent stopping";
    }

    TengdenSimulator::LaunchAgent::FileLogger::shutdown();
    return result;
}
