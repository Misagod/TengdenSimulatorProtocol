#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QSet>
#include <launch_agent/windows_process_manager.hpp>

#ifdef Q_OS_WIN
#    include <shellapi.h>
#    include <tlhelp32.h>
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

}  // namespace

WindowsProcessManager::WindowsProcessManager(QObject* parent)
    : QObject(parent)
{
#ifdef Q_OS_WIN
    m_job = CreateJobObjectW(nullptr, nullptr);
    if (m_job)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags
            = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(m_job,
                                     JobObjectExtendedLimitInformation,
                                     &limits,
                                     sizeof(limits)))
        {
            CloseHandle(m_job);
            m_job = nullptr;
        }
    }
#endif
    m_pollTimer.setInterval(250);
    connect(&m_pollTimer, &QTimer::timeout, this, &WindowsProcessManager::poll);
}

WindowsProcessManager::~WindowsProcessManager()
{
#ifdef Q_OS_WIN
    for (const auto& process : std::as_const(m_processes))
        if (process.handle)
            CloseHandle(process.handle);
    if (m_job)
        CloseHandle(m_job);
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
    if (!m_job)
    {
        if (error)
            *error = QStringLiteral("Windows Job Object is unavailable");
        return false;
    }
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
        if (ids.contains(id) || paths.contains(path)
            || m_activePaths.contains(path) || systemHasImage(path))
        {
            if (error)
                *error = QStringLiteral(
                             "Software %1 is duplicated or already running")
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
    if (!m_reserved.isEmpty() || !m_processes.isEmpty())
    {
        if (error)
            *error = QStringLiteral("Another training batch is active");
        return false;
    }
    if (!validate(tasks, error))
        return false;
    m_reserved.insert(commandId, tasks);
    for (const auto& value : tasks)
        m_activePaths.insert(
            normalized(value.toObject().value("path").toString()));
    return true;
}

void WindowsProcessManager::launch(const QString& commandId,
                                   qint64 trainId,
                                   qint64 hostId)
{
    const auto tasks = m_reserved.take(commandId);
    for (const auto& value : tasks)
    {
        const auto task = value.toObject();
        Process process;
        process.commandId = commandId;
        process.trainId = trainId;
        process.hostId = hostId;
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

        // Suspend first so the process cannot escape before joining the Job.
        const BOOL created = CreateProcessW(
            reinterpret_cast<LPCWSTR>(executable.absoluteFilePath().utf16()),
            mutableLine.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_SUSPENDED,
            nullptr,
            directory.c_str(),
            &startup,
            &info);
        if (!created || !AssignProcessToJobObject(m_job, info.hProcess))
        {
            if (created)
            {
                TerminateProcess(info.hProcess, 1);
                CloseHandle(info.hThread);
                CloseHandle(info.hProcess);
            }
            report(process,
                   QStringLiteral("failed"),
                   QStringLiteral(
                       "CreateProcessW or Job Object assignment failed"));
            m_activePaths.remove(process.path);
            continue;
        }
        process.handle = info.hProcess;
        process.pid = info.dwProcessId;
        if (ResumeThread(info.hThread) == DWORD(-1))
        {
            TerminateProcess(info.hProcess, 1);
            CloseHandle(info.hThread);
            CloseHandle(info.hProcess);
            report(process,
                   QStringLiteral("failed"),
                   QStringLiteral("Failed to resume the created process"));
            m_activePaths.remove(process.path);
            continue;
        }
        CloseHandle(info.hThread);
        m_processes.append(process);
        report(process, QStringLiteral("running"));
#endif
    }
    if (!m_processes.isEmpty())
        m_pollTimer.start();
}

bool WindowsProcessManager::cancel(const QString& commandId, QString* error)
{
    const auto reserved = m_reserved.take(commandId);
    for (const auto& value : reserved)
        m_activePaths.remove(
            normalized(value.toObject().value("path").toString()));
    bool success = true;
    for (auto iterator = m_processes.begin(); iterator != m_processes.end();)
        if (iterator->commandId == commandId)
        {
            report(*iterator, QStringLiteral("stopping"));
#ifdef Q_OS_WIN
            DWORD code = STILL_ACTIVE;
            GetExitCodeProcess(iterator->handle, &code);
            if (code == STILL_ACTIVE && !TerminateProcess(iterator->handle, 1))
            {
                GetExitCodeProcess(iterator->handle, &code);
                if (code == STILL_ACTIVE)
                {
                    success = false;
                    ++iterator;
                    continue;
                }
            }
            if (WaitForSingleObject(iterator->handle, 3000) != WAIT_OBJECT_0)
            {
                success = false;
                ++iterator;
                continue;
            }

            // Report success only after Windows confirms the process has exited.
            GetExitCodeProcess(iterator->handle, &code);
            report(*iterator, QStringLiteral("stopped"), {}, quint32(code));
            CloseHandle(iterator->handle);
            m_activePaths.remove(iterator->path);
            iterator = m_processes.erase(iterator);
#else
            ++iterator;
#endif
        }
        else
            ++iterator;
    if (m_processes.isEmpty())
        m_pollTimer.stop();
    if (!success && error)
        *error = QStringLiteral(
            "One or more managed processes could not be terminated");
    return success;
}

bool WindowsProcessManager::busy() const
{
    return !m_reserved.isEmpty() || !m_processes.isEmpty();
}

void WindowsProcessManager::poll()
{
#ifdef Q_OS_WIN
    for (auto iterator = m_processes.begin(); iterator != m_processes.end();)
    {
        DWORD code = STILL_ACTIVE;
        if (!GetExitCodeProcess(iterator->handle, &code)
            || code == STILL_ACTIVE)
        {
            ++iterator;
            continue;
        }
        report(*iterator, QStringLiteral("exited"), {}, quint32(code));
        CloseHandle(iterator->handle);
        m_activePaths.remove(iterator->path);
        iterator = m_processes.erase(iterator);
    }
#endif
    if (m_processes.isEmpty())
        m_pollTimer.stop();
}

void WindowsProcessManager::report(const Process& process,
                                   const QString& state,
                                   const QString& reason,
                                   std::optional<quint32> exitCode)
{
    QJsonObject status{{"trainId", double(process.trainId)},
                       {"hostId", double(process.hostId)},
                       {"softwareId", double(process.softwareId)},
                       {"launchCommandId", process.commandId},
                       {"sequence", double(++m_sequence)},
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
                    "Software status: trainId=%1 hostId=%2 softwareId=%3 "
                    "commandId=%4 state=%5")
                    .arg(process.trainId)
                    .arg(process.hostId)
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

bool WindowsProcessManager::systemHasImage(const QString& canonicalPath) const
{
#ifdef Q_OS_WIN
    const auto snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return false;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    if (Process32FirstW(snapshot, &entry))
        do
        {
            const auto process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                             FALSE,
                                             entry.th32ProcessID);
            if (!process)
                continue;
            wchar_t path[32768];
            DWORD size = DWORD(std::size(path));
            if (QueryFullProcessImageNameW(process, 0, path, &size)
                && QDir::cleanPath(QString::fromWCharArray(path, int(size)))
                           .toLower()
                       == canonicalPath)
                found = true;
            CloseHandle(process);
        } while (!found && Process32NextW(snapshot, &entry));
    CloseHandle(snapshot);
    return found;
#else
    Q_UNUSED(canonicalPath);
    return false;
#endif
}

}  // namespace TengdenSimulator::LaunchAgent
