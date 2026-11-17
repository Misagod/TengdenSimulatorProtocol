#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <core/control_status.hpp>
#include <core/response_factory.hpp>

namespace TengdenSimulator {

DataRelay::ProtocolOutput controlResponse(
    const DataRelay::MessageEnvelope& request,
    DataRelay::RequestHandle completionHandle,
    int status,
    const QString& message)
{
    DataRelay::MessageEnvelope response;
    response.kind = status >= ControlStatus::BadRequest
                        ? DataRelay::MessageKind::Error
                        : DataRelay::MessageKind::Response;
    response.messageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    response.correlationId = request.correlationId;
    response.timestampUtc = QDateTime::currentDateTimeUtc();
    response.deadlineUtc = request.deadlineUtc;
    response.metadata = {{"control.status", status},
                         {"content.type", "application/json; charset=utf-8"}};
    if (request.metadata.contains("http.method")
        || request.metadata.contains("http.path"))
    {
        response.metadata.insert("http.status", status);
        response.metadata.insert(
            "http.headers",
            QJsonArray{
                QJsonObject{{"name", "Content-Type"},
                            {"value", "application/json; charset=utf-8"}}});
    }
    response.payload
        = QJsonDocument(QJsonObject{{"code", status}, {"msg", message}})
              .toJson(QJsonDocument::Compact);

    DataRelay::ProtocolOutput output;
    output.message = std::move(response);
    output.completionHandle = completionHandle;
    return output;
}

}  // namespace TengdenSimulator
