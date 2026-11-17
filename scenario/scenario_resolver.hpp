#pragma once

#include <QNetworkAccessManager>
#include <QPointer>
#include <configuration/plugin_config.hpp>
#include <functional>
#include <optional>
#include <scenario/scenario_types.hpp>

class QNetworkReply;

namespace TengdenSimulator {

class ScenarioResolver final : public QObject
{
    Q_OBJECT
public:
    using Callback = std::function<void(ScenarioResolveResult)>;

    explicit ScenarioResolver(QObject* parent = nullptr);
    void configure(const PluginConfig& config);
    bool resolve(const QUrl& url, Callback callback, QString* error);
    void cancel();
    bool isRunning() const noexcept;

private:
    struct Pending
    {
        QPointer<QNetworkReply> reply;
        QByteArray bytes;
        Callback callback;
        QUrl url;
        bool timedOut = false;
        bool tooLarge = false;
    };

    void finish();
    void deliverError(ScenarioResolveErrorKind kind,
                      int status,
                      const QString& message);

    PluginConfig m_config;
    QNetworkAccessManager m_network;
    std::optional<Pending> m_pending;
};

}  // namespace TengdenSimulator
