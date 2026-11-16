#include <training/software_status_reporter.hpp>

#include <utility>

namespace TengdenSimulator {

SoftwareStatusReporter::SoftwareStatusReporter(QObject* parent)
    : QObject(parent)
{
    m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer,
            &QTimer::timeout,
            this,
            &SoftwareStatusReporter::reportOnline);
}

void SoftwareStatusReporter::configure(int intervalMs,
                                       HostOnline hostOnline,
                                       Send send)
{
    m_intervalMs = qMax(1, intervalMs);
    m_hostOnline = std::move(hostOnline);
    m_send = std::move(send);
    if (m_timer.isActive())
        m_timer.start(m_intervalMs);
}

QString SoftwareStatusReporter::key(qint64 trainId,
                                    qint64 hostId,
                                    qint64 softwareId)
{
    return QStringLiteral("%1:%2:%3")
        .arg(trainId)
        .arg(hostId)
        .arg(softwareId);
}

void SoftwareStatusReporter::addTraining(
    const LaunchPlan& plan,
    const QHash<QString, QJsonObject>& initialStatuses)
{
    removeTraining(plan.trainId);
    for (auto host = plan.hosts.cbegin(); host != plan.hosts.cend(); ++host)
        for (const auto& task : host->tasks)
            if (task.reportFlag == QStringLiteral("1"))
            {
                SoftwareStatusTarget target;
                target.trainId = plan.trainId;
                target.planeId = host->planeId;
                target.hostId = host->hostId;
                target.seatId = task.seatId;
                target.softwareId = task.softwareId;
                m_targets.insert(key(target.trainId,
                                     target.hostId,
                                     target.softwareId),
                                 target);
            }

    // Agent state can arrive while other hosts are still acknowledging launch.
    for (const auto& status : initialStatuses)
        update(status);
    if (!m_targets.isEmpty())
        m_timer.start(m_intervalMs);
}

void SoftwareStatusReporter::removeTraining(qint64 trainId)
{
    for (auto iterator = m_targets.begin(); iterator != m_targets.end();)
        if (iterator->trainId == trainId)
        {
            m_running.remove(iterator.key());
            m_reported.remove(iterator.key());
            iterator = m_targets.erase(iterator);
        }
        else
            ++iterator;
    if (m_targets.isEmpty())
        m_timer.stop();
}

void SoftwareStatusReporter::update(const QJsonObject& status)
{
    if (!active())
        return;
    const auto trainId = qint64(status.value("trainId").toDouble(-1));
    const auto hostId = qint64(status.value("hostId").toDouble(-1));
    const auto softwareId
        = qint64(status.value("softwareId").toDouble(-1));
    const auto statusKey = key(trainId, hostId, softwareId);
    if (!m_targets.contains(statusKey))
        return;

    if (status.value("state").toString() == QStringLiteral("running"))
    {
        m_running.insert(statusKey);
        if (!m_reported.contains(statusKey))
            reportNow(statusKey);
    }
    else
    {
        m_running.remove(statusKey);
        m_reported.remove(statusKey);
    }
}

void SoftwareStatusReporter::clearHost(qint64 hostId)
{
    for (auto iterator = m_targets.cbegin(); iterator != m_targets.cend();
         ++iterator)
        if (iterator->hostId == hostId)
        {
            m_running.remove(iterator.key());
            m_reported.remove(iterator.key());
        }
}

void SoftwareStatusReporter::stop()
{
    m_timer.stop();
    m_targets.clear();
    m_running.clear();
    m_reported.clear();
}

bool SoftwareStatusReporter::active() const
{
    return !m_targets.isEmpty();
}

void SoftwareStatusReporter::reportNow(const QString& statusKey)
{
    const auto iterator = m_targets.constFind(statusKey);
    if (iterator == m_targets.cend() || !m_send || !m_hostOnline
        || !m_hostOnline(iterator->hostId))
    {
        m_reported.remove(statusKey);
        return;
    }
    const auto& target = iterator.value();
    QByteArray payload = "{\"trainId\":";
    payload += QByteArray::number(target.trainId);
    payload += ",\"planeId\":";
    payload += QByteArray::number(target.planeId);
    payload += ",\"seatId\":";
    payload += QByteArray::number(target.seatId);
    payload += ",\"softId\":";
    payload += QByteArray::number(target.softwareId);
    payload += "}\n";
    m_send(payload);
    m_reported.insert(statusKey);
}

void SoftwareStatusReporter::reportOnline()
{
    for (const auto& statusKey : std::as_const(m_running))
        reportNow(statusKey);
}

}  // namespace TengdenSimulator
