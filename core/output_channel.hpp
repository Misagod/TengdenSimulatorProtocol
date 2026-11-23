#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <utility>

namespace TengdenSimulator {

enum class OutputChannel
{
    Simulator,
    SimulationEngine,
    EnvironmentControl
};

struct EncodedPayload
{
    QByteArray payload;
    int delayMs = 0;
    OutputChannel channel = OutputChannel::Simulator;
};

class ChannelBindings final
{
public:
    void bind(OutputChannel channel, QString channelId)
    {
        m_ids.insert(channel, std::move(channelId));
    }

    QString resolve(OutputChannel channel) const
    {
        return m_ids.value(channel);
    }

private:
    QHash<OutputChannel, QString> m_ids;
};

}  // namespace TengdenSimulator
