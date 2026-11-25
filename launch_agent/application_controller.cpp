#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFont>
#include <QIcon>
#include <QMenu>
#include <QSettings>
#include <QUrl>
#include <QWindow>
#include <launch_agent/agent_ui_model.hpp>
#include <launch_agent/application_controller.hpp>

namespace TengdenSimulator::LaunchAgent {
namespace {
const auto StartupRegistryPath = QStringLiteral(
    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
const auto StartupValueName = QStringLiteral("TengdenLaunchAgent");

QSettings startupSettings()
{
    return QSettings(StartupRegistryPath, QSettings::NativeFormat);
}

QString startupCommand()
{
    return QStringLiteral("\"%1\" --background")
        .arg(QDir::toNativeSeparators(
            QCoreApplication::applicationFilePath()));
}
}  // namespace

ApplicationController::ApplicationController(AgentUiModel* model,
                                             QString logDirectory,
                                             QObject* parent)
    : QObject(parent),
      m_model(model),
      m_logDirectory(std::move(logDirectory)),
      m_menu(new QMenu)
{
    m_launchAtStartup
        = startupSettings().contains(StartupValueName);
    QFont menuFont = m_menu->font();
    if (menuFont.pointSizeF() > 2.0)
        menuFont.setPointSizeF(menuFont.pointSizeF() - 2.0);
    else if (menuFont.pixelSize() > 4)
        menuFont.setPixelSize(menuFont.pixelSize() - 4);
    m_menu->setFont(menuFont);

    QIcon icon;
    icon.addFile(QStringLiteral(":/launch_agent/agent-48.png"));
    icon.addFile(QStringLiteral(":/launch_agent/agent-96.png"));
    m_tray.setIcon(icon);
    m_openAction = m_menu->addAction(QString());
    m_logsAction = m_menu->addAction(QString());
    m_menu->addSeparator();
    m_exitAction = m_menu->addAction(QString());
    retranslateUi();
    m_tray.setContextMenu(m_menu);
    connect(m_openAction,
            &QAction::triggered,
            this,
            &ApplicationController::showMainWindow);
    connect(m_logsAction,
            &QAction::triggered,
            this,
            &ApplicationController::openLogDirectory);
    connect(m_exitAction,
            &QAction::triggered,
            this,
            &ApplicationController::requestExit);
    connect(&m_tray,
            &QSystemTrayIcon::activated,
            this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::DoubleClick
                    || reason == QSystemTrayIcon::Trigger)
                    showMainWindow();
            });
    if (m_model)
    {
        connect(m_model,
                &AgentUiModel::softwareCountChanged,
                this,
                &ApplicationController::updateTrayToolTip);
        connect(m_model,
                &AgentUiModel::connectionStateChanged,
                this,
                &ApplicationController::updateTrayToolTip);
    }
    updateTrayToolTip();
    if (trayAvailable())
        m_tray.show();
}

ApplicationController::~ApplicationController()
{
    m_tray.setContextMenu(nullptr);
    delete m_menu;
}

void ApplicationController::setMainWindow(QWindow* window)
{
    m_window = window;
    if (m_window)
        m_window->setIcon(m_tray.icon());
}

bool ApplicationController::trayAvailable() const
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

bool ApplicationController::quitting() const
{
    return m_quitting;
}

QString ApplicationController::logDirectory() const
{
    return m_logDirectory;
}

bool ApplicationController::launchAtStartup() const
{
    return m_launchAtStartup;
}

void ApplicationController::handleWindowClose()
{
    if (m_quitting)
        return;
    if (!trayAvailable())
    {
        requestExit();
        return;
    }
    if (m_window)
        m_window->hide();
    if (!m_closeNoticeShown)
    {
        m_tray.showMessage(tr("Launch Agent is still running"),
                           tr("Reopen the dashboard from the system tray."),
                           QSystemTrayIcon::Information,
                           3000);
        m_closeNoticeShown = true;
    }
}

void ApplicationController::showMainWindow()
{
    if (!m_window)
        return;
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
}

void ApplicationController::requestExit()
{
    showMainWindow();
    emit exitConfirmationRequested();
}

void ApplicationController::confirmExit()
{
    if (m_quitting)
        return;
    m_quitting = true;
    emit quittingChanged();
    m_tray.hide();
    QApplication::quit();
}

void ApplicationController::openLogDirectory()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_logDirectory));
}

bool ApplicationController::setLaunchAtStartup(bool enabled)
{
    auto settings = startupSettings();
    if (enabled)
        settings.setValue(StartupValueName, startupCommand());
    else
        settings.remove(StartupValueName);
    settings.sync();

    const bool actual = settings.contains(StartupValueName);
    if (actual != m_launchAtStartup)
    {
        m_launchAtStartup = actual;
        emit launchAtStartupChanged();
    }
    return actual;
}

void ApplicationController::retranslateUi()
{
    m_openAction->setText(tr("Open Agent"));
    m_logsAction->setText(tr("Open log folder"));
    m_exitAction->setText(tr("Exit"));
    updateTrayToolTip();
}

void ApplicationController::updateTrayToolTip()
{
    const auto state = m_model ? m_model->connectionState()
                               : QStringLiteral("offline");
    QString stateText;
    if (state == QStringLiteral("online"))
        stateText = tr("Online");
    else if (state == QStringLiteral("connecting"))
        stateText = tr("Connecting");
    else if (state == QStringLiteral("handshaking"))
        stateText = tr("Handshaking");
    else if (state == QStringLiteral("reconnecting"))
        stateText = tr("Waiting to reconnect");
    else
        stateText = tr("Offline");
    const auto count = m_model ? m_model->softwareCount() : 0;
    m_tray.setToolTip(
        tr("Tengden Launch Agent\nStatus: %1\nRunning software: %2")
            .arg(stateText)
            .arg(count));
}

}  // namespace TengdenSimulator::LaunchAgent
