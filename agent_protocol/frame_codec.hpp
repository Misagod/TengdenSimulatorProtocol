#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace TengdenSimulator::AgentProtocol {

QByteArray frame(const QByteArray& json);

class FrameDecoder final
{
public:
    explicit FrameDecoder(qsizetype maximumBytes = 1024 * 1024);

    QList<QByteArray> append(const QByteArray& bytes, QString* error);
    void reset();
    bool failed() const;

private:
    qsizetype m_maximumBytes;
    QByteArray m_buffer;
    bool m_failed = false;
};

}  // namespace TengdenSimulator::AgentProtocol
