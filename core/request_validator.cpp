#include <QJsonArray>
#include <QRegularExpression>
#include <QTime>
#include <QtGlobal>
#include <cmath>
#include <core/request_validator.hpp>
#include <limits>
#include <type_traits>

namespace TengdenSimulator {
namespace {

constexpr qint64 MaxExactJsonInteger = 9007199254740991LL;

bool requiredInteger(const QJsonObject& object,
                     const QString& name,
                     qint64* result,
                     QString* detail,
                     qint64 minimum = -MaxExactJsonInteger,
                     qint64 maximum = MaxExactJsonInteger)
{
    const auto value = object.value(name);
    if (!value.isDouble() || !qIsFinite(value.toDouble())
        || std::floor(value.toDouble()) != value.toDouble()
        || value.toDouble() < double(minimum)
        || value.toDouble() > double(maximum))
    {
        if (detail)
            *detail = QStringLiteral("%1 must be an integer in [%2, %3]")
                          .arg(name)
                          .arg(minimum)
                          .arg(maximum);
        return false;
    }
    if (result)
        *result = qint64(value.toDouble());
    return true;
}

bool optionalInteger(const QJsonObject& object,
                     const QString& name,
                     QString* detail,
                     qint64 minimum = -MaxExactJsonInteger,
                     qint64 maximum = MaxExactJsonInteger)
{
    if (!object.contains(name))
        return true;
    return requiredInteger(object, name, nullptr, detail, minimum, maximum);
}

bool requiredNumber(const QJsonObject& object,
                    const QString& name,
                    double* result,
                    QString* detail,
                    double minimum = -std::numeric_limits<double>::max(),
                    double maximum = std::numeric_limits<double>::max())
{
    const auto value = object.value(name);
    const auto number
        = value.toDouble(std::numeric_limits<double>::quiet_NaN());
    if (!value.isDouble() || !qIsFinite(number) || number < minimum
        || number > maximum)
    {
        if (detail)
            *detail = QStringLiteral("%1 must be a finite number in [%2, %3]")
                          .arg(name)
                          .arg(minimum)
                          .arg(maximum);
        return false;
    }
    if (result)
        *result = number;
    return true;
}

bool optionalNumber(const QJsonObject& object,
                    const QString& name,
                    QString* detail,
                    double minimum = -std::numeric_limits<double>::max(),
                    double maximum = std::numeric_limits<double>::max())
{
    if (!object.contains(name))
        return true;
    return requiredNumber(object, name, nullptr, detail, minimum, maximum);
}

bool requiredString(const QJsonObject& object,
                    const QString& name,
                    QString* result,
                    QString* detail,
                    bool nonEmpty = true)
{
    const auto value = object.value(name);
    if (!value.isString() || (nonEmpty && value.toString().trimmed().isEmpty()))
    {
        if (detail)
            *detail = QStringLiteral("%1 must be %2 string")
                          .arg(name,
                               nonEmpty ? QStringLiteral("a non-empty")
                                        : QStringLiteral("a"));
        return false;
    }
    if (result)
        *result = value.toString();
    return true;
}

bool optionalString(const QJsonObject& object,
                    const QString& name,
                    QString* detail)
{
    if (!object.contains(name))
        return true;
    return requiredString(object, name, nullptr, detail, false);
}

bool requiredObject(const QJsonObject& object,
                    const QString& name,
                    QJsonObject* result,
                    QString* detail)
{
    const auto value = object.value(name);
    if (!value.isObject())
    {
        if (detail)
            *detail = QStringLiteral("%1 must be an object").arg(name);
        return false;
    }
    if (result)
        *result = value.toObject();
    return true;
}

bool requiredArray(const QJsonObject& object,
                   const QString& name,
                   QJsonArray* result,
                   QString* detail,
                   int minimumSize = 0)
{
    const auto value = object.value(name);
    if (!value.isArray() || value.toArray().size() < minimumSize)
    {
        if (detail)
            *detail
                = QStringLiteral("%1 must be an array with at least %2 entries")
                      .arg(name)
                      .arg(minimumSize);
        return false;
    }
    if (result)
        *result = value.toArray();
    return true;
}

bool validatePoint(const QJsonValue& value, QString* detail)
{
    if (!value.isObject())
    {
        if (detail)
            *detail = QStringLiteral("points entries must be objects");
        return false;
    }
    const auto point = value.toObject();
    return requiredNumber(point, "lon", nullptr, detail, -180.0, 180.0)
           && requiredNumber(point, "lat", nullptr, detail, -90.0, 90.0)
           && optionalNumber(point, "alt", detail);
}

bool validatePoints(const QJsonObject& object, int minimumSize, QString* detail)
{
    QJsonArray points;
    if (!requiredArray(object, "points", &points, detail, minimumSize))
        return false;
    for (const auto& point : points)
        if (!validatePoint(point, detail))
            return false;
    return true;
}

bool validateUser(const QJsonValue& value, QString* detail)
{
    if (!value.isObject())
    {
        if (detail)
            *detail = QStringLiteral("user entries must be objects");
        return false;
    }
    const auto user = value.toObject();
    return requiredInteger(user, "id", nullptr, detail, 0)
           && requiredString(user, "name", nullptr, detail);
}

bool validateStatusFeatures(const QJsonObject& features, QString* detail)
{
    qint64 length = 0;
    qint64 port = 0;
    QJsonArray criterion;
    if (!requiredInteger(features,
                         "len",
                         &length,
                         detail,
                         1,
                         MaxExactJsonInteger)
        || !requiredString(features, "sourceAddr", nullptr, detail)
        || !requiredInteger(features, "sourcePort", &port, detail, 1, 65535)
        || !requiredArray(features, "criterion", &criterion, detail))
        return false;

    for (const auto& value : criterion)
    {
        if (!value.isObject())
        {
            if (detail)
                *detail = QStringLiteral("criterion entries must be objects");
            return false;
        }
        const auto item = value.toObject();
        if (!requiredInteger(item, "index", nullptr, detail, 0, length - 1)
            || !requiredInteger(item, "value", nullptr, detail, 0, 255))
            return false;
    }
    return true;
}

bool validateSoftware(const QJsonValue& value, QString* detail)
{
    if (!value.isObject())
    {
        if (detail)
            *detail = QStringLiteral("soft entries must be objects");
        return false;
    }
    const auto software = value.toObject();
    QString reportFlag;
    if (!requiredInteger(software, "id", nullptr, detail, 0)
        || !requiredString(software, "name", nullptr, detail)
        || !requiredString(software, "path", nullptr, detail)
        || !requiredString(software, "paras", nullptr, detail, false)
        || !requiredString(software, "reportFlag", &reportFlag, detail, false)
        || (reportFlag != QStringLiteral("0")
            && reportFlag != QStringLiteral("1")))
    {
        if (detail && reportFlag != QStringLiteral("0")
            && reportFlag != QStringLiteral("1"))
            *detail = QStringLiteral("reportFlag must be '0' or '1'");
        return false;
    }
    if (!software.contains("statusFeatures"))
        return true;
    if (reportFlag != QStringLiteral("1"))
    {
        if (detail)
            *detail = QStringLiteral(
                "statusFeatures is only valid when reportFlag is '1'");
        return false;
    }
    QJsonObject features;
    return requiredObject(software, "statusFeatures", &features, detail)
           && validateStatusFeatures(features, detail);
}

bool validateHost(const QJsonValue& value, QString* detail)
{
    if (!value.isObject())
    {
        if (detail)
            *detail = QStringLiteral("hosts entries must be objects");
        return false;
    }
    const auto host = value.toObject();
    QJsonArray software;
    if (!requiredInteger(host, "id", nullptr, detail, 0)
        || !requiredString(host, "name", nullptr, detail)
        || !requiredString(host, "ipv4Addr", nullptr, detail)
        || !requiredInteger(host, "proxyPort", nullptr, detail, 1, 65535)
        || !requiredArray(host, "soft", &software, detail))
        return false;
    for (const auto& item : software)
        if (!validateSoftware(item, detail))
            return false;
    return true;
}

bool validateSeat(const QJsonObject& seat, bool engineSeat, QString* detail)
{
    QJsonArray hosts;
    QJsonArray users;
    if (!requiredInteger(seat, "id", nullptr, detail, 0)
        || !requiredString(seat, "name", nullptr, detail)
        || !requiredArray(seat, "hosts", &hosts, detail)
        || !requiredArray(seat, "user", &users, detail))
        return false;
    if (engineSeat && !users.isEmpty())
    {
        if (detail)
            *detail = QStringLiteral("engineSeat.user must be an empty array");
        return false;
    }
    for (const auto& host : hosts)
        if (!validateHost(host, detail))
            return false;
    for (const auto& user : users)
        if (!validateUser(user, detail))
            return false;
    return true;
}

bool validatePlane(const QJsonValue& value,
                   PublishedAircraft* aircraft,
                   QString* detail)
{
    if (!value.isObject())
    {
        if (detail)
            *detail = QStringLiteral("planes entries must be objects");
        return false;
    }
    const auto plane = value.toObject();
    qint64 planeId = 0;
    QString typeCode;
    QString planeCode;
    QString name;
    QJsonArray seats;
    if (!requiredInteger(plane, "planeId", &planeId, detail, 0)
        || !requiredString(plane, "typeCode", &typeCode, detail)
        || !requiredString(plane, "planeCode", &planeCode, detail)
        || !requiredString(plane, "name", &name, detail)
        || !requiredArray(plane, "seats", &seats, detail))
        return false;
    AircraftCode code;
    if (!parseHexCode(typeCode, &code.typeCode))
    {
        if (detail)
            *detail = QStringLiteral(
                "typeCode must be a 32-bit hexadecimal string");
        return false;
    }
    if (!parseHexCode(planeCode, &code.planeCode))
    {
        if (detail)
            *detail = QStringLiteral(
                "planeCode must be a 32-bit hexadecimal string");
        return false;
    }
    for (const auto& seatValue : seats)
    {
        if (!seatValue.isObject())
        {
            if (detail)
                *detail = QStringLiteral("seats entries must be objects");
            return false;
        }
        if (!validateSeat(seatValue.toObject(), false, detail))
            return false;
    }
    if (aircraft)
        *aircraft = PublishedAircraft{planeId, std::move(name), code};
    return true;
}

bool validateSubject(const QJsonObject& object, QString* detail)
{
    return requiredInteger(object, "id", nullptr, detail, 0)
           && requiredString(object, "name", nullptr, detail)
           && requiredInteger(object, "type", nullptr, detail)
           && requiredString(object, "code", nullptr, detail);
}

bool validateScenario(const QJsonObject& object, QString* detail)
{
    return requiredInteger(object, "id", nullptr, detail, 0)
           && requiredString(object, "name", nullptr, detail)
           && requiredString(object, "url", nullptr, detail);
}

bool validateEvalInfo(const QJsonObject& object, QString* detail)
{
    return requiredString(object, "schemeCode", nullptr, detail)
           && requiredString(object, "schemeName", nullptr, detail)
           && requiredInteger(object, "promptDisMode", nullptr, detail);
}

bool validateOptionalTrainObjects(const QJsonObject& object,
                                  bool requirePublishObjects,
                                  bool requireEndObjects,
                                  QList<PublishedAircraft>* aircraft,
                                  QString* detail)
{
    QJsonObject subject;
    QJsonObject scenario;
    QJsonArray planes;
    QJsonObject engineSeat;
    const auto requireCommon = requirePublishObjects || requireEndObjects;

    if ((requireCommon || object.contains("subject"))
        && (!requiredObject(object, "subject", &subject, detail)
            || !validateSubject(subject, detail)))
        return false;
    if ((requireCommon || object.contains("scenario"))
        && (!requiredObject(object, "scenario", &scenario, detail)
            || !validateScenario(scenario, detail)))
        return false;
    if ((requireCommon || object.contains("planes"))
        && !requiredArray(object, "planes", &planes, detail))
        return false;
    QList<PublishedAircraft> parsedAircraft;
    parsedAircraft.reserve(planes.size());
    for (const auto& plane : planes)
    {
        PublishedAircraft parsed;
        if (!validatePlane(plane, &parsed, detail))
            return false;
        parsedAircraft.append(std::move(parsed));
    }

    if ((requirePublishObjects || object.contains("engineSeat"))
        && (!requiredObject(object, "engineSeat", &engineSeat, detail)
            || !validateSeat(engineSeat, true, detail)))
        return false;

    if (object.contains("evalInfo"))
    {
        QJsonObject evalInfo;
        if (!requiredObject(object, "evalInfo", &evalInfo, detail)
            || !validateEvalInfo(evalInfo, detail))
            return false;
    }
    if (aircraft)
        *aircraft = std::move(parsedAircraft);
    return true;
}

bool parseTrainControl(const QJsonObject& object,
                       ControlRequest* request,
                       QString* detail)
{
    qint64 trainId = 0;
    if (!requiredInteger(object, "trainId", &trainId, detail, 0))
        return false;

    if (object.contains("operation"))
    {
        QString operation;
        qint64 airplaneId = 0;
        qint64 seatId = 0;
        qint64 hostId = 0;
        qint64 softwareId = 0;
        if (!requiredString(object, "operation", &operation, detail)
            || operation != QStringLiteral("restart-software"))
        {
            if (detail)
                *detail
                    = QStringLiteral("operation must be 'restart-software'");
            return false;
        }
        if (!requiredInteger(object, "airplaneId", &airplaneId, detail, 0)
            || !requiredInteger(object, "seatId", &seatId, detail, 0)
            || !requiredInteger(object, "computerHostId", &hostId, detail, 0)
            || !requiredInteger(object, "softwareId", &softwareId, detail, 0))
            return false;
        *request = RestartSoftwareRequest{trainId,
                                          airplaneId,
                                          seatId,
                                          hostId,
                                          softwareId,
                                          object};
        return true;
    }

    qint64 state = 0;
    if (!requiredInteger(object, "state", &state, detail, 1, 10))
        return false;
    if (state == 8)
    {
        if (detail)
            *detail = QStringLiteral(
                "state 8 is handled locally and is not an HTTP operation");
        return false;
    }
    if (!optionalInteger(object, "speed", detail))
        return false;
    if (state == 10 && !object.contains("speed"))
    {
        if (detail)
            *detail = QStringLiteral("speed is required when state is 10");
        return false;
    }
    if ((state == 6 || state == 7)
        && (!requiredString(object, "recordName", nullptr, detail)
            || !requiredString(object, "recordTag", nullptr, detail)))
        return false;
    if (state != 6 && state != 7
        && (object.contains("recordName") || object.contains("recordTag")))
    {
        if (detail)
            *detail = QStringLiteral(
                "recordName and recordTag are only valid for states 6 and 7");
        return false;
    }
    if (state != 1
        && (object.contains("engineSeat") || object.contains("evalInfo")))
    {
        if (detail)
            *detail = QStringLiteral(
                "engineSeat and evalInfo are only valid when state is 1");
        return false;
    }
    if (state != 1 && state != 5
        && (object.contains("subject") || object.contains("scenario")
            || object.contains("planes")))
    {
        if (detail)
            *detail = QStringLiteral(
                "subject, scenario and planes are only valid for states 1 and "
                "5");
        return false;
    }
    QList<PublishedAircraft> aircraft;
    if (!validateOptionalTrainObjects(object,
                                      state == 1,
                                      state == 5,
                                      &aircraft,
                                      detail))
        return false;
    *request = TrainControlRequest{trainId,
                                   int(state),
                                   std::move(aircraft),
                                   object};
    return true;
}

bool parseWeather(const QJsonObject& object,
                  ControlRequest* request,
                  QString* detail)
{
    qint64 guid = 0;
    qint64 trainId = 0;
    if (!requiredInteger(object, "guid", &guid, detail, 0)
        || !requiredInteger(object, "trainId", &trainId, detail, 0)
        || !optionalString(object, "name", detail)
        || !optionalInteger(object, "type", detail)
        || !requiredInteger(object, "cloud", nullptr, detail)
        || !requiredInteger(object, "fog", nullptr, detail)
        || !requiredInteger(object, "rain", nullptr, detail)
        || !requiredInteger(object, "snow", nullptr, detail)
        || !optionalInteger(object, "windPower", detail)
        || !optionalNumber(object, "windDirection", detail)
        || !optionalNumber(object, "windSpeed", detail)
        || !optionalInteger(object, "cloudBase", detail)
        || !optionalInteger(object, "visibility", detail)
        || !optionalInteger(object, "gustFlag", detail, 0, 1)
        || !optionalInteger(object, "thunderstorm", detail, 0, 1)
        || !optionalInteger(object, "freezeLevel", detail)
        || !validatePoints(object, 3, detail))
        return false;
    *request = WeatherRequest{trainId, guid, object};
    return true;
}

bool parseEmi(const QJsonObject& object,
              ControlRequest* request,
              QString* detail)
{
    qint64 guid = 0;
    qint64 trainId = 0;
    if (!requiredInteger(object, "guid", &guid, detail, 0)
        || !requiredInteger(object, "trainId", &trainId, detail, 0)
        || !optionalString(object, "name", detail)
        || !requiredInteger(object, "side", nullptr, detail, 1, 3)
        || !requiredInteger(object, "type", nullptr, detail)
        || !requiredInteger(object, "emiBand", nullptr, detail)
        || !optionalNumber(object, "power", detail)
        || !optionalInteger(object, "frequency", detail)
        || !optionalNumber(object, "direction", detail)
        || !optionalNumber(object, "amplitude", detail)
        || !optionalNumber(object, "distance", detail)
        || !requiredNumber(object, "lon", nullptr, detail, -180.0, 180.0)
        || !requiredNumber(object, "lat", nullptr, detail, -90.0, 90.0)
        || !optionalNumber(object, "alt", detail))
        return false;
    *request = EmiRequest{trainId, guid, object};
    return true;
}

bool parseTag(const QJsonObject& object,
              ControlRequest* request,
              QString* detail)
{
    qint64 trainId = 0;
    qint64 state = 0;
    if (!requiredInteger(object, "trainId", &trainId, detail, 0)
        || !requiredInteger(object, "state", &state, detail, 1, 2))
        return false;
    *request = TagControlRequest{trainId, int(state), object};
    return true;
}

bool parseVirtualTroops(const QJsonObject& object,
                        ControlRequest* request,
                        QString* detail)
{
    qint64 sequence = 0;
    qint64 trainId = 0;
    if (!requiredInteger(object, "seqs", &sequence, detail, 0)
        || !requiredInteger(object, "trainId", &trainId, detail, 0)
        || !requiredInteger(object, "type", nullptr, detail)
        || !requiredInteger(object, "side", nullptr, detail, 1, 3)
        || !requiredString(object, "name", nullptr, detail)
        || !validatePoints(object, 1, detail))
        return false;
    if (object.contains("entityId") && !object.value("entityId").isNull()
        && !optionalInteger(object, "entityId", detail, 0))
        return false;
    *request = VirtualTroopsRequest{trainId, sequence, object};
    return true;
}

bool parseTimeControl(const QJsonObject& object,
                      ControlRequest* request,
                      QString* detail)
{
    qint64 trainId = 0;
    qint64 timeType = 0;
    if (!requiredInteger(object, "trainId", &trainId, detail, 0)
        || !requiredInteger(object, "seasonType", nullptr, detail, 1, 4)
        || !requiredInteger(object, "timeType", &timeType, detail, 1, 2))
        return false;
    if (timeType == 1)
    {
        QString dynamicTime;
        if (!requiredString(object, "dynamicTime", &dynamicTime, detail)
            || !QRegularExpression(QStringLiteral("^[0-9]{6}$"))
                    .match(dynamicTime)
                    .hasMatch()
            || !QTime::fromString(dynamicTime, QStringLiteral("HHmmss"))
                    .isValid())
        {
            if (detail)
                *detail
                    = QStringLiteral("dynamicTime must be a valid HHmmss time");
            return false;
        }
        if (object.contains("period"))
        {
            if (detail)
                *detail = QStringLiteral(
                    "period must be absent when timeType is 1");
            return false;
        }
    }
    else
    {
        if (!requiredInteger(object, "period", nullptr, detail, 1, 4))
            return false;
        if (object.contains("dynamicTime"))
        {
            if (detail)
                *detail = QStringLiteral(
                    "dynamicTime must be absent when timeType is 2");
            return false;
        }
    }
    *request = TimeControlRequest{trainId, int(timeType), object};
    return true;
}

bool parseEmergency(const QJsonObject& object,
                    ControlRequest* request,
                    QString* detail)
{
    qint64 guid = 0;
    qint64 trainId = 0;
    qint64 airplaneId = 0;
    qint64 state = 0;
    if (!requiredInteger(object, "guid", &guid, detail, 0)
        || !requiredInteger(object, "trainId", &trainId, detail, 0)
        || !requiredInteger(object, "airplaneId", &airplaneId, detail, 0)
        || !requiredString(object, "name", nullptr, detail)
        || !requiredString(object, "code", nullptr, detail)
        || !requiredInteger(object, "state", &state, detail, 0, 1)
        || !optionalString(object, "userName", detail))
        return false;
    *request = EmergencyRequest{trainId,
                                guid,
                                airplaneId,
                                int(state),
                                object};
    return true;
}

}  // namespace

QString requestTypeName(const ControlRequest& request)
{
    return std::visit(
        [](const auto& value) -> QString {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, TrainControlRequest>)
                return QStringLiteral("train-control");
            else if constexpr (std::is_same_v<T, RestartSoftwareRequest>)
                return QStringLiteral("restart-software");
            else if constexpr (std::is_same_v<T, WeatherRequest>)
                return QStringLiteral("weather");
            else if constexpr (std::is_same_v<T, EmiRequest>)
                return QStringLiteral("emi");
            else if constexpr (std::is_same_v<T, TagControlRequest>)
                return QStringLiteral("tag-control");
            else if constexpr (std::is_same_v<T, VirtualTroopsRequest>)
                return QStringLiteral("virtual-troops");
            else if constexpr (std::is_same_v<T, TimeControlRequest>)
                return QStringLiteral("time-control");
            else
                return QStringLiteral("emergency");
        },
        request);
}

