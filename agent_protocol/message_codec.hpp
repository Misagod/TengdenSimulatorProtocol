#pragma once

#include <QByteArray>
#include <agent_protocol/agent_messages.hpp>

namespace TengdenSimulator::AgentProtocol {

QByteArray encodeMessage(const Message& message);
bool decodeMessage(const QByteArray& json, Message* message, QString* error);
Message makeMessage(const QString& type, const QJsonObject& body = {});

}  // namespace TengdenSimulator::AgentProtocol
