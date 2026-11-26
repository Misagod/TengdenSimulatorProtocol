#pragma once

#include <QObject>
#include <agent_control/launch_coordinator.hpp>
#include <agent_control/stop_coordinator.hpp>
#include <configuration/plugin_config.hpp>
#include <core/control_request.hpp>
#include <datarelay/types.hpp>
#include <optional>
#include <scenario/scenario_resolver.hpp>
#include <training/aircraft_snapshot.hpp>
#include <training/training_aircraft.hpp>

namespace TengdenSimulator {

struct PendingPublish
{
    TrainControlRequest request;
    DataRelay::MessageEnvelope message;
    DataRelay::RequestHandle completionHandle
        = DataRelay::InvalidRequestHandle;
    bool canRespond = false;
    ActiveTraining active;
    LaunchPlan launchPlan;
};

struct PendingStop
{
    TrainControlRequest request;
    DataRelay::MessageEnvelope message;
    DataRelay::RequestHandle completionHandle
        = DataRelay::InvalidRequestHandle;
    bool canRespond = false;
};

class TrainingContext final : public QObject
{
public:
    explicit TrainingContext(qint64 trainId,
                             const PluginConfig& config,
                             QObject* parent = nullptr);
    ~TrainingContext() override;

    void shutdown();

    qint64 trainId = 0;
    ScenarioResolver resolver;
    LaunchCoordinator launchCoordinator;
    StopCoordinator stopCoordinator;
    std::optional<PendingPublish> pendingPublish;
    std::optional<PendingStop> pendingStop;
    LaunchPlan launchPlan;
    QList<ActiveAgentLaunch> activeAgentLaunches;
    AircraftSnapshotStore snapshots;
};

}  // namespace TengdenSimulator
