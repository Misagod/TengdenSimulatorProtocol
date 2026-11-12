#include <core/multicast_encoder.hpp>

namespace TengdenSimulator {

bool MulticastEncoder::encode(const ControlRequest&, EncodeResult* result) const
{
    if (result)
    {
        result->datagrams.clear();
        result->error = QStringLiteral(
            "Tengden simulator multicast protocol is not implemented");
    }

    // TODO(Tengden multicast protocol): map every validated ControlRequest to
    // the documented binary message type, byte order, checksum, framing and
    // any required fragmentation. Do not emit bytes until that specification
    // is available.
    return false;
}

}  // namespace TengdenSimulator
