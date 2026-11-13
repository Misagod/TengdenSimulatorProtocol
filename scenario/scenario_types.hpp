#pragma once

#include <QList>
#include <QString>
#include <QUrl>
#include <optional>

namespace TengdenSimulator {

struct AircraftCode
{
    quint32 typeCode = 0;
    quint32 planeCode = 0;
    bool operator==(const AircraftCode& other) const noexcept
    {
        return typeCode == other.typeCode && planeCode == other.planeCode;
    }
};

inline bool parseHexCode(QString value, quint32* output)
{
    value = value.trimmed();
    if (value.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive))
        value.remove(0, 2);
    if (value.isEmpty())
        return false;
    bool ok = false;
    const auto parsed = value.toULongLong(&ok, 16);
    if (!ok || parsed > 0xffffffffULL)
        return false;
    if (output)
        *output = quint32(parsed);
    return true;
}

inline QString normalizedHexCode(quint32 value)
{
    return QStringLiteral("0X%1").arg(value, 0, 16).toUpper();
}

struct ScenarioAirplane
{
    QString name;
    QString rawTypeCode;
    QString rawPlaneCode;
    AircraftCode code;
};

struct ResolvedScenario
{
    QUrl url;
    QList<ScenarioAirplane> airplanes;
    ScenarioAirplane selectedAirplane;
};

enum class ScenarioResolveErrorKind
{
    InvalidUrl,
    TooLarge,
    Archive,
    Xml,
    Selection,
    Network,
    Timeout
};

struct ScenarioResolveError
{
    ScenarioResolveErrorKind kind = ScenarioResolveErrorKind::Network;
    int status = 502;
    QString message;
};

struct ScenarioResolveResult
{
    std::optional<ResolvedScenario> scenario;
    std::optional<ScenarioResolveError> error;
};

struct ActiveTraining
{
    qint64 trainId = 0;
    qint64 scenarioId = 0;
    QUrl scenarioUrl;
    ScenarioAirplane airplane;
};

}  // namespace TengdenSimulator
