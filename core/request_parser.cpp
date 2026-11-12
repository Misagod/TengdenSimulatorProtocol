#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <core/request_parser.hpp>
#include <core/request_validator.hpp>

namespace TengdenSimulator {
namespace {

bool fail(ParseError* error, int status, const QString& message)
{
    if (error)
    {
        error->httpStatus = status;
        error->message = message;
    }
    return false;
}

QString headerValue(const QJsonObject& metadata, const QString& name)
{
    const auto headers = metadata.value("http.headers").toArray();
    for (const auto& value : headers)
    {
        const auto header = value.toObject();
        if (header.value("name").toString().compare(name, Qt::CaseInsensitive)
            == 0)
            return header.value("value").toString();
    }
    return {};
}

bool isKnownPath(const QString& path)
{
    return path == QStringLiteral("/trainControl")
           || path == QStringLiteral("/sendWeather")
           || path == QStringLiteral("/sendEMI")
           || path == QStringLiteral("/showTagControl")
           || path == QStringLiteral("/sendVirtualTroops")
           || path == QStringLiteral("/sendTime")
           || path == QStringLiteral("/sendEmergency");
}

}  // namespace

bool RequestParser::parse(const DataRelay::MessageEnvelope& message,
                          ControlRequest* request,
                          ParseError* error) const
{
    if (!request)
        return fail(error, 500, QStringLiteral("Internal error"));
    if (error)
        *error = {};

    const auto method = message.metadata.value("http.method").toString();
    if (method.compare(QStringLiteral("POST"), Qt::CaseInsensitive) != 0)
    {
        if (error)
            error->includeAllowPost = true;
        return fail(error, 405, QStringLiteral("Only HTTP POST is supported"));
    }

    const auto path = message.metadata.value("http.path").toString();
    if (!isKnownPath(path))
        return fail(error, 404, QStringLiteral("Unknown control endpoint"));

    const auto contentType
        = headerValue(message.metadata, QStringLiteral("Content-Type"));
    const auto mediaType = contentType.section(';', 0, 0).trimmed();
    if (mediaType.compare(QStringLiteral("application/json"),
                          Qt::CaseInsensitive)
        != 0)
        return fail(error,
                    415,
                    QStringLiteral("Content-Type must be application/json"));

    QJsonParseError jsonError;
    const auto document = QJsonDocument::fromJson(message.payload, &jsonError);
    if (jsonError.error != QJsonParseError::NoError || !document.isObject())
        return fail(error,
                    400,
                    QStringLiteral("Request body must be a JSON object: %1")
                        .arg(jsonError.errorString()));

    QString detail;
    if (!validateRequest(path, document.object(), request, &detail))
        return fail(
            error,
            400,
            detail.isEmpty() ? QStringLiteral("Invalid request body") : detail);
    return true;
}

}  // namespace TengdenSimulator
