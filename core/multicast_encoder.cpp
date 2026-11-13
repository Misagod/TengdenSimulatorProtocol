#include <core/multicast_encoder.hpp>

namespace TengdenSimulator {

bool MulticastEncoder::encode(const ControlRequest& request,
                              EncodeResult* result) const
{
    if (result)
    {
        result->datagrams.clear();
        result->error = QStringLiteral(
            "Tengden simulator multicast protocol is not implemented");
    }

    if (const auto* pRequest = std::get_if<TrainControlRequest>(&request))
    {
        // no need for tengden internal protocol at stage of start:1 or
        // finish:5.
        if (pRequest->state == 1 || pRequest->state == 5)
            return true;
    }

    // TODO(Tengden multicast protocol): map every validated ControlRequest to
    // the documented binary message type, byte order, checksum, framing and
    // any required fragmentation. Do not emit bytes until that specification
    // is available.
    return false;
}

}  // namespace TengdenSimulator
