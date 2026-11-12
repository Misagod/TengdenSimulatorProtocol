#pragma once

#include <QString>
#include <scenario/scenario_types.hpp>
#include <optional>

namespace TengdenSimulator {

class TrainingSession final
{
public:
    enum class State
    {
        Idle,
        Publishing,
        Active
    };

    State state() const noexcept;
    const std::optional<ActiveTraining>& active() const noexcept;
    bool beginPublish(qint64 trainId, QString* error);
    void rollbackPublish();
    bool commitPublish(const ActiveTraining& training, QString* error);
    bool authorize(qint64 trainId, QString* error) const;
    bool completeEnd(qint64 trainId, QString* error);

private:
    State m_state = State::Idle;
    qint64 m_pendingTrainId = 0;
    std::optional<ActiveTraining> m_active;
};

}  // namespace TengdenSimulator
