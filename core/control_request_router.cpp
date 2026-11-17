#include <core/control_request_router.hpp>
#include <core/control_status.hpp>

namespace TengdenSimulator {
namespace {

bool explicitTarget(qint64 planeId,
                    const ActiveTraining& training,
                    RoutedControlRequest* routed,
                    int* status,
                    QString* error)
{
    const auto* aircraft = training.aircraft.findByPlaneId(planeId);
    if (!aircraft)
    {
        if (status)
            *status = ControlStatus::Conflict;
        if (error)
            *error = QStringLiteral("Plane %1 does not belong to training %2")
                         .arg(planeId)
                         .arg(training.trainId);
        return false;
    }
    routed->targets.append(aircraft);
    return true;
}

}  // namespace

bool ControlRequestRouter::route(const ControlRequest& request,
                                 const ActiveTraining& training,
                                 RoutedControlRequest* routed,
                                 int* status,
                                 QString* error) const
{
    if (!routed)
    {
        if (status)
            *status = ControlStatus::InternalServerError;
        if (error)
            *error = QStringLiteral("Missing routed request output");
        return false;
    }
    *routed = {};
    if (status)
        *status = ControlStatus::Ok;

    if (const auto* train = std::get_if<TrainControlRequest>(&request))
    {
        if (train->state == 1)
        {
            routed->action = ControlAction::PublishTraining;
            return true;
        }
        if (train->state == 5)
        {
            routed->action = ControlAction::StopTraining;
            return true;
        }
    }
    if (const auto* restart = std::get_if<RestartSoftwareRequest>(&request))
    {
        routed->action = ControlAction::RestartSoftware;
        return explicitTarget(restart->airplaneId,
                              training,
                              routed,
                              status,
                              error);
    }
    if (const auto* emergency = std::get_if<EmergencyRequest>(&request))
        return explicitTarget(emergency->airplaneId,
                              training,
                              routed,
                              status,
                              error);

    routed->action = ControlAction::SimulatorCommand;
    routed->targets.reserve(training.aircraft.all().size());
    for (const auto& aircraft : training.aircraft.all())
        routed->targets.append(&aircraft);
    if (routed->targets.isEmpty())
    {
        if (status)
            *status = ControlStatus::Conflict;
        if (error)
            *error = QStringLiteral("Training contains no aircraft");
        return false;
    }
    return true;
}

}  // namespace TengdenSimulator
