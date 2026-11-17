#pragma once

#include <core/control_request.hpp>
#include <core/control_status.hpp>
#include <datarelay/types.hpp>

namespace TengdenSimulator {

struct ParseError
{
    int code = ControlStatus::BadRequest;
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
