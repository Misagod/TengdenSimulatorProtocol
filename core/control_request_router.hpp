#pragma once

#include <QList>
#include <QString>
#include <core/control_request.hpp>
#include <training/training_aircraft.hpp>

namespace TengdenSimulator {

enum class ControlAction
{
    PublishTraining,
    StopTraining,
    RestartSoftware,
    SimulatorCommand
};

struct RoutedControlRequest
{
    ControlAction action = ControlAction::SimulatorCommand;
    QList<const TrainingAircraft*> targets;
};

class ControlRequestRouter final
{
public:
    bool route(const ControlRequest& request,
               const ActiveTraining& training,
               RoutedControlRequest* routed,
               int* status,
               QString* error) const;
};

}  // namespace TengdenSimulator
