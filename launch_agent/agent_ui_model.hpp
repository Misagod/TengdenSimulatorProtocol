#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QJsonObject>
#include <launch_agent/agent_config.hpp>
#include <optional>

namespace TengdenSimulator::LaunchAgent {

class AgentUiModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(qint64 hostId READ hostId CONSTANT)
    Q_PROPERTY(QString serverAddress READ serverAddress CONSTANT)
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY
                   connectionStateChanged)
    Q_PROPERTY(int softwareCount READ softwareCount NOTIFY softwareCountChanged)

public:
    enum Role
    {
        NameRole = Qt::UserRole + 1,
        SoftwareIdRole,
        LaunchCommandIdRole,
        ShortCommandIdRole,
        PathRole,
        ArgumentsRole,
        StateRole,
        PidRole,
        ReasonRole,
        ExitCodeRole
    };

    explicit AgentUiModel(AgentConfig config, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    qint64 hostId() const;
    QString serverAddress() const;
    QString connectionState() const;
    int softwareCount() const;

public slots:
    void setConnectionState(const QString& state);
    void addLaunchBatch(const QString& commandId, const QJsonArray& tasks);
    void updateSoftwareStatus(const QJsonObject& status);
    void removeLaunchCommand(const QString& commandId);

signals:
    void connectionStateChanged();
    void softwareCountChanged();

private:
    struct Item
    {
        QString name;
        qint64 softwareId = 0;
        QString launchCommandId;
        QString path;
        QString arguments;
        QString state = QStringLiteral("queued");
        qint64 pid = 0;
        QString reason;
        std::optional<int> exitCode;
    };

    static QString key(const QString& commandId, qint64 softwareId);
    int indexOf(const QString& commandId, qint64 softwareId) const;

    AgentConfig m_config;
    QString m_connectionState = QStringLiteral("offline");
    QList<Item> m_items;
};

}  // namespace TengdenSimulator::LaunchAgent
