#pragma once

#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <optional>

#ifdef Q_OS_WIN
#    include <qt_windows.h>
#endif

namespace TengdenSimulator::LaunchAgent {

class WindowsProcessManager final : public QObject
{
    Q_OBJECT
public:
    explicit WindowsProcessManager(int maximumLaunches = 16,
                                   QObject* parent = nullptr);
    ~WindowsProcessManager() override;

    bool validate(const QJsonArray& tasks, QString* error) const;
    bool reserve(const QString& commandId,
                 const QJsonArray& tasks,
                 QString* error);
    void launch(const QString& commandId);
    bool cancel(const QString& commandId, QString* error = nullptr);
    bool busy() const;
    QStringList activeCommandIds() const;

signals:
    void statusChanged(const QJsonObject& status);
    void commandFinished(const QString& commandId);

private:
    struct Process
    {
        QString commandId;
        qint64 softwareId = 0;
        QString path;
#ifdef Q_OS_WIN
        HANDLE handle = nullptr;
        HANDLE job = nullptr;
        DWORD pid = 0;
#endif
        bool stopping = false;
    };
    void poll();
    void report(const Process& process,
                const QString& state,
                const QString& reason = {},
                std::optional<quint32> exitCode = std::nullopt);
    void releaseResource(const Process& process);
    void finishIfIdle(const QString& commandId);

    QTimer m_pollTimer;
    int m_maximumLaunches = 16;
    QHash<QString, QJsonArray> m_reserved;
    QList<Process> m_processes;
    QHash<QString, QSet<qint64>> m_commandSoftwareIds;
};

}  // namespace TengdenSimulator::LaunchAgent
