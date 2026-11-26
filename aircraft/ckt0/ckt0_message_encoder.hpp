#pragma once

#include <qtypes.h>

#include <core/aircraft_encoder_registry.hpp>

#include "core/control_request.hpp"

namespace TengdenSimulator {

class Ckt0MessageEncoder final : public IAircraftMessageEncoder
{
    constexpr static quint32 TYPE_CODE = 0x7696;

public:
    quint32 typeCode() const override
    {
        return TYPE_CODE;
    }

    bool supports(ControlRequestKind kind) const override
    {
        // support train control first.
        return kind == ControlRequestKind::TrainControl;
    }

    EncodeOutcome encode(const ControlRequest& request,
                         const AircraftEncodeContext& context) const override;

    ~Ckt0MessageEncoder() override = default;
};

}  // namespace TengdenSimulator
