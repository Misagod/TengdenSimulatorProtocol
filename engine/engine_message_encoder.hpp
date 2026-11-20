#pragma once

#include <QByteArray>
#include <core/control_request.hpp>
#include <optional>

namespace TengdenSimulator {

class EngineMessageEncoder final
{
public:
    std::optional<QByteArray> encode(const ControlRequest& request) const;
};

}  // namespace TengdenSimulator
