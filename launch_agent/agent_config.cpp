#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <launch_agent/agent_config.hpp>

namespace TengdenSimulator::LaunchAgent {
namespace {

bool integer(const QJsonObject& object,
             const char* name,
             qint64 minimum,
             qint64 maximum,
             qint64* output,
             QString* error)
{
    const auto value = object.value(QLatin1String(name));
    const auto number = value.toDouble(-1);
    if (!value.isDouble() || !qIsFinite(number) || std::floor(number) != number
        || number < minimum || number > maximum)
    {
        if (error)
            *error = QStringLiteral("%1 must be an integer in [%2, %3]")
                         .arg(QLatin1String(name))
                         .arg(minimum)
                         .arg(maximum);
        return false;
    }
    *output = qint64(number);
    return true;
}

}  // namespace

QString defaultAgentConfigPath()
{
    return QDir::cleanPath(
        QDir(QCoreApplication::applicationDirPath())
            .absoluteFilePath(QStringLiteral("../config/launch-agent.json")));
}

bool loadAgentConfig(const QString& path, AgentConfig* config, QString* error)
{
    if (!config)
    {
        if (error)
            *error = QStringLiteral("Missing configuration output");
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (error)
            *error = QStringLiteral("Cannot open %1: %2")
                         .arg(path, file.errorString());
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
    {
        if (error)
            *error = QStringLiteral("Invalid JSON configuration: %1")
                         .arg(parseError.errorString());
        return false;
    }
    const auto object = document.object();
    AgentConfig parsed;
    qint64 hostId = 0, port = 0, connectTimeout = 0, maxFrame = 0;
    qint64 maxConcurrentLaunches = 0;
    if (!integer(object, "hostId", 0, 9007199254740991LL, &hostId, error)
        || !integer(object, "serverPort", 1, 65535, &port, error)
        || !integer(object,
                    "connectTimeoutMs",
                    100,
                    300000,
                    &connectTimeout,
                    error)
        || !integer(object,
                    "maxFrameBytes",
                    1024,
                    16 * 1024 * 1024,
                    &maxFrame,
                    error)
        || (!object.value("maxConcurrentLaunches").isUndefined()
            && !integer(object,
                        "maxConcurrentLaunches",
                        1,
                        256,
                        &maxConcurrentLaunches,
                        error)))
        return false;
    if (object.value("maxConcurrentLaunches").isUndefined())
        maxConcurrentLaunches = 16;
    parsed.serverHost = object.value("serverHost").toString().trimmed();
    if (parsed.serverHost.isEmpty())
    {
        if (error)
            *error = QStringLiteral("serverHost must be a non-empty string");
        return false;
    }
    parsed.hostId = hostId;
    parsed.serverPort = quint16(port);
    parsed.connectTimeoutMs = int(connectTimeout);
    parsed.maxFrameBytes = qsizetype(maxFrame);
    parsed.maxConcurrentLaunches = int(maxConcurrentLaunches);
    *config = parsed;
    return true;
}

}  // namespace TengdenSimulator::LaunchAgent
