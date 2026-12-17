#include <QSet>
#include <agent_protocol/agent_messages.hpp>

namespace TengdenSimulator::AgentProtocol {

bool isCommandType(const QString& type)
{
    return type == QStringLiteral("launch.prepare")
           || type == QStringLiteral("launch.commit")
           || type == QStringLiteral("launch.cancel");
}

bool isKnownType(const QString& type)
{
    static const QSet<QString> types{QStringLiteral("hello"),
                                     QStringLiteral("hello.ack"),
                                     QStringLiteral("heartbeat"),
                                     QStringLiteral("launch.prepare"),
                                     QStringLiteral("launch.prepare.ack"),
                                     QStringLiteral("launch.commit"),
                                     QStringLiteral("launch.commit.ack"),
                                     QStringLiteral("launch.cancel"),
                                     QStringLiteral("launch.cancel.ack"),
                                     QStringLiteral("software.status")};
    return types.contains(type);
}

}  // namespace TengdenSimulator::AgentProtocol
