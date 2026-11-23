#pragma once

#include <QList>
#include <QString>
#include <core/control_request.hpp>
#include <core/control_status.hpp>
#include <core/output_channel.hpp>
#include <memory>
#include <training/training_aircraft.hpp>
#include <unordered_map>
#include <utility>

namespace TengdenSimulator {

struct EncodeOutcome
{
    bool success = false;
    QList<EncodedPayload> payloads;
    QString error;

    static EncodeOutcome accepted(QList<EncodedPayload> payloads)
    {
        return {true, std::move(payloads), {}};
    }

    static EncodeOutcome rejected(QString error)
    {
        return {false, {}, std::move(error)};
    }
};

class IAircraftMessageEncoder
{
public:
    virtual ~IAircraftMessageEncoder() = default;
    virtual quint32 typeCode() const = 0;
    virtual bool supports(ControlRequestKind kind) const = 0;
    virtual EncodeOutcome encode(const ControlRequest& request,
                                 const TrainingAircraft& target) const = 0;
};

struct EncodedDatagram
{
    qint64 trainId = 0;
    qint64 planeId = 0;
    AircraftCode aircraft;
    QByteArray payload;
    int delayMs = 0;
    QString targetChannelId;
};

struct EncodeResult
{
    QList<EncodedDatagram> datagrams;
    int status = ControlStatus::Ok;
    QString error;
};

class AircraftEncoderRegistry final
{
public:
    bool registerEncoder(std::unique_ptr<IAircraftMessageEncoder> encoder,
                         QString* error = nullptr);
    bool supports(quint32 typeCode, ControlRequestKind kind) const;
    EncodeResult encode(const ControlRequest& request,
                        const QList<const TrainingAircraft*>& targets,
                        const ChannelBindings& channels) const;

private:
    std::unordered_map<quint32, std::unique_ptr<IAircraftMessageEncoder>>
        m_encoders;
};

}  // namespace TengdenSimulator
