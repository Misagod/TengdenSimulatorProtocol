#pragma once

#include <core/control_request.hpp>
#include <datarelay/types.hpp>

namespace TengdenSimulator {

struct ParseError
{
    int code = 400;
    QString message;
};

class RequestParser final
{
public:
    static bool supportsTopic(const QString& topic);
    bool parse(const DataRelay::MessageEnvelope& message,
               ControlRequest* request,
               ParseError* error) const;
};

}  // namespace TengdenSimulator
