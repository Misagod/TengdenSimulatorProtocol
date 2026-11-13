#include <QtEndian>
#include <agent_protocol/frame_codec.hpp>

namespace TengdenSimulator::AgentProtocol {
namespace {
constexpr char Magic[] = {'T', 'L', 'A', '1'};
}

QByteArray frame(const QByteArray& json)
{
    QByteArray result(Magic, 4);
    const auto length = qToBigEndian<quint32>(quint32(json.size()));
    result.append(reinterpret_cast<const char*>(&length), sizeof(length));
    result.append(json);
    return result;
}

FrameDecoder::FrameDecoder(qsizetype maximumBytes)
    : m_maximumBytes(maximumBytes)
{
}

QList<QByteArray> FrameDecoder::append(const QByteArray& bytes, QString* error)
{
    QList<QByteArray> frames;
    if (m_failed)
        return frames;
    m_buffer.append(bytes);
    while (m_buffer.size() >= 8)
    {
        if (memcmp(m_buffer.constData(), Magic, 4) != 0)
        {
            m_failed = true;
            if (error)
                *error = QStringLiteral("Invalid TLA1 frame magic");
            break;
        }
        quint32 encodedLength = 0;
        memcpy(&encodedLength, m_buffer.constData() + 4, sizeof(encodedLength));
        const auto length = qFromBigEndian(encodedLength);
        if (length == 0 || qsizetype(length) > m_maximumBytes)
        {
            m_failed = true;
            if (error)
                *error = QStringLiteral("Invalid or oversized TLA1 frame");
            break;
        }
        if (m_buffer.size() < qsizetype(8 + length))
            break;
        frames.append(m_buffer.mid(8, length));
        m_buffer.remove(0, 8 + length);
    }
    return frames;
}

void FrameDecoder::reset()
{
    m_buffer.clear();
    m_failed = false;
}

bool FrameDecoder::failed() const
{
    return m_failed;
}

}  // namespace TengdenSimulator::AgentProtocol
