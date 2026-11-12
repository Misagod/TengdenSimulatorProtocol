#include <configuration/plugin_config.hpp>
#include <limits>

namespace TengdenSimulator {
namespace {

bool boundedInteger(const QJsonObject& object,
                    const QString& name,
                    qint64 defaultValue,
                    qint64 minimum,
                    qint64 maximum,
                    qint64* output,
                    QString* error)
{
    const auto value = object.value(name);
    const auto number = value.isUndefined() ? double(defaultValue)
                                            : value.toDouble(-1);
    if ((!value.isUndefined() && !value.isDouble()) || !qIsFinite(number)
        || number != double(qint64(number)) || number < double(minimum)
        || number > double(maximum))
    {
        if (error)
            *error = QStringLiteral("%1 must be an integer in [%2, %3]")
                         .arg(name)
                         .arg(minimum)
                         .arg(maximum);
        return false;
    }
    *output = qint64(number);
    return true;
}

}  // namespace

bool parsePluginConfig(const QJsonObject& object,
                       PluginConfig* config,
                       QString* error)
{
    if (!config)
    {
        if (error) *error = QStringLiteral("Internal configuration error");
        return false;
    }

    const auto typeValue = object.value("typeCode");
    const auto planeValue = object.value("planeCode");
    if (!typeValue.isString() || !planeValue.isString())
    {
        if (error)
            *error = QStringLiteral("typeCode and planeCode are required strings");
        return false;
    }

    PluginConfig parsed;
    if (!parseHexCode(typeValue.toString(), &parsed.aircraft.typeCode)
        || !parseHexCode(planeValue.toString(), &parsed.aircraft.planeCode))
    {
        if (error)
            *error = QStringLiteral(
                "typeCode and planeCode must be 32-bit hexadecimal values");
        return false;
    }

    qint64 timeout = 0, archiveBytes = 0, xmlBytes = 0;
    if (!boundedInteger(object,
                        "downloadTimeoutMs",
                        10000,
                        1000,
                        300000,
                        &timeout,
                        error)
        || !boundedInteger(object,
                           "maxScenarioArchiveBytes",
                           64 * 1024 * 1024,
                           1024,
                           std::numeric_limits<int>::max(),
                           &archiveBytes,
                           error)
        || !boundedInteger(object,
                           "maxScenarioXmlBytes",
                           4 * 1024 * 1024,
                           1,
                           std::numeric_limits<int>::max(),
                           &xmlBytes,
                           error))
        return false;
    if (xmlBytes > archiveBytes)
    {
        if (error)
            *error = QStringLiteral(
                "maxScenarioXmlBytes must not exceed maxScenarioArchiveBytes");
        return false;
    }

    parsed.downloadTimeoutMs = int(timeout);
    parsed.maxScenarioArchiveBytes = qsizetype(archiveBytes);
    parsed.maxScenarioXmlBytes = qsizetype(xmlBytes);
    *config = parsed;
    return true;
}

}  // namespace TengdenSimulator
