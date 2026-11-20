#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <agent_control/launch_plan.hpp>
#include <functional>

namespace TengdenSimulator {

struct SoftwareStatusTarget
{
    qint64 trainId = 0;
    qint64 planeId = 0;
    qint64 hostId = 0;
    QString launchCommandId;
    qint64 seatId = 0;
    qint64 softwareId = 0;
};

class SoftwareStatusReporter final : public QObject
{
public:
    using HostOnline = std::function<bool(qint64)>;
    using Send = std::function<void(const QByteArray&)>;

    explicit SoftwareStatusReporter(QObject* parent = nullptr);

    void configure(int intervalMs, HostOnline hostOnline, Send send);
    void addTraining(
        const LaunchPlan& plan,
        const QHash<qint64, QString>& launchCommandIdsByHost,
        const QHash<QString, QJsonObject>& initialStatuses = {});
    void removeTraining(qint64 trainId);
    void update(const QJsonObject& status);
    void clearHost(qint64 hostId);
    void stop();
    bool active() const;

private:
    static QString key(qint64 hostId,
                       const QString& launchCommandId,
                       qint64 softwareId);
    void reportNow(const QString& key);
    void reportOnline();

    QTimer m_timer;
    int m_intervalMs = 3000;
    QHash<QString, SoftwareStatusTarget> m_targets;
    QSet<QString> m_running;
    QSet<QString> m_reported;
    HostOnline m_hostOnline;
    Send m_send;
};

}  // namespace TengdenSimulator
