#include <QJsonDocument>
#include <QJsonParseError>
#include <core/request_parser.hpp>
#include <core/request_validator.hpp>

namespace TengdenSimulator {
namespace {

bool fail(ParseError* error, int code, const QString& message)
{
    if (error)
    {
        error->code = code;
        error->message = message;
    }
    return false;
}

}  // namespace

bool RequestParser::supportsTopic(const QString& topic)
{
    return topic == QStringLiteral("/trainControl")
           || topic == QStringLiteral("/sendWeather")
           || topic == QStringLiteral("/sendEMI")
           || topic == QStringLiteral("/showTagControl")
           || topic == QStringLiteral("/sendVirtualTroops")
           || topic == QStringLiteral("/sendTime")
           || topic == QStringLiteral("/sendEmergency");
}

bool RequestParser::parse(const DataRelay::MessageEnvelope& message,
                          ControlRequest* request,
                          ParseError* error) const
{
    if (!request)
        return fail(error,
                    ControlStatus::InternalServerError,
                    QStringLiteral("Internal error"));
    if (error)
        *error = {};

    if (!supportsTopic(message.topic))
        return fail(error,
                    ControlStatus::BadRequest,
                    QStringLiteral("Unsupported control topic"));

    QJsonParseError jsonError;
    const auto document = QJsonDocument::fromJson(message.payload, &jsonError);
    if (jsonError.error != QJsonParseError::NoError || !document.isObject())
        return fail(error,
                    ControlStatus::BadRequest,
                    QStringLiteral("Request body must be a JSON object: %1")
                        .arg(jsonError.errorString()));

    QString detail;
    if (!validateRequest(message.topic, document.object(), request, &detail))
        return fail(
            error,
            ControlStatus::BadRequest,
            detail.isEmpty() ? QStringLiteral("Invalid request body") : detail);
    return true;
}

}  // namespace TengdenSimulator
