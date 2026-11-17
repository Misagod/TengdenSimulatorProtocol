#include <core/control_status.hpp>
#include <training/training_manager.hpp>

namespace TengdenSimulator {

TrainingManager::TrainingManager(int maximumTrainings)
{
    configure(maximumTrainings);
}

void TrainingManager::configure(int maximumTrainings)
{
    m_maximumTrainings = qBound(1, maximumTrainings, 256);
}

bool TrainingManager::beginPublish(qint64 trainId, int* status, QString* error)
{
    if (m_records.contains(trainId))
    {
        if (status)
            *status = ControlStatus::Conflict;
        if (error)
            *error = QStringLiteral("Training %1 already exists").arg(trainId);
        return false;
    }
    if (m_records.size() >= m_maximumTrainings)
    {
        if (status)
            *status = ControlStatus::ServiceUnavailable;
        if (error)
            *error = QStringLiteral("Maximum concurrent trainings reached");
        return false;
    }
    m_records.insert(trainId, Record{});
    if (status)
        *status = ControlStatus::Ok;
    return true;
}

bool TrainingManager::reserveHosts(qint64 trainId,
                                   const QSet<qint64>& hostIds,
                                   QString* error)
{
    auto record = m_records.find(trainId);
    if (record == m_records.end() || record->state != State::Publishing)
    {
        if (error)
            *error = QStringLiteral("Training is not being published");
        return false;
    }
    for (const auto hostId : hostIds)
    {
        const auto owner = m_hostOwners.constFind(hostId);
        if (owner != m_hostOwners.cend() && owner.value() != trainId)
        {
            if (error)
                *error = QStringLiteral(
                             "Host %1 is already reserved by training %2")
                             .arg(hostId)
                             .arg(owner.value());
            return false;
        }
    }
    for (const auto hostId : hostIds)
        m_hostOwners.insert(hostId, trainId);
    record->hostIds.unite(hostIds);
    return true;
}

bool TrainingManager::commitPublish(qint64 trainId,
                                    const ActiveTraining& training,
                                    QString* error)
{
    auto record = m_records.find(trainId);
    if (record == m_records.end() || record->state != State::Publishing
        || training.trainId != trainId)
    {
        if (error)
            *error = QStringLiteral(
                "Training publication state changed unexpectedly");
        return false;
    }
    record->active = training;
    record->state = State::Active;
    return true;
}

bool TrainingManager::authorize(qint64 trainId, QString* error) const
{
    const auto record = m_records.constFind(trainId);
    if (record == m_records.cend())
    {
        if (error)
            *error = QStringLiteral("Training %1 is not active").arg(trainId);
        return false;
    }
    if (record->state != State::Active)
    {
        if (error)
            *error = record->state == State::Publishing
                         ? QStringLiteral(
                               "Training publication is still in progress")
                         : QStringLiteral(
                               "Training software shutdown is in progress");
        return false;
    }
    return true;
}

bool TrainingManager::beginStop(qint64 trainId, QString* error)
{
    if (!authorize(trainId, error))
        return false;
    m_records[trainId].state = State::Stopping;
    return true;
}

bool TrainingManager::restoreActive(qint64 trainId, QString* error)
{
    auto record = m_records.find(trainId);
    if (record == m_records.end() || record->state != State::Stopping)
    {
        if (error)
            *error = QStringLiteral("Training is not stopping");
        return false;
    }
    record->state = State::Active;
    return true;
}

bool TrainingManager::completeEnd(qint64 trainId, QString* error)
{
    const auto record = m_records.constFind(trainId);
    if (record == m_records.cend() || record->state != State::Stopping)
    {
        if (error)
            *error = QStringLiteral("Training is not stopping");
        return false;
    }
    remove(trainId);
    return true;
}

void TrainingManager::rollbackPublish(qint64 trainId)
{
    const auto record = m_records.constFind(trainId);
    if (record != m_records.cend() && record->state == State::Publishing)
        remove(trainId);
}

std::optional<TrainingManager::State> TrainingManager::state(
    qint64 trainId) const
{
    const auto record = m_records.constFind(trainId);
    if (record == m_records.cend())
        return std::nullopt;
    return record->state;
}

const ActiveTraining* TrainingManager::active(qint64 trainId) const
{
    const auto record = m_records.constFind(trainId);
    if (record == m_records.cend() || record->state != State::Active)
        return nullptr;
    return &record->active;
}

std::optional<qint64> TrainingManager::hostOwner(qint64 hostId) const
{
    const auto owner = m_hostOwners.constFind(hostId);
    if (owner == m_hostOwners.cend())
        return std::nullopt;
    return owner.value();
}

qsizetype TrainingManager::size() const noexcept
{
    return m_records.size();
}

void TrainingManager::remove(qint64 trainId)
{
    const auto record = m_records.find(trainId);
    if (record == m_records.end())
        return;
    for (const auto hostId : std::as_const(record->hostIds))
        if (m_hostOwners.value(hostId, -1) == trainId)
            m_hostOwners.remove(hostId);
    m_records.erase(record);
}

}  // namespace TengdenSimulator
