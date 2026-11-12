#pragma once

#include <datarelay/types.hpp>

namespace TengdenSimulator {

DataRelay::ProtocolOutput controlResponse(
    const DataRelay::MessageEnvelope& request,
    DataRelay::RequestHandle completionHandle,
    int status,
    const QString& message);

}  // namespace TengdenSimulator
