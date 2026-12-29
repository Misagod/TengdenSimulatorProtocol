#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QSet>
#include <launch_agent/windows_process_manager.hpp>

#ifdef Q_OS_WIN
#    include <shellapi.h>
#endif

namespace TengdenSimulator::LaunchAgent {
namespace {

QString normalized(const QString& path)
{
    return QDir::cleanPath(QFileInfo(path).canonicalFilePath()).toLower();
}

bool argumentsValid(const QString& arguments)
{
#ifdef Q_OS_WIN
    int count = 0;
    const auto input = QStringLiteral("program.exe ") + arguments;
    auto* values
        = CommandLineToArgvW(reinterpret_cast<LPCWSTR>(input.utf16()), &count);
    if (!values)
        return false;
    LocalFree(values);
    return count >= 1;
#else
    Q_UNUSED(arguments);
    return false;
#endif
}

#ifdef Q_OS_WIN
QString windowsFailure(const QString& operation, DWORD code)
{
    return QStringLiteral("%1 failed (Win32 error %2)").arg(operation).arg(code);
}

HANDLE createManagedJob(QString* error)
{
    const auto job = CreateJobObjectW(nullptr, nullptr);
    if (!job)
    {
        const DWORD code = GetLastError();
        if (error)
            *error = windowsFailure(QStringLiteral("CreateJobObjectW"), code);
        return nullptr;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags
        = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (SetInformationJobObject(job,
                                JobObjectExtendedLimitInformation,
                                &limits,
                                sizeof(limits)))
        return job;
    const DWORD code = GetLastError();
    CloseHandle(job);
    if (error)
        *error = windowsFailure(QStringLiteral("SetInformationJobObject"), code);
    return nullptr;
}

bool jobHasActiveProcesses(HANDLE job, bool* active)
{
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting{};
    if (!job
        || !QueryInformationJobObject(job,
                                      JobObjectBasicAccountingInformation,
                                      &accounting,
                                      sizeof(accounting),
                                      nullptr))
        return false;
    *active = accounting.ActiveProcesses != 0;
    return true;
}
#endif

}  // namespace

WindowsProcessManager::WindowsProcessManager(int maximumLaunches,
                                             QObject* parent)
    : QObject(parent),
      m_maximumLaunches(qBound(1, maximumLaunches, 256))
{
    m_pollTimer.setInterval(250);
    connect(&m_pollTimer, &QTimer::timeout, this, &WindowsProcessManager::poll);
}

WindowsProcessManager::~WindowsProcessManager()
{
#ifdef Q_OS_WIN
    for (const auto& process : std::as_const(m_processes))
    {
        if (process.job)
            CloseHandle(process.job);
        if (process.handle)
            CloseHandle(process.handle);
    }
#endif
}

bool WindowsProcessManager::validate(const QJsonArray& tasks,
                                     QString* error) const
{
#ifndef Q_OS_WIN
    if (error)
        *error = QStringLiteral("Launch Agent only supports Windows");
    return false;
#else
    const auto job = createManagedJob(error);
    if (!job)
        return false;
    CloseHandle(job);
    QSet<qint64> ids;
    QSet<QString> paths;
    for (const auto& value : tasks)
    {
        const auto task = value.toObject();
        const auto id = qint64(task.value("softwareId").toDouble(-1));
        const QFileInfo file(task.value("path").toString());
        const auto path = normalized(file.filePath());
        if (id < 0 || !file.exists() || !file.isFile()
            || file.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive)
                   != 0
            || path.isEmpty()
            || !argumentsValid(task.value("arguments").toString()))
        {
            if (error)
                *error = QStringLiteral(
                             "Invalid executable or arguments for software %1")
                             .arg(id);
            return false;
        }
        if (ids.contains(id) || paths.contains(path))
        {
            if (error)
                *error = QStringLiteral(
                             "Software %1 is duplicated in the launch batch")
                             .arg(id);
            return false;
        }
        ids.insert(id);
        paths.insert(path);
    }
    return true;
#endif
}

bool WindowsProcessManager::reserve(const QString& commandId,
                                    const QJsonArray& tasks,
                                    QString* error)
{
    if (m_reserved.contains(commandId))
        return true;
    if (m_commandSoftwareIds.size() >= m_maximumLaunches)
    {
        if (error)
            *error = QStringLiteral("Maximum concurrent launch batches reached");
        return false;
    }
    if (!validate(tasks, error))
        return false;
    m_reserved.insert(commandId, tasks);
    for (const auto& value : tasks)
    {
        const auto task = value.toObject();
        const auto softwareId = qint64(task.value("softwareId").toDouble());
        m_commandSoftwareIds[commandId].insert(softwareId);
    }
    return true;
}

void WindowsProcessManager::launch(const QString& commandId)
{
    const auto tasks = m_reserved.take(commandId);
    for (const auto& value : tasks)
    {
        const auto task = value.toObject();
        Process process;
        process.commandId = commandId;
        process.softwareId = qint64(task.value("softwareId").toDouble());
        process.path = normalized(task.value("path").toString());
        report(process, QStringLiteral("starting"));
#ifdef Q_OS_WIN
        const QFileInfo executable(task.value("path").toString());
        QString commandLine
            = QStringLiteral("\"") + executable.absoluteFilePath()
              + QStringLiteral("\" ") + task.value("arguments").toString();
        std::wstring mutableLine = commandLine.toStdWString();
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION info{};
        const auto directory = executable.absolutePath().toStdWString();
        QString failure;
        process.job = createManagedJob(&failure);

        // Suspend first so the process cannot escape before joining the Job.
        const auto application = executable.absoluteFilePath().toStdWString();
        if (process.job && !CreateProcessW(application.c_str(),
                                           mutableLine.data(),
                                           nullptr,
                                           nullptr,
                                           FALSE,
                                           CREATE_SUSPENDED | CREATE_NEW_CONSOLE,
                                           nullptr,
                                           directory.c_str(),
                                           &startup,
                                           &info))
            failure = windowsFailure(QStringLiteral("CreateProcessW"),
                                     GetLastError());
        if (info.hProcess && !AssignProcessToJobObject(process.job, info.hProcess))
            failure = windowsFailure(QStringLiteral("AssignProcessToJobObject"),
                                     GetLastError());
        if (failure.isEmpty() && ResumeThread(info.hThread) == DWORD(-1))
            failure = windowsFailure(QStringLiteral("ResumeThread"),
                                     GetLastError());
        if (!failure.isEmpty())
        {
            if (info.hProcess)
            {
                TerminateProcess(info.hProcess, 1);
                CloseHandle(info.hThread);
                CloseHandle(info.hProcess);
            }
            if (process.job)
                CloseHandle(process.job);
            report(process, QStringLiteral("failed"), failure);
            releaseResource(process);
            continue;
        }
        process.handle = info.hProcess;
        process.pid = info.dwProcessId;
        CloseHandle(info.hThread);
        m_processes.append(process);
        report(process, QStringLiteral("running"));
#endif
    }
    if (!m_processes.isEmpty())
        m_pollTimer.start();
    finishIfIdle(commandId);
}

bool WindowsProcessManager::cancel(const QString& commandId, QString* error)
{
    const auto reserved = m_reserved.take(commandId);
    for (const auto& value : reserved)
    {
        const auto task = value.toObject();
        releaseResource({commandId,
                         qint64(task.value("softwareId").toDouble()),
                         normalized(task.value("path").toString())});
    }
    bool success = true;
    for (auto iterator = m_processes.begin(); iterator != m_processes.end();)
        if (iterator->commandId == commandId)
        {
            iterator->stopping = true;
            report(*iterator, QStringLiteral("stopping"));
#ifdef Q_OS_WIN
            bool active = true;
            if (!jobHasActiveProcesses(iterator->job, &active)
                || (active && !TerminateJobObject(iterator->job, 1)))
            {
                success = false;
                ++iterator;
                continue;
            }
            if (WaitForSingleObject(iterator->job, 3000) != WAIT_OBJECT_0)
            {
                success = false;
                ++iterator;
                continue;
            }

            // Report success only after Windows confirms the complete process
            // tree has exited.
            DWORD code = 1;
            GetExitCodeProcess(iterator->handle, &code);
            report(*iterator, QStringLiteral("stopped"), {}, quint32(code));
            CloseHandle(iterator->job);
            CloseHandle(iterator->handle);
            releaseResource(*iterator);
            iterator = m_processes.erase(iterator);
#else
            ++iterator;
#endif
        }
        else
            ++iterator;
    if (m_processes.isEmpty())
        m_pollTimer.stop();
    finishIfIdle(commandId);
    if (!success && error)
        *error = QStringLiteral(
            "One or more managed processes could not be terminated");
    return success;
}

bool WindowsProcessManager::busy() const
{
    return !m_commandSoftwareIds.isEmpty();
}

QStringList WindowsProcessManager::activeCommandIds() const
{
    auto result = m_commandSoftwareIds.keys();
    result.sort();
    return result;
}

void WindowsProcessManager::poll()
{
#ifdef Q_OS_WIN
    QSet<QString> changedCommands;
    for (auto iterator = m_processes.begin(); iterator != m_processes.end();)
    {
        bool active = true;
        if (!jobHasActiveProcesses(iterator->job, &active) || active)
        {
            ++iterator;
            continue;
        }
        DWORD code = STILL_ACTIVE;
        GetExitCodeProcess(iterator->handle, &code);
        report(*iterator,
               iterator->stopping ? QStringLiteral("stopped")
                                  : QStringLiteral("exited"),
               {},
               quint32(code));
        CloseHandle(iterator->job);
        CloseHandle(iterator->handle);
        changedCommands.insert(iterator->commandId);
        releaseResource(*iterator);
        iterator = m_processes.erase(iterator);
    }
    for (const auto& commandId : std::as_const(changedCommands))
        finishIfIdle(commandId);
#endif
    if (m_processes.isEmpty())
        m_pollTimer.stop();
}

void WindowsProcessManager::report(const Process& process,
                                   const QString& state,
                                   const QString& reason,
                                   std::optional<quint32> exitCode)
{
    QJsonObject status{{"softwareId", double(process.softwareId)},
                       {"launchCommandId", process.commandId},
                       {"state", state}};
#ifdef Q_OS_WIN
    if (process.pid)
        status.insert("pid", int(process.pid));
#endif
    if (!reason.isEmpty())
        status.insert("reason", reason);
    if (exitCode)
        status.insert("exitCode", int(*exitCode));
    auto line = QStringLiteral(
                    "Software status: softwareId=%1 commandId=%2 state=%3")
                    .arg(process.softwareId)
                    .arg(process.commandId)
                    .arg(state);
#ifdef Q_OS_WIN
    if (process.pid)
        line += QStringLiteral(" pid=%1").arg(process.pid);
#endif
    if (exitCode)
        line += QStringLiteral(" exitCode=%1").arg(*exitCode);
    if (!reason.isEmpty())
        line += QStringLiteral(" reason=%1").arg(reason);
    qInfo().noquote() << line;
    emit statusChanged(status);
}

void WindowsProcessManager::releaseResource(const Process& process)
{
    auto softwareIds = m_commandSoftwareIds.find(process.commandId);
    if (softwareIds != m_commandSoftwareIds.end())
        softwareIds->remove(process.softwareId);
}

void WindowsProcessManager::finishIfIdle(const QString& commandId)
{
    if (m_reserved.contains(commandId))
        return;
    for (const auto& process : std::as_const(m_processes))
        if (process.commandId == commandId)
            return;
    if (!m_commandSoftwareIds.contains(commandId))
        return;
    m_commandSoftwareIds.remove(commandId);
    emit commandFinished(commandId);
}

}  // namespace TengdenSimulator::LaunchAgent
