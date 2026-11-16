#pragma once

#include <QHash>
#include <QSet>
#include <QString>
#include <optional>
#include <training/training_aircraft.hpp>

namespace TengdenSimulator {

class TrainingManager final
{
public:
    enum class State
    {
        Publishing,
        Active,
        Stopping
    };

    explicit TrainingManager(int maximumTrainings = 16);

    void configure(int maximumTrainings);
    bool beginPublish(qint64 trainId, int* status, QString* error);
    bool reserveHosts(qint64 trainId,
                      const QSet<qint64>& hostIds,
                      QString* error);
    bool commitPublish(qint64 trainId,
                       const ActiveTraining& training,
                       QString* error);
    bool authorize(qint64 trainId, QString* error) const;
    bool beginStop(qint64 trainId, QString* error);
    bool restoreActive(qint64 trainId, QString* error);
    bool completeEnd(qint64 trainId, QString* error);
    void rollbackPublish(qint64 trainId);

    std::optional<State> state(qint64 trainId) const;
    const ActiveTraining* active(qint64 trainId) const;
    std::optional<qint64> hostOwner(qint64 hostId) const;
    qsizetype size() const noexcept;

private:
    struct Record
    {
        State state = State::Publishing;
        ActiveTraining active;
        QSet<qint64> hostIds;
    };

    void remove(qint64 trainId);

    int m_maximumTrainings = 16;
    QHash<qint64, Record> m_records;
    QHash<qint64, qint64> m_hostOwners;
};

}  // namespace TengdenSimulator
