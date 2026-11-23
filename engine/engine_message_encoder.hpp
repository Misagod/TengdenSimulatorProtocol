#pragma once

#include <core/control_request.hpp>
#include <core/output_channel.hpp>
#include <optional>

namespace TengdenSimulator {

class EngineMessageEncoder final
{
public:
    std::optional<EncodedPayload> encode(const ControlRequest& request) const;
};

}  // namespace TengdenSimulator
