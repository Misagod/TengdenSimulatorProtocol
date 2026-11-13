#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QMutex>
#include <QTextStream>
#include <cstdlib>
#include <launch_agent/agent_config.hpp>
#include <launch_agent/connection_client.hpp>

namespace {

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

void consoleMessageHandler(QtMsgType type,
                           const QMessageLogContext&,
                           const QString& message)
{
    static QMutex mutex;
    const QMutexLocker locker(&mutex);
    QTextStream stream(stderr);
    stream << '['
           << QDateTime::currentDateTime().toString(
                  QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"))
           << "] [" << levelName(type) << "] " << message << '\n';
    stream.flush();
    if (type == QtFatalMsg)
        std::abort();
}

}  // namespace

int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);
    QCoreApplication::setApplicationName(
        QStringLiteral("tengden_launch_agent"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.3.0"));
    qInstallMessageHandler(consoleMessageHandler);
    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Tengden software launch Agent"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption configOption(
        {QStringLiteral("c"), QStringLiteral("config")},
        QStringLiteral("Path to Agent JSON configuration"),
        QStringLiteral("file"));
    parser.addOption(configOption);
    parser.process(application);
    if (!parser.isSet(configOption))
    {
        QTextStream(stderr) << "Missing required --config <file>\n";
        return 2;
    }
    TengdenSimulator::LaunchAgent::AgentConfig config;
    QString error;
    if (!TengdenSimulator::LaunchAgent::loadAgentConfig(
            parser.value(configOption),
            &config,
            &error))
    {
        QTextStream(stderr) << error << '\n';
        return 2;
    }
    qInfo().noquote()
        << QStringLiteral(
               "Launch Agent starting: hostId=%1 server=%2:%3 config=%4")
               .arg(config.hostId)
               .arg(config.serverHost)
               .arg(config.serverPort)
               .arg(parser.value(configOption));
    TengdenSimulator::LaunchAgent::ConnectionClient client(config);
    client.start();
    return application.exec();
}
