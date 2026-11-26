#pragma once

#include <QList>
#include <QString>
#include <core/control_request.hpp>
#include <core/control_status.hpp>
#include <core/output_channel.hpp>
#include <memory>
#include <training/aircraft_snapshot.hpp>
#include <training/training_aircraft.hpp>
#include <unordered_map>
#include <utility>

namespace TengdenSimulator {

struct EncodeOutcome
{
    bool success = false;
    QList<EncodedPayload> payloads;
    AircraftSnapshotPtr nextSnapshot;
    int status = ControlStatus::UnprocessableContent;
    QString error;

    static EncodeOutcome accepted(
        QList<EncodedPayload> payloads,
        AircraftSnapshotPtr nextSnapshot = {})
    {
        return {true,
                std::move(payloads),
                std::move(nextSnapshot),
                ControlStatus::Ok,
                {}};
    }

    static EncodeOutcome rejected(
        QString error,
        int status = ControlStatus::UnprocessableContent)
    {
        return {false, {}, {}, status, std::move(error)};
    }
};

struct AircraftEncodeContext
{
    const TrainingAircraft& target;
    AircraftSnapshotPtr currentSnapshot;
};

class IAircraftMessageEncoder
{
public:
    virtual ~IAircraftMessageEncoder() = default;
    virtual quint32 typeCode() const = 0;
    virtual bool supports(ControlRequestKind kind) const = 0;
    virtual EncodeOutcome encode(const ControlRequest& request,
                                 const AircraftEncodeContext& context) const = 0;
    virtual AircraftSnapshotPtr initialSnapshot(
        const TrainingAircraft&) const
    {
        return {};
    }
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
    QList<AircraftSnapshotUpdate> pendingSnapshotUpdates;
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
                        const ChannelBindings& channels,
                        const AircraftSnapshotStore& snapshots) const;
    QList<AircraftSnapshotUpdate> initialSnapshots(
        const QList<TrainingAircraft>& aircraft) const;

private:
    std::unordered_map<quint32, std::unique_ptr<IAircraftMessageEncoder>>
        m_encoders;
};

}  // namespace TengdenSimulator
