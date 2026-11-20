#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <core/control_request.hpp>
#include <optional>

namespace TengdenSimulator {

enum class LaunchTaskOwner
{
    Aircraft,
    EngineSeat
};

struct LaunchTask
{
    LaunchTaskOwner owner = LaunchTaskOwner::Aircraft;
    qint64 seatId = 0;
    qint64 softwareId = 0;
    QString name;
    QString path;
    QString arguments;
    QString reportFlag;
};

struct AircraftLaunchContext
{
    qint64 planeId = 0;
    AircraftCode code;
};

struct HostLaunchBatch
{
    qint64 hostId = 0;
    std::optional<AircraftLaunchContext> aircraft;
    QList<LaunchTask> tasks;
};

struct LaunchPlan
{
    qint64 trainId = 0;
    QMap<qint64, HostLaunchBatch> hosts;
};

bool buildLaunchPlan(const TrainControlRequest& publish,
                     LaunchPlan* plan,
                     QString* error);

}  // namespace TengdenSimulator
