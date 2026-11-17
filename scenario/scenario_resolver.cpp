#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <core/control_status.hpp>
#include <scenario/scenario_parser.hpp>
#include <scenario/scenario_resolver.hpp>
#include <scenario/zip_archive_reader.hpp>

namespace TengdenSimulator {

ScenarioResolver::ScenarioResolver(QObject* parent)
    : QObject(parent)
{
}

void ScenarioResolver::configure(const PluginConfig& config)
{
    m_config = config;
}

bool ScenarioResolver::resolve(const QUrl& url,
                               Callback callback,
                               QString* error)
{
    if (m_pending)
    {
        if (error)
            *error = QStringLiteral("A scenario download is already running");
        return false;
    }
    if (!url.isValid() || url.isRelative()
        || (url.scheme().compare(QStringLiteral("http"), Qt::CaseInsensitive)
                != 0
            && url.scheme().compare(QStringLiteral("https"),
                                    Qt::CaseInsensitive)
                   != 0)
        || url.host().isEmpty())
    {
        if (error)
            *error = QStringLiteral(
                "scenario.url must be an absolute HTTP or HTTPS URL");
        return false;
    }

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(5);
    auto* reply = m_network.get(request);
    m_pending.emplace();
    m_pending->reply = reply;
    m_pending->callback = std::move(callback);
    m_pending->url = url;

    connect(reply, &QNetworkReply::readyRead, this, [this] {
        if (!m_pending || !m_pending->reply)
            return;
        m_pending->bytes += m_pending->reply->readAll();
        if (m_pending->bytes.size() > m_config.maxScenarioArchiveBytes)
        {
            m_pending->tooLarge = true;
            m_pending->reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, &ScenarioResolver::finish);
    QTimer::singleShot(m_config.downloadTimeoutMs, reply, [this, reply] {
        if (!m_pending || m_pending->reply != reply || !reply->isRunning())
            return;
        m_pending->timedOut = true;
        reply->abort();
    });
    return true;
}

void ScenarioResolver::cancel()
{
    if (!m_pending)
        return;
    if (m_pending->reply)
    {
        disconnect(m_pending->reply, nullptr, this, nullptr);
        m_pending->reply->abort();
        m_pending->reply->deleteLater();
    }
    m_pending.reset();
}

bool ScenarioResolver::isRunning() const noexcept
{
    return m_pending.has_value();
}

void ScenarioResolver::deliverError(ScenarioResolveErrorKind kind,
                                    int status,
                                    const QString& message)
{
    if (!m_pending)
        return;
    auto callback = std::move(m_pending->callback);
    if (m_pending->reply)
        m_pending->reply->deleteLater();
    m_pending.reset();
    ScenarioResolveResult result;
    result.error = ScenarioResolveError{kind, status, message};
    callback(std::move(result));
}

void ScenarioResolver::finish()
{
    if (!m_pending || !m_pending->reply)
        return;
    auto* reply = m_pending->reply.data();
    m_pending->bytes += reply->readAll();
    if (m_pending->timedOut)
        return deliverError(ScenarioResolveErrorKind::Timeout,
                            ControlStatus::GatewayTimeout,
                            QStringLiteral("Scenario download timed out"));
    if (m_pending->tooLarge
        || m_pending->bytes.size() > m_config.maxScenarioArchiveBytes)
        return deliverError(
            ScenarioResolveErrorKind::TooLarge,
            ControlStatus::PayloadTooLarge,
            QStringLiteral("Scenario package exceeds the configured limit"));
    const auto httpStatus
        = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError
        || httpStatus < ControlStatus::Ok || httpStatus >= 300)
        return deliverError(ScenarioResolveErrorKind::Network,
                            ControlStatus::BadGateway,
                            QStringLiteral("Scenario download failed"));

    QByteArray xml;
    QString detail;
    if (!extractScenarioXml(m_pending->bytes,
                            m_config.maxScenarioXmlBytes,
                            &xml,
                            &detail))
        return deliverError(ScenarioResolveErrorKind::Archive,
                            ControlStatus::UnprocessableContent,
                            detail);

    ResolvedScenario scenario;
    scenario.url = m_pending->url;
    if (!parseScenarioAirplanes(xml, &scenario.airplanes, &detail))
        return deliverError(ScenarioResolveErrorKind::Xml,
                            ControlStatus::UnprocessableContent,
                            detail);

    auto callback = std::move(m_pending->callback);
    reply->deleteLater();
    m_pending.reset();
    ScenarioResolveResult result;
    result.scenario = std::move(scenario);
    callback(std::move(result));
}

}  // namespace TengdenSimulator
