#include <training/training_context.hpp>

namespace TengdenSimulator {

TrainingContext::TrainingContext(qint64 id,
                                 const PluginConfig& config,
                                 QObject* parent)
    : QObject(parent), trainId(id)
{
    resolver.configure(config);
    launchCoordinator.configure(config.agentAckTimeoutMs,
                                config.agentRetryDelayMs,
                                config.maxAgentFrameBytes);
    stopCoordinator.configure(config.agentAckTimeoutMs,
                              config.agentRetryDelayMs);
}

TrainingContext::~TrainingContext()
{
    shutdown();
}

void TrainingContext::shutdown()
{
    resolver.cancel();
    launchCoordinator.reset();
    stopCoordinator.reset();
    snapshots.clear();
}

}  // namespace TengdenSimulator
