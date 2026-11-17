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
    const TrainControlRequest& publish,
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

    if (publish.aircraft.isEmpty())
    {
        if (error)
            *error = QStringLiteral("planes must contain at least one aircraft");
        return false;
    }

    QHash<AircraftCode, QList<const ScenarioAirplane*>> scenarioByCode;
    for (const auto& airplane : scenarioAirplanes)
        scenarioByCode[airplane.code].append(&airplane);

    TrainingAircraftCatalog parsed;
    parsed.m_aircraft.reserve(publish.aircraft.size());
    for (const auto& aircraft : publish.aircraft)
    {
        if (parsed.m_byPlaneId.contains(aircraft.planeId))
        {
            if (error)
                *error = QStringLiteral("Duplicate planeId in training: %1")
                             .arg(aircraft.planeId);
            return false;
        }
        if (parsed.m_byCode.contains(aircraft.code))
        {
            if (error)
                *error = QStringLiteral(
                             "Duplicate typeCode + planeCode in training: %1 + %2")
                             .arg(normalizedHexCode(aircraft.code.typeCode),
                                  normalizedHexCode(aircraft.code.planeCode));
            return false;
        }

        const auto matches = scenarioByCode.value(aircraft.code);
        if (matches.size() != 1)
        {
            if (error)
                *error = matches.isEmpty()
                             ? QStringLiteral(
                                   "Published plane %1 is missing from scenario.xml")
                                   .arg(aircraft.planeId)
                             : QStringLiteral(
                                   "Published plane %1 occurs multiple times in scenario.xml")
                                   .arg(aircraft.planeId);
            return false;
        }

        const auto index = parsed.m_aircraft.size();
        parsed.m_aircraft.append({aircraft.planeId,
                                  aircraft.name,
                                  aircraft.code,
                                  *matches.constFirst()});
        parsed.m_byPlaneId.insert(aircraft.planeId, index);
        parsed.m_byCode.insert(aircraft.code, index);
    }

    *catalog = std::move(parsed);
    return true;
}

}  // namespace TengdenSimulator
