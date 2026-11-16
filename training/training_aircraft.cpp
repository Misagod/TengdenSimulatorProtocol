#include <QJsonArray>
#include <training/training_aircraft.hpp>

namespace TengdenSimulator {

const QList<TrainingAircraft>& TrainingAircraftCatalog::all() const noexcept
{
    return m_aircraft;
}

const TrainingAircraft* TrainingAircraftCatalog::findByPlaneId(
    qint64 planeId) const
{
    const auto found = m_byPlaneId.constFind(planeId);
    return found == m_byPlaneId.cend() ? nullptr : &m_aircraft.at(found.value());
}

const TrainingAircraft* TrainingAircraftCatalog::findByCode(
    const AircraftCode& code) const
{
    const auto found = m_byCode.constFind(code);
    return found == m_byCode.cend() ? nullptr : &m_aircraft.at(found.value());
}

bool TrainingAircraftCatalog::isEmpty() const noexcept
{
    return m_aircraft.isEmpty();
}

bool buildTrainingAircraftCatalog(
    const QJsonObject& publish,
    const QList<ScenarioAirplane>& scenarioAirplanes,
    TrainingAircraftCatalog* catalog,
    QString* error)
{
    if (!catalog)
    {
        if (error)
            *error = QStringLiteral("Missing training aircraft catalog output");
        return false;
    }

    const auto planes = publish.value("planes").toArray();
    if (planes.isEmpty())
    {
        if (error)
            *error = QStringLiteral("planes must contain at least one aircraft");
        return false;
    }

    QHash<AircraftCode, QList<const ScenarioAirplane*>> scenarioByCode;
    for (const auto& airplane : scenarioAirplanes)
        scenarioByCode[airplane.code].append(&airplane);

    TrainingAircraftCatalog parsed;
    parsed.m_aircraft.reserve(planes.size());
    for (const auto& value : planes)
    {
        const auto plane = value.toObject();
        const auto planeId = qint64(plane.value("planeId").toDouble(-1));
        AircraftCode code;
        if (planeId < 0
            || !parseHexCode(plane.value("typeCode").toString(),
                             &code.typeCode)
            || !parseHexCode(plane.value("planeCode").toString(),
                             &code.planeCode))
        {
            if (error)
                *error = QStringLiteral(
                    "Every published plane must contain a valid planeId, "
                    "typeCode and planeCode");
            return false;
        }
        if (parsed.m_byPlaneId.contains(planeId))
        {
            if (error)
                *error = QStringLiteral("Duplicate planeId in training: %1")
                             .arg(planeId);
            return false;
        }
        if (parsed.m_byCode.contains(code))
        {
            if (error)
                *error = QStringLiteral(
                             "Duplicate typeCode + planeCode in training: %1 + %2")
                             .arg(normalizedHexCode(code.typeCode),
                                  normalizedHexCode(code.planeCode));
            return false;
        }

        const auto matches = scenarioByCode.value(code);
        if (matches.size() != 1)
        {
            if (error)
                *error = matches.isEmpty()
                             ? QStringLiteral(
                                   "Published plane %1 is missing from scenario.xml")
                                   .arg(planeId)
                             : QStringLiteral(
                                   "Published plane %1 occurs multiple times in scenario.xml")
                                   .arg(planeId);
            return false;
        }

        const auto index = parsed.m_aircraft.size();
        parsed.m_aircraft.append({planeId,
                                  plane.value("name").toString(),
                                  code,
                                  *matches.constFirst()});
        parsed.m_byPlaneId.insert(planeId, index);
        parsed.m_byCode.insert(code, index);
    }

    *catalog = std::move(parsed);
    return true;
}

}  // namespace TengdenSimulator
