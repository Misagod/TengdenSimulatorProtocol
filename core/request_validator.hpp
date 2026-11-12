#pragma once

#include <core/control_request.hpp>

namespace TengdenSimulator {

bool validateRequest(const QString& path,
                     const QJsonObject& object,
                     ControlRequest* request,
                     QString* detail);

}  // namespace TengdenSimulator
