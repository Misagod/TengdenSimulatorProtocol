#include <QJsonArray>
#include <QSet>
#include <agent_control/launch_plan.hpp>

namespace TengdenSimulator {
namespace {

bool code(const QJsonObject& object, const char* name, quint32* value)
{
    const auto field = object.value(QLatin1String(name));
    return field.isString() && parseHexCode(field.toString(), value);
}

}  // namespace

bool buildLaunchPlan(const QJsonObject& publish,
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
    parsed.trainId = qint64(publish.value("trainId").toDouble());
    QSet<QString> taskKeys;
    for (const auto& value : publish.value("planes").toArray())
    {
        const auto plane = value.toObject();
        AircraftCode aircraft;
        if (!code(plane, "typeCode", &aircraft.typeCode)
            || !code(plane, "planeCode", &aircraft.planeCode))
        {
            if (error)
                *error = QStringLiteral(
                    "Every published plane must contain valid aircraft codes");
            return false;
        }
        const auto planeId = qint64(plane.value("planeId").toDouble());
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
                    && existing->planeId != planeId)
                {
                    if (error)
                        *error = QStringLiteral(
                                     "Host %1 is assigned to multiple planes")
                                     .arg(hostId);
                    return false;
                }
                auto& batch = parsed.hosts[hostId];
                batch.planeId = planeId;
                batch.aircraft = aircraft;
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
