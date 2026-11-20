#include <engine/engine_message_encoder.hpp>
#include <engine/protocol_def/Initialization.h>

namespace TengdenSimulator {

std::optional<QByteArray> EngineMessageEncoder::encode(
    const ControlRequest& request) const
{
    const auto* train = std::get_if<TrainControlRequest>(&request);
    if (!train || train->state != 2)
        return std::nullopt;

    const SimulationEngine::Initialization initialization;
    return QByteArray(initialization.magicWord.data(),
                      qsizetype(initialization.magicWord.size()));
}

}  // namespace TengdenSimulator
