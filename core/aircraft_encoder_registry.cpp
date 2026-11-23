#include <core/aircraft_encoder_registry.hpp>

namespace TengdenSimulator {

bool AircraftEncoderRegistry::registerEncoder(
    std::unique_ptr<IAircraftMessageEncoder> encoder,
    QString* error)
{
    if (!encoder)
    {
        if (error)
            *error = QStringLiteral("Aircraft encoder must not be null");
        return false;
    }
    const auto typeCode = encoder->typeCode();
    if (m_encoders.find(typeCode) != m_encoders.end())
    {
        if (error)
            *error
                = QStringLiteral("Encoder already registered for typeCode %1")
                      .arg(normalizedHexCode(typeCode));
        return false;
    }
    m_encoders.emplace(typeCode, std::move(encoder));
    return true;
}

bool AircraftEncoderRegistry::supports(quint32 typeCode,
                                       ControlRequestKind kind) const
{
    const auto found = m_encoders.find(typeCode);
    return found != m_encoders.end() && found->second->supports(kind);
}

EncodeResult AircraftEncoderRegistry::encode(
    const ControlRequest& request,
    const QList<const TrainingAircraft*>& targets,
    const ChannelBindings& channels) const
{
    EncodeResult result;
    QList<EncodedDatagram> staged;
    for (const auto* target : targets)
    {
        if (!target)
        {
            result.status = ControlStatus::InternalServerError;
            result.error = QStringLiteral("Resolved aircraft target is null");
            return result;
        }
        const auto found = m_encoders.find(target->code.typeCode);
        if (!supports(target->code.typeCode, requestKind(request)))
        {
            result.status = ControlStatus::NotImplemented;
            result.error
                = QStringLiteral(
                      "No simulator encoder supports %1 for aircraft %2")
                      .arg(requestTypeName(request))
                      .arg(target->planeId);
            return result;
        }
        const auto outcome = found->second->encode(request, *target);
        if (!outcome.success)
        {
            result.status = ControlStatus::UnprocessableContent;
            result.error
                = outcome.error.isEmpty()
                      ? QStringLiteral("Aircraft encoder rejected request")
                      : outcome.error;
            return result;
        }
        for (const auto& payload : outcome.payloads)
        {
            const auto channelId = channels.resolve(payload.channel);
            if (channelId.isEmpty())
            {
                result.status = ControlStatus::InternalServerError;
                result.error = QStringLiteral(
                    "Required output channel is unavailable");
                return result;
            }
            staged.append({requestTrainId(request),
                           target->planeId,
                           target->code,
                           payload.payload,
                           payload.delayMs,
                           channelId});
        }
    }
    result.datagrams = std::move(staged);
    return result;
}

}  // namespace TengdenSimulator
