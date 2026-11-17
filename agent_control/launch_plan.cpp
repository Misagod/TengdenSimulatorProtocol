#include <QJsonArray>
#include <QSet>
#include <agent_control/launch_plan.hpp>

namespace TengdenSimulator {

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
    for (qsizetype index = 0; index < planes.size(); ++index)
    {
        const auto plane = planes.at(index).toObject();
        const auto& aircraft = publish.aircraft.at(index);
        for (const auto& seatValue : plane.value("seats").toArray())
        {
            const auto seat = seatValue.toObject();
            const auto seatId = qint64(seat.value("id").toDouble());
            for (const auto& hostValue : seat.value("hosts").toArray())
            {
                const auto host = hostValue.toObject();
                const auto hostId = qint64(host.value("id").toDouble());
                auto existing = parsed.hosts.find(hostId);
                if (existing != parsed.hosts.end()
                    && existing->planeId != aircraft.planeId)
                {
                    if (error)
                        *error = QStringLiteral(
                                     "Host %1 is assigned to multiple planes")
                                     .arg(hostId);
                    return false;
                }
                auto& batch = parsed.hosts[hostId];
                batch.planeId = aircraft.planeId;
                batch.aircraft = aircraft.code;
                batch.hostId = hostId;
                for (const auto& softValue : host.value("soft").toArray())
                {
                    const auto soft = softValue.toObject();
                    const auto softwareId
                        = qint64(soft.value("id").toDouble());
                    const auto key
                        = QStringLiteral("%1:%2").arg(hostId).arg(softwareId);
                    if (taskKeys.contains(key))
                    {
                        if (error)
                            *error = QStringLiteral(
                                         "Duplicate hostId + softwareId in "
                                         "launch plan: %1")
                                         .arg(key);
                        return false;
                    }
                    taskKeys.insert(key);
                    batch.tasks.append({seatId,
                                        softwareId,
                                        soft.value("name").toString(),
                                        soft.value("path").toString(),
                                        soft.value("paras").toString(),
                                        soft.value("reportFlag").toString()});
                }
            }
        }
    }
    for (auto iterator = parsed.hosts.begin(); iterator != parsed.hosts.end();)
        if (iterator->tasks.isEmpty())
            iterator = parsed.hosts.erase(iterator);
        else
            ++iterator;
    *plan = std::move(parsed);
    return true;
}

}  // namespace TengdenSimulator
