#include <QFileInfo>
#include <launch_agent/agent_ui_model.hpp>

namespace TengdenSimulator::LaunchAgent {

AgentUiModel::AgentUiModel(AgentConfig config, QObject* parent)
    : QAbstractListModel(parent),
      m_config(std::move(config))
{}

int AgentUiModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant AgentUiModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    const auto& item = m_items.at(index.row());
    switch (role)
    {
        case NameRole:
            return item.name;
        case SoftwareIdRole:
            return item.softwareId;
        case LaunchCommandIdRole:
            return item.launchCommandId;
        case ShortCommandIdRole:
            return item.launchCommandId.left(8);
        case PathRole:
            return item.path;
        case ArgumentsRole:
            return item.arguments;
        case StateRole:
            return item.state;
        case PidRole:
            return item.pid > 0 ? QVariant(item.pid) : QVariant();
        case ReasonRole:
            return item.reason;
        case ExitCodeRole:
            return item.exitCode ? QVariant(*item.exitCode) : QVariant();
        default:
            return {};
    }
}

QHash<int, QByteArray> AgentUiModel::roleNames() const
{
    return {{NameRole, "name"},
            {SoftwareIdRole, "softwareId"},
            {LaunchCommandIdRole, "launchCommandId"},
            {ShortCommandIdRole, "shortCommandId"},
            {PathRole, "path"},
            {ArgumentsRole, "arguments"},
            {StateRole, "softwareState"},
            {PidRole, "pid"},
            {ReasonRole, "reason"},
            {ExitCodeRole, "exitCode"}};
}

qint64 AgentUiModel::hostId() const
{
    return m_config.hostId;
}

QString AgentUiModel::serverAddress() const
{
    return QStringLiteral("%1:%2")
        .arg(m_config.serverHost)
        .arg(m_config.serverPort);
}

QString AgentUiModel::connectionState() const
{
    return m_connectionState;
}

int AgentUiModel::softwareCount() const
{
    return m_items.size();
}

void AgentUiModel::setConnectionState(const QString& state)
{
    if (m_connectionState == state)
        return;
    m_connectionState = state;
    emit connectionStateChanged();
}

void AgentUiModel::addLaunchBatch(const QString& commandId,
                                  const QJsonArray& tasks)
{
    for (const auto& value : tasks)
    {
        const auto task = value.toObject();
        const auto softwareId = qint64(task.value("softwareId").toDouble());
        if (indexOf(commandId, softwareId) >= 0)
            continue;
        const auto row = m_items.size();
        beginInsertRows({}, row, row);
        const auto path = task.value("path").toString();
        m_items.append({QFileInfo(path).fileName(),
                        softwareId,
                        commandId,
                        path,
                        task.value("arguments").toString()});
        endInsertRows();
        emit softwareCountChanged();
    }
}

void AgentUiModel::updateSoftwareStatus(const QJsonObject& status)
{
    const auto commandId = status.value("launchCommandId").toString();
    const auto softwareId = qint64(status.value("softwareId").toDouble());
    const auto row = indexOf(commandId, softwareId);
    if (row < 0)
        return;
    auto& item = m_items[row];
    item.state = status.value("state").toString(item.state);
    item.pid = qint64(status.value("pid").toDouble());
    item.reason = status.value("reason").toString();
    if (status.contains("exitCode"))
        item.exitCode = status.value("exitCode").toInt();
    else
        item.exitCode.reset();
    emit dataChanged(index(row, 0), index(row, 0));
}

void AgentUiModel::removeLaunchCommand(const QString& commandId)
{
    for (auto row = m_items.size() - 1; row >= 0; --row)
    {
        if (m_items.at(row).launchCommandId != commandId)
            continue;
        beginRemoveRows({}, row, row);
        m_items.removeAt(row);
        endRemoveRows();
        emit softwareCountChanged();
    }
}

QString AgentUiModel::key(const QString& commandId, qint64 softwareId)
{
    return commandId + u':' + QString::number(softwareId);
}

int AgentUiModel::indexOf(const QString& commandId, qint64 softwareId) const
{
    const auto expected = key(commandId, softwareId);
    for (auto index = 0; index < m_items.size(); ++index)
        if (key(m_items.at(index).launchCommandId,
                m_items.at(index).softwareId)
            == expected)
            return index;
    return -1;
}

}  // namespace TengdenSimulator::LaunchAgent
