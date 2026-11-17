#pragma once

namespace TengdenSimulator::ControlStatus {

inline constexpr int Ok = 200;
inline constexpr int BadRequest = 400;
inline constexpr int Conflict = 409;
inline constexpr int PayloadTooLarge = 413;
inline constexpr int UnprocessableContent = 422;
inline constexpr int InternalServerError = 500;
inline constexpr int NotImplemented = 501;
inline constexpr int BadGateway = 502;
inline constexpr int ServiceUnavailable = 503;
inline constexpr int GatewayTimeout = 504;

}  // namespace TengdenSimulator::ControlStatus
