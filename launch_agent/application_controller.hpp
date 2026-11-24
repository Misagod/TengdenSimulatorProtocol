#pragma once

#include <QObject>
#include <QSystemTrayIcon>

class QMenu;
class QWindow;
class QAction;

namespace TengdenSimulator::LaunchAgent {

class AgentUiModel;

class ApplicationController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool trayAvailable READ trayAvailable CONSTANT)
    Q_PROPERTY(bool quitting READ quitting NOTIFY quittingChanged)
    Q_PROPERTY(QString logDirectory READ logDirectory CONSTANT)

public:
    ApplicationController(AgentUiModel* model,
                          QString logDirectory,
                          QObject* parent = nullptr);
    ~ApplicationController() override;
    void setMainWindow(QWindow* window);

    bool trayAvailable() const;
    bool quitting() const;
    QString logDirectory() const;

    Q_INVOKABLE void handleWindowClose();
    Q_INVOKABLE void showMainWindow();
    Q_INVOKABLE void requestExit();
    Q_INVOKABLE void confirmExit();
    Q_INVOKABLE void openLogDirectory();
    void retranslateUi();

signals:
    void exitConfirmationRequested();
    void quittingChanged();

private:
    void updateTrayToolTip();

    AgentUiModel* m_model = nullptr;
    QString m_logDirectory;
    QWindow* m_window = nullptr;
    QSystemTrayIcon m_tray;
    QMenu* m_menu = nullptr;
    QAction* m_openAction = nullptr;
    QAction* m_logsAction = nullptr;
    QAction* m_exitAction = nullptr;
    bool m_quitting = false;
    bool m_closeNoticeShown = false;
};

}  // namespace TengdenSimulator::LaunchAgent
