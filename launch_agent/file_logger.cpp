#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QStandardPaths>
#include <QThread>
#include <cstdlib>
#include <launch_agent/file_logger.hpp>

#ifdef Q_OS_WIN
#    include <qt_windows.h>
#endif

namespace TengdenSimulator::LaunchAgent::FileLogger {
namespace {

QMutex mutex;
QFile file;
QString logDirectory;
QDate fileDate;

const char* levelName(QtMsgType type)
{
    switch (type)
    {
        case QtDebugMsg:
            return "debug";
        case QtInfoMsg:
            return "info";
        case QtWarningMsg:
            return "warning";
        case QtCriticalMsg:
            return "critical";
        case QtFatalMsg:
            return "fatal";
    }
    return "log";
}

void debugOutput(const QString& message)
{
#ifdef Q_OS_WIN
    OutputDebugStringW(reinterpret_cast<LPCWSTR>(message.utf16()));
#else
    Q_UNUSED(message);
#endif
}

bool openForDate(const QDate& date)
{
    file.close();
    file.setFileName(
        QDir(logDirectory)
            .filePath(QStringLiteral("launch-agent-%1.log")
                          .arg(date.toString(QStringLiteral("yyyy-MM-dd")))));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return false;
    fileDate = date;
    return true;
}

void removeExpiredLogs(const QDate& today)
{
    const QDir directory(logDirectory);
    const auto entries = directory.entryInfoList(
        {QStringLiteral("launch-agent-????-??-??.log")},
        QDir::Files);
    for (const auto& entry : entries)
    {
        const auto base = entry.completeBaseName();
        const auto date
            = QDate::fromString(base.sliced(13), QStringLiteral("yyyy-MM-dd"));
        if (date.isValid() && date.daysTo(today) >= 14)
            QFile::remove(entry.absoluteFilePath());
    }
}

void messageHandler(QtMsgType type,
                    const QMessageLogContext&,
                    const QString& message)
{
    const auto now = QDateTime::currentDateTime();
    const auto line
        = QStringLiteral("[%1] [%2] [thread:%3] %4\n")
              .arg(now.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
                   QLatin1String(levelName(type)),
                   QString::number(quintptr(QThread::currentThreadId()), 16),
                   message);
    {
        const QMutexLocker locker(&mutex);
        if (fileDate != now.date() && !openForDate(now.date()))
            debugOutput(line);
        else if (file.isOpen())
        {
            file.write(line.toUtf8());
            file.flush();
        }
        else
            debugOutput(line);
    }
    if (type == QtFatalMsg)
        std::abort();
}

}  // namespace

bool initialize(const QString& directory)
{
    const QMutexLocker locker(&mutex);
    logDirectory = directory.isEmpty()
                       ? QDir(QStandardPaths::writableLocation(
                                  QStandardPaths::AppLocalDataLocation))
                             .filePath(QStringLiteral("logs"))
                       : directory;
    if (!QDir().mkpath(logDirectory))
        return false;
    const auto today = QDate::currentDate();
    removeExpiredLogs(today);
    const auto opened = openForDate(today);
    qInstallMessageHandler(messageHandler);
    return opened;
}

QString directoryPath()
{
    const QMutexLocker locker(&mutex);
    return logDirectory;
}

void shutdown()
{
    qInstallMessageHandler(nullptr);
    const QMutexLocker locker(&mutex);
    file.close();
}

}  // namespace TengdenSimulator::LaunchAgent::FileLogger
