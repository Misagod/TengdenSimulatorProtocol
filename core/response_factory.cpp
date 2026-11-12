#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <core/response_factory.hpp>

namespace TengdenSimulator {

DataRelay::ProtocolOutput httpResponse(
    const DataRelay::MessageEnvelope& request,
    DataRelay::RequestHandle completionHandle,
    int status,
    const QString& message,
    bool includeAllowPost)
{
    QJsonArray headers{
        QJsonObject{{"name", "Content-Type"},
                    {"value", "application/json; charset=utf-8"}}};
    if (includeAllowPost)
        headers.append(QJsonObject{{"name", "Allow"}, {"value", "POST"}});

    DataRelay::MessageEnvelope response;
    response.kind = status >= 400 ? DataRelay::MessageKind::Error
                                  : DataRelay::MessageKind::Response;
    response.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    response.correlationId = request.correlationId;
    response.timestampUtc = QDateTime::currentDateTimeUtc();
    response.deadlineUtc = request.deadlineUtc;
    response.metadata = {{"http.status", status}, {"http.headers", headers}};
    response.payload
        = QJsonDocument(QJsonObject{{"code", status}, {"msg", message}})
              .toJson(QJsonDocument::Compact);

    DataRelay::ProtocolOutput output;
    output.message = std::move(response);
    output.completionHandle = completionHandle;
    return output;
}

}  // namespace TengdenSimulator
