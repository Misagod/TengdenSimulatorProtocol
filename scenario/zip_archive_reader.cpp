#include <scenario/zip_archive_reader.hpp>
#include <zlib.h>
#include <optional>

namespace TengdenSimulator {
namespace {

constexpr quint32 LocalSignature = 0x04034b50;
constexpr quint32 CentralSignature = 0x02014b50;
constexpr quint32 EndSignature = 0x06054b50;
constexpr qsizetype EndSize = 22;
constexpr qsizetype CentralSize = 46;
constexpr qsizetype LocalSize = 30;

quint16 read16(const QByteArray& bytes, qsizetype offset)
{
    const auto* p = reinterpret_cast<const uchar*>(bytes.constData() + offset);
    return quint16(p[0]) | quint16(p[1]) << 8;
}

quint32 read32(const QByteArray& bytes, qsizetype offset)
{
    const auto* p = reinterpret_cast<const uchar*>(bytes.constData() + offset);
    return quint32(p[0]) | quint32(p[1]) << 8 | quint32(p[2]) << 16
           | quint32(p[3]) << 24;
}

bool contains(const QByteArray& bytes, quint64 offset, quint64 size)
{
    return offset <= quint64(bytes.size())
           && size <= quint64(bytes.size()) - offset;
}

std::optional<qsizetype> endRecord(const QByteArray& bytes)
{
    if (bytes.size() < EndSize) return std::nullopt;
    const auto first = qMax<qsizetype>(0, bytes.size() - 65535 - EndSize);
    for (auto i = bytes.size() - EndSize; i >= first; --i)
        if (read32(bytes, i) == EndSignature
            && contains(bytes, i, EndSize + read16(bytes, i + 20)))
            return i;
    return std::nullopt;
}

struct Entry
{
    quint16 flags = 0;
    quint16 method = 0;
    quint32 crc = 0;
    quint32 compressedSize = 0;
    quint32 uncompressedSize = 0;
    quint32 localOffset = 0;
};

bool inflateData(const QByteArray& compressed,
                 quint32 expectedSize,
                 QByteArray* output)
{
    output->resize(qsizetype(expectedSize));
    z_stream stream{};
    stream.next_in
        = reinterpret_cast<Bytef*>(const_cast<char*>(compressed.constData()));
    stream.avail_in = uInt(compressed.size());
    stream.next_out = reinterpret_cast<Bytef*>(output->data());
    stream.avail_out = uInt(output->size());
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
    const auto result = inflate(&stream, Z_FINISH);
    const auto complete
        = result == Z_STREAM_END && stream.total_out == expectedSize;
    inflateEnd(&stream);
    if (!complete) output->clear();
    return complete;
}

bool extract(const QByteArray& archive, const Entry& entry, QByteArray* output)
{
    const auto offset = quint64(entry.localOffset);
    if (!contains(archive, offset, LocalSize)
        || read32(archive, qsizetype(offset)) != LocalSignature)
        return false;
    const auto nameLength = read16(archive, qsizetype(offset) + 26);
    const auto extraLength = read16(archive, qsizetype(offset) + 28);
    const auto dataOffset = offset + LocalSize + nameLength + extraLength;
    if (!contains(archive, dataOffset, entry.compressedSize)) return false;
    const auto compressed
        = archive.mid(qsizetype(dataOffset), qsizetype(entry.compressedSize));
    if (entry.method == 0)
    {
        if (entry.compressedSize != entry.uncompressedSize) return false;
        *output = compressed;
    }
    else if (entry.method == 8)
    {
        if (!inflateData(compressed, entry.uncompressedSize, output))
            return false;
    }
    else
        return false;
    return quint32(crc32(0,
                         reinterpret_cast<const Bytef*>(output->constData()),
                         uInt(output->size())))
           == entry.crc;
}

bool fail(QString* error, const QString& message)
{
    if (error) *error = message;
    return false;
}

}  // namespace

bool extractScenarioXml(const QByteArray& archive,
                        qsizetype maxXmlBytes,
                        QByteArray* output,
                        QString* error)
{
    if (!output || maxXmlBytes < 1) return false;
    output->clear();
    const auto end = endRecord(archive);
    if (!end || read16(archive, *end + 4) != 0
        || read16(archive, *end + 6) != 0
        || read16(archive, *end + 8) != read16(archive, *end + 10))
        return fail(error,
                    QStringLiteral("Scenario package is not a supported ZIP archive"));

    const auto count = read16(archive, *end + 10);
    const auto directorySize = read32(archive, *end + 12);
    const auto directoryOffset = read32(archive, *end + 16);
    if (count == 0xffff || directorySize == 0xffffffff
        || directoryOffset == 0xffffffff
        || !contains(archive, directoryOffset, directorySize)
        || quint64(directoryOffset) + directorySize > quint64(*end))
        return fail(error,
                    QStringLiteral("Scenario package has an invalid or ZIP64 directory"));

    qsizetype cursor = qsizetype(directoryOffset);
    std::optional<Entry> selected;
    for (quint16 i = 0; i < count; ++i)
    {
        if (!contains(archive, cursor, CentralSize)
            || read32(archive, cursor) != CentralSignature)
            return fail(error, QStringLiteral("Scenario package directory is invalid"));
        const auto nameLength = read16(archive, cursor + 28);
        const auto extraLength = read16(archive, cursor + 30);
        const auto commentLength = read16(archive, cursor + 32);
        const quint64 recordSize
            = CentralSize + nameLength + extraLength + commentLength;
        if (!contains(archive, cursor, recordSize))
            return fail(error, QStringLiteral("Scenario package entry is invalid"));

        auto path = QString::fromUtf8(archive.constData() + cursor + CentralSize,
                                      nameLength)
                        .replace(QLatin1Char('\\'), QLatin1Char('/'))
                        .toLower();
        if (path == QStringLiteral("scenario.xml")
            || path.endsWith(QStringLiteral("/scenario.xml")))
        {
            if (selected)
                return fail(error,
                            QStringLiteral("Scenario package contains multiple scenario.xml files"));
            Entry entry;
            entry.flags = read16(archive, cursor + 8);
            entry.method = read16(archive, cursor + 10);
            entry.crc = read32(archive, cursor + 16);
            entry.compressedSize = read32(archive, cursor + 20);
            entry.uncompressedSize = read32(archive, cursor + 24);
            entry.localOffset = read32(archive, cursor + 42);
            if ((entry.flags & 1) != 0 || entry.uncompressedSize < 1
                || entry.uncompressedSize > quint32(maxXmlBytes)
                || (entry.method != 0 && entry.method != 8))
                return fail(error,
                            QStringLiteral("scenario.xml is encrypted, unsupported, or too large"));
            selected = entry;
        }
        cursor += qsizetype(recordSize);
    }
    if (!selected)
        return fail(error,
                    QStringLiteral("Scenario package does not contain scenario.xml"));
    if (!extract(archive, *selected, output))
        return fail(error, QStringLiteral("scenario.xml is corrupt or unreadable"));
    return true;
}

}  // namespace TengdenSimulator
