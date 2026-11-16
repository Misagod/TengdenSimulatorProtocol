#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <core/control_request.hpp>
#include <memory>
#include <training/training_aircraft.hpp>
#include <unordered_map>

namespace TengdenSimulator {

struct EncodeOutcome
{
    bool success = false;
    QList<QByteArray> payloads;
    int status = 422;
    QString error;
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
};

struct EncodeResult
{
    QList<EncodedDatagram> datagrams;
    int status = 200;
    QString error;
};

class AircraftEncoderRegistry final
{
public:
    bool registerEncoder(std::unique_ptr<IAircraftMessageEncoder> encoder,
                         QString* error = nullptr);
    EncodeResult encode(
        const ControlRequest& request,
        const QList<const TrainingAircraft*>& targets) const;

private:
    std::unordered_map<quint32, std::unique_ptr<IAircraftMessageEncoder>>
        m_encoders;
};

}  // namespace TengdenSimulator
