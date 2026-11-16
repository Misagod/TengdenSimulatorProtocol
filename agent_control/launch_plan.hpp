#pragma once

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <scenario/scenario_types.hpp>

namespace TengdenSimulator {

struct LaunchTask
{
    qint64 seatId = 0;
    qint64 softwareId = 0;
    QString name;
    QString path;
    QString arguments;
    QString reportFlag;
};

struct HostLaunchBatch
{
    qint64 planeId = 0;
    AircraftCode aircraft;
    qint64 hostId = 0;
    QList<LaunchTask> tasks;
};

struct LaunchPlan
{
    qint64 trainId = 0;
    QMap<qint64, HostLaunchBatch> hosts;
};

bool buildLaunchPlan(const QJsonObject& publish,
                     LaunchPlan* plan,
                     QString* error);

}  // namespace TengdenSimulator
