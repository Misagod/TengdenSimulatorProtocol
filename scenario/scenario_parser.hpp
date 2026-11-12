#pragma once

#include <QByteArray>
#include <scenario/scenario_types.hpp>

namespace TengdenSimulator {

bool parseScenarioAirplanes(const QByteArray& xml,
                            QList<ScenarioAirplane>* airplanes,
                            QString* error);

bool selectScenarioAirplane(const QList<ScenarioAirplane>& airplanes,
                            const AircraftCode& wanted,
                            ScenarioAirplane* selected,
                            QString* error);

}  // namespace TengdenSimulator
