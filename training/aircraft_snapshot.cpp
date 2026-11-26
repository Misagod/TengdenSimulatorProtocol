#include <training/aircraft_snapshot.hpp>

namespace TengdenSimulator {

AircraftSnapshotPtr AircraftSnapshotStore::find(qint64 planeId) const
{
    return m_snapshots.value(planeId);
}

void AircraftSnapshotStore::apply(
    const QList<AircraftSnapshotUpdate>& updates)
{
    for (const auto& update : updates)
    {
        Q_ASSERT(update.planeId > 0);
        Q_ASSERT(update.snapshot);
        if (update.planeId > 0 && update.snapshot)
            m_snapshots.insert(update.planeId, update.snapshot);
    }
}

void AircraftSnapshotStore::clear() noexcept
{
    m_snapshots.clear();
}

bool AircraftSnapshotStore::isEmpty() const noexcept
{
    return m_snapshots.isEmpty();
}

qsizetype AircraftSnapshotStore::size() const noexcept
{
    return m_snapshots.size();
}

}  // namespace TengdenSimulator
