#pragma once

#include <core/control_request.hpp>
#include <datarelay/types.hpp>

namespace TengdenSimulator {

struct ParseError
{
    int httpStatus = 400;
    QString message;
    bool includeAllowPost = false;
};

class RequestParser final
{
public:
    bool parse(const DataRelay::MessageEnvelope& message,
               ControlRequest* request,
               ParseError* error) const;
};

}  // namespace TengdenSimulator
