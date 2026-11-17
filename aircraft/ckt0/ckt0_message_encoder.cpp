#include "ckt0_message_encoder.hpp"

#include <qstringview.h>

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
    (void)flowControl;
    return QByteArray{};
};

}  // namespace

EncodeOutcome Ckt0MessageEncoder::encode(const ControlRequest& request,
                                         const TrainingAircraft& target) const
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
                encodeOutcome.payloads.append(
                    serialize(generateFlowControl(pReq->state,
                                                  target.code,
                                                  target.scenarioAirplane)));
                encodeOutcome.success = true;
                break;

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
