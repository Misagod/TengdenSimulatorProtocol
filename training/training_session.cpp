#include <training/training_session.hpp>

namespace TengdenSimulator {

TrainingSession::State TrainingSession::state() const noexcept
{
    return m_state;
}

const std::optional<ActiveTraining>& TrainingSession::active() const noexcept
{
    return m_active;
}

bool TrainingSession::beginPublish(qint64 trainId, QString* error)
{
    if (m_state != State::Idle)
    {
        if (error)
            *error = m_state == State::Publishing
                         ? QStringLiteral("A training publication is already in progress")
                         : QStringLiteral("The current training must end before publishing another");
        return false;
    }
    m_state = State::Publishing;
    m_pendingTrainId = trainId;
    return true;
}

void TrainingSession::rollbackPublish()
{
    if (m_state != State::Publishing) return;
    m_state = State::Idle;
    m_pendingTrainId = 0;
}

bool TrainingSession::commitPublish(const ActiveTraining& training,
                                    QString* error)
{
    if (m_state != State::Publishing || training.trainId != m_pendingTrainId)
    {
        if (error)
            *error = QStringLiteral("Training publication state changed unexpectedly");
        return false;
    }
    m_active = training;
    m_pendingTrainId = 0;
    m_state = State::Active;
    return true;
}

bool TrainingSession::authorize(qint64 trainId, QString* error) const
{
    if (m_state == State::Publishing)
    {
        if (error)
            *error = QStringLiteral("Training publication is still in progress");
        return false;
    }
    if (m_state != State::Active || !m_active)
    {
        if (error) *error = QStringLiteral("No training is currently active");
        return false;
    }
    if (m_active->trainId != trainId)
    {
        if (error) *error = QStringLiteral("Request trainId does not match the active training");
        return false;
    }
    return true;
}

bool TrainingSession::completeEnd(qint64 trainId, QString* error)
{
    if (!authorize(trainId, error)) return false;
    m_active.reset();
    m_state = State::Idle;
    return true;
}

}  // namespace TengdenSimulator