qint64 requestTrainId(const ControlRequest& request)
{
    return std::visit(
        [](const auto& value) {
            return value.trainId;
        },
        request);
}

ControlRequestKind requestKind(const ControlRequest& request)
{
    return std::visit(
        [](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, TrainControlRequest>)
                return ControlRequestKind::TrainControl;
            else if constexpr (std::is_same_v<T, RestartSoftwareRequest>)
                return ControlRequestKind::RestartSoftware;
            else if constexpr (std::is_same_v<T, WeatherRequest>)
                return ControlRequestKind::Weather;
            else if constexpr (std::is_same_v<T, EmiRequest>)
                return ControlRequestKind::Emi;
            else if constexpr (std::is_same_v<T, TagControlRequest>)
                return ControlRequestKind::TagControl;
            else if constexpr (std::is_same_v<T, VirtualTroopsRequest>)
                return ControlRequestKind::VirtualTroops;
            else if constexpr (std::is_same_v<T, TimeControlRequest>)
                return ControlRequestKind::TimeControl;
            else
                return ControlRequestKind::Emergency;
        },
        request);
}

bool validateRequest(const QString& path,
                     const QJsonObject& object,
                     ControlRequest* request,
                     QString* detail)
{
    if (!request)
    {
        if (detail)
            *detail = QStringLiteral("Internal error");
        return false;
    }
    bool valid = false;
    if (path == QStringLiteral("/trainControl"))
        valid = parseTrainControl(object, request, detail);
    else if (path == QStringLiteral("/sendWeather"))
        valid = parseWeather(object, request, detail);
    else if (path == QStringLiteral("/sendEMI"))
        valid = parseEmi(object, request, detail);
    else if (path == QStringLiteral("/showTagControl"))
        valid = parseTag(object, request, detail);
    else if (path == QStringLiteral("/sendVirtualTroops"))
        valid = parseVirtualTroops(object, request, detail);
    else if (path == QStringLiteral("/sendTime"))
        valid = parseTimeControl(object, request, detail);
    else if (path == QStringLiteral("/sendEmergency"))
        valid = parseEmergency(object, request, detail);
    return valid;
}

}  // namespace TengdenSimulator
