#pragma once

#include <QHash>
#include <QList>
#include <QtGlobal>
#include <memory>

namespace TengdenSimulator {

class IAircraftSnapshot
{
public:
    virtual ~IAircraftSnapshot() = default;
    virtual quint32 typeCode() const noexcept = 0;
};

using AircraftSnapshotPtr = std::shared_ptr<const IAircraftSnapshot>;

struct AircraftSnapshotUpdate
{
    qint64 planeId = 0;
    AircraftSnapshotPtr snapshot;
};

class AircraftSnapshotStore final
{
public:
    AircraftSnapshotPtr find(qint64 planeId) const;
    void apply(const QList<AircraftSnapshotUpdate>& updates);
    void clear() noexcept;
    bool isEmpty() const noexcept;
    qsizetype size() const noexcept;

private:
    QHash<qint64, AircraftSnapshotPtr> m_snapshots;
};

}  // namespace TengdenSimulator
