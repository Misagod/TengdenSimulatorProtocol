#pragma once

#include <QList>
#include <QString>
#include <QUrl>
#include <core/aircraft_code.hpp>
#include <core/control_status.hpp>
#include <optional>

namespace TengdenSimulator {

struct ScenarioAirplane
{
    QString name;
    QString rawTypeCode;
    QString rawPlaneCode;
    AircraftCode code;
    std::optional<double> initialOilVolume;

    struct Position
    {
        std::optional<double> heading;
        std::optional<double> longitude;
        std::optional<double> latitude;
        std::optional<double> altitude;
    };

    struct AirportPoint
    {
        std::optional<double> longitude;
        std::optional<double> latitude;
        std::optional<double> altitude;
    };

    struct Airport
    {
        std::optional<qint64> guid;
        QString name;
        AirportPoint approach0;
        AirportPoint approach1;
        AirportPoint approach2;
        AirportPoint departure0;
        AirportPoint departure1;
        AirportPoint departure2;
    };

    std::optional<Position> position;
    std::optional<quint32> weapon1A;
    std::optional<quint32> weapon1B;
    std::optional<quint32> weapon2A;
    std::optional<quint32> weapon2B;
    std::optional<quint32> weapon3A;
    std::optional<quint32> weapon3B;
    std::optional<quint32> weapon4A;
    std::optional<quint32> weapon4B;
    std::optional<Airport> takeOffAirport;
    std::optional<Airport> landAirport;
};

struct ResolvedScenario
{
    QUrl url;
    QList<ScenarioAirplane> airplanes;
};

enum class ScenarioResolveErrorKind
{
    InvalidUrl,
    TooLarge,
    Archive,
    Xml,
    Network,
    Timeout
};

struct ScenarioResolveError
{
    ScenarioResolveErrorKind kind = ScenarioResolveErrorKind::Network;
    int status = ControlStatus::BadGateway;
    QString message;
};

struct ScenarioResolveResult
{
    std::optional<ResolvedScenario> scenario;
    std::optional<ScenarioResolveError> error;
};

}  // namespace TengdenSimulator
