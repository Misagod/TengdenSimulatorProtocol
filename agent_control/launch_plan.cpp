#include <QDir>
#include <QJsonArray>
#include <QSet>
#include <agent_control/launch_plan.hpp>

namespace TengdenSimulator {
namespace {

QString softwareKey(qint64 hostId, qint64 softwareId)
{
    return QStringLiteral("%1:%2").arg(hostId).arg(softwareId);
}

QString softwarePathKey(qint64 hostId, const QString& path)
{
    const auto normalized
        = QDir::cleanPath(QDir::fromNativeSeparators(path)).toCaseFolded();
    return QStringLiteral("%1:%2").arg(hostId).arg(normalized);
}

bool appendSeat(const QJsonObject& seat,
                LaunchTaskOwner owner,
                const std::optional<AircraftLaunchContext>& aircraft,
                LaunchPlan* plan,
                QSet<QString>* taskKeys,
                QSet<QString>* pathKeys,
                QString* error)
{
    const auto seatId = qint64(seat.value("id").toDouble());
    for (const auto& hostValue : seat.value("hosts").toArray())
    {
        const auto host = hostValue.toObject();
        const auto hostId = qint64(host.value("id").toDouble());
        auto& batch = plan->hosts[hostId];
        batch.hostId = hostId;
        if (aircraft)
        {
            if (batch.aircraft
                && batch.aircraft->planeId != aircraft->planeId)
            {
                if (error)
                    *error = QStringLiteral(
                                 "Host %1 is assigned to multiple planes")
                                 .arg(hostId);
                return false;
            }
            batch.aircraft = aircraft;
        }

        for (const auto& softValue : host.value("soft").toArray())
        {
            const auto soft = softValue.toObject();
            const auto softwareId = qint64(soft.value("id").toDouble());
            const auto taskKey = softwareKey(hostId, softwareId);
            if (taskKeys->contains(taskKey))
            {
                if (error)
                    *error = QStringLiteral(
                                 "Duplicate hostId + softwareId in launch "
                                 "plan: %1")
                                 .arg(taskKey);
                return false;
            }
            const auto pathKey
                = softwarePathKey(hostId, soft.value("path").toString());
            if (pathKeys->contains(pathKey))
            {
                if (error)
                    *error = QStringLiteral(
                                 "Duplicate executable path on host %1 in "
                                 "launch plan: %2")
                                 .arg(hostId)
                                 .arg(soft.value("path").toString());
                return false;
            }
            taskKeys->insert(taskKey);
            pathKeys->insert(pathKey);
            batch.tasks.append({owner,
                                seatId,
                                softwareId,
                                soft.value("name").toString(),
                                soft.value("path").toString(),
                                soft.value("paras").toString(),
                                soft.value("reportFlag").toString()});
        }
    }
    return true;
}

}  // namespace

bool buildLaunchPlan(const TrainControlRequest& publish,
                     LaunchPlan* plan,
                     QString* error)
{
    if (!plan)
    {
        if (error)
            *error = QStringLiteral("Missing launch plan output");
        return false;
    }
    LaunchPlan parsed;
    parsed.trainId = publish.trainId;
    const auto planes = publish.source.value("planes").toArray();
    if (planes.size() != publish.aircraft.size())
    {
        if (error)
            *error = QStringLiteral("Published aircraft data is inconsistent");
        return false;
    }
    QSet<QString> taskKeys;
    QSet<QString> pathKeys;
    for (qsizetype index = 0; index < planes.size(); ++index)
    {
        const auto plane = planes.at(index).toObject();
        const auto& aircraft = publish.aircraft.at(index);
        const AircraftLaunchContext aircraftContext{aircraft.planeId,
                                                    aircraft.code};
        for (const auto& seatValue : plane.value("seats").toArray())
            if (!appendSeat(seatValue.toObject(),
                            LaunchTaskOwner::Aircraft,
                            aircraftContext,
                            &parsed,
                            &taskKeys,
                            &pathKeys,
                            error))
                return false;
    }
    if (!appendSeat(publish.source.value("engineSeat").toObject(),
                    LaunchTaskOwner::EngineSeat,
                    std::nullopt,
                    &parsed,
                    &taskKeys,
                    &pathKeys,
                    error))
        return false;
    for (auto iterator = parsed.hosts.begin(); iterator != parsed.hosts.end();)
        if (iterator->tasks.isEmpty())
            iterator = parsed.hosts.erase(iterator);
        else
            ++iterator;
    *plan = std::move(parsed);
    return true;
}

}  // namespace TengdenSimulator
