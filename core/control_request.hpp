#pragma once

#include <QJsonObject>
#include <QString>
#include <variant>

namespace TengdenSimulator {

enum class ControlRequestKind
{
    TrainControl,
    RestartSoftware,
    Weather,
    Emi,
    TagControl,
    VirtualTroops,
    TimeControl,
    Emergency
};

struct TrainControlRequest
{
    qint64 trainId = 0;
    int state = 0;
    QJsonObject source;
};

struct RestartSoftwareRequest
{
    qint64 trainId = 0;
    qint64 airplaneId = 0;
    qint64 seatId = 0;
    qint64 computerHostId = 0;
    qint64 softwareId = 0;
    QJsonObject source;
};

struct WeatherRequest
{
    qint64 trainId = 0;
    qint64 guid = 0;
    QJsonObject source;
};

struct EmiRequest
{
    qint64 trainId = 0;
    qint64 guid = 0;
    QJsonObject source;
};

struct TagControlRequest
{
    qint64 trainId = 0;
    int state = 0;
    QJsonObject source;
};

struct VirtualTroopsRequest
{
    qint64 trainId = 0;
    qint64 sequence = 0;
    QJsonObject source;
};

struct TimeControlRequest
{
    qint64 trainId = 0;
    int timeType = 0;
    QJsonObject source;
};

struct EmergencyRequest
{
    qint64 trainId = 0;
    qint64 guid = 0;
    qint64 airplaneId = 0;
    int state = 0;
    QJsonObject source;
};

using ControlRequest = std::variant<TrainControlRequest,
                                    RestartSoftwareRequest,
                                    WeatherRequest,
                                    EmiRequest,
                                    TagControlRequest,
                                    VirtualTroopsRequest,
                                    TimeControlRequest,
                                    EmergencyRequest>;

QString requestTypeName(const ControlRequest& request);
qint64 requestTrainId(const ControlRequest& request);
ControlRequestKind requestKind(const ControlRequest& request);

}  // namespace TengdenSimulator
