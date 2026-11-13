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
    explicit WindowsProcessManager(QObject* parent = nullptr);
    ~WindowsProcessManager() override;

    bool validate(const QJsonArray& tasks, QString* error) const;
    bool reserve(const QString& commandId,
                 const QJsonArray& tasks,
                 QString* error);
    void launch(const QString& commandId, qint64 trainId, qint64 hostId);
    bool cancel(const QString& commandId, QString* error = nullptr);
    bool busy() const;

signals:
    void statusChanged(const QJsonObject& status);

private:
    struct Process
    {
        QString commandId;
        qint64 trainId = 0;
        qint64 hostId = 0;
        qint64 softwareId = 0;
        QString path;
#ifdef Q_OS_WIN
        HANDLE handle = nullptr;
        DWORD pid = 0;
#endif
    };
    void poll();
    void report(const Process& process,
                const QString& state,
                const QString& reason = {},
                std::optional<quint32> exitCode = std::nullopt);
    bool systemHasImage(const QString& canonicalPath) const;

#ifdef Q_OS_WIN
    HANDLE m_job = nullptr;
#endif
    QTimer m_pollTimer;
    QHash<QString, QJsonArray> m_reserved;
    QList<Process> m_processes;
    QSet<QString> m_activePaths;
    qint64 m_sequence = 0;
};

}  // namespace TengdenSimulator::LaunchAgent
