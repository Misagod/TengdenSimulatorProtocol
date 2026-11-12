#pragma once

#include <datarelay/types.hpp>

namespace TengdenSimulator {

DataRelay::ProtocolOutput httpResponse(
    const DataRelay::MessageEnvelope& request,
    DataRelay::RequestHandle completionHandle,
    int status,
    const QString& message,
    bool includeAllowPost = false);

}  // namespace TengdenSimulator
