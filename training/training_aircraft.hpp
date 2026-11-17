#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QUrl>
#include <core/control_request.hpp>
#include <scenario/scenario_types.hpp>

namespace TengdenSimulator {

struct TrainingAircraft
{
    qint64 planeId = 0;
    QString name;
    AircraftCode code;
    ScenarioAirplane scenarioAirplane;
};

class TrainingAircraftCatalog final
{
public:
    const QList<TrainingAircraft>& all() const noexcept;
    const TrainingAircraft* findByPlaneId(qint64 planeId) const;
    const TrainingAircraft* findByCode(const AircraftCode& code) const;
    bool isEmpty() const noexcept;

private:
    friend bool buildTrainingAircraftCatalog(
        const TrainControlRequest& publish,
        const QList<ScenarioAirplane>& scenarioAirplanes,
        TrainingAircraftCatalog* catalog,
        QString* error);

    QList<TrainingAircraft> m_aircraft;
    QHash<qint64, qsizetype> m_byPlaneId;
    QHash<AircraftCode, qsizetype> m_byCode;
};

bool buildTrainingAircraftCatalog(
    const TrainControlRequest& publish,
    const QList<ScenarioAirplane>& scenarioAirplanes,
    TrainingAircraftCatalog* catalog,
    QString* error);

struct ActiveTraining
{
    qint64 trainId = 0;
    qint64 scenarioId = 0;
    QUrl scenarioUrl;
    TrainingAircraftCatalog aircraft;
};

}  // namespace TengdenSimulator
