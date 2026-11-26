#include "ckt0_message_encoder.hpp"

#include <qstringview.h>
#include <qtypes.h>

#include "core/aircraft_encoder_registry.hpp"
#include "protocol_def/FlowControl.h"
#include "scenario/scenario_types.hpp"

namespace TengdenSimulator {

namespace {
Ctk0::FlowControl generateFlowControl(int,
                                      const AircraftCode&,
                                      const ScenarioAirplane&)
{
    return Ctk0::FlowControl{};
}

template <typename Tp>
QByteArray serialize(const Tp&)
{
    return QByteArray{};
}

template <>
QByteArray serialize<Ctk0::FlowControl>(const Ctk0::FlowControl& flowControl)
{
    return QByteArray{flowControl.magicWord.data(),
                      static_cast<qsizetype>(flowControl.magicWord.size())};
}

}  // namespace

EncodeOutcome Ckt0MessageEncoder::encode(const ControlRequest& request,
                                         const AircraftEncodeContext& context) const
{
    EncodeOutcome encodeOutcome;
    if (auto* pReq = std::get_if<TrainControlRequest>(&request))
    {
        switch (pReq->state)
        {
            case 1:
                // do nothing
                break;
            case 2:
                return EncodeOutcome::accepted(
                    {{serialize(generateFlowControl(pReq->state,
                                                    context.target.code,
                                                    context.target
                                                        .scenarioAirplane)),
                      3000,
                      OutputChannel::Simulator}});

            default:
                break;
        }
    }
    else
    {
        return EncodeOutcome{};
    }

    return encodeOutcome;
}

}  // namespace TengdenSimulator
