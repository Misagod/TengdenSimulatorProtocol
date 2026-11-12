#include <QJsonDocument>
#include <QtTest>
#include <algorithm>
#include <tengden_simulator_protocol.hpp>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

class ProtocolTest final : public QObject
{
    Q_OBJECT

private slots:
    void activationRequiresExactlyOneTarget()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        auto context = activationContext();
        QVERIFY2(protocol.activate(context, &error), qPrintable(error));

        context.availableChannels.removeLast();
        QVERIFY(!protocol.activate(context, &error));

        context = activationContext();
        context.availableChannels.append(
            channel("udp-2", "builtin.udp", "tengden-simulator"));
        QVERIFY(!protocol.activate(context, &error));
    }

    void validRequestReturns501WithoutDatagram()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY(protocol.configure({}, &error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));

        const auto input
            = httpRequest("/showTagControl",
                          QJsonObject{{"trainId", 123}, {"state", 1}});
        const auto outputs = protocol.process(input, routeContext());
        QCOMPARE(outputs.size(), 1);
        const auto& output = outputs.constFirst();
        QCOMPARE(output.targetChannelId, QString());
        QCOMPARE(output.completionHandle, DataRelay::RequestHandle(42));
        QCOMPARE(output.message.kind, DataRelay::MessageKind::Error);
        QCOMPARE(output.message.correlationId, input.correlationId);
        QCOMPARE(output.message.metadata.value("http.status").toInt(), 501);
        const auto body
            = QJsonDocument::fromJson(output.message.payload).object();
        QCOMPARE(body.value("code").toInt(), 501);
        QVERIFY(!body.value("msg").toString().isEmpty());

        const auto headers
            = output.message.metadata.value("http.headers").toArray();
        QVERIFY(std::any_of(
            headers.cbegin(),
            headers.cend(),
            [](const QJsonValue& value) {
                const auto header = value.toObject();
                return header.value("name").toString() == "Content-Type"
                       && header.value("value").toString().startsWith(
                           "application/json");
            }));
    }

    void invalidRequestStatusIsPreserved_data()
    {
        QTest::addColumn<DataRelay::MessageEnvelope>("message");
        QTest::addColumn<int>("status");
        QTest::newRow("not-found")
            << httpRequest("/other", QJsonObject{}) << 404;
        QTest::newRow("method") << httpRequest(
            "/showTagControl",
            QJsonObject{{"trainId", 123}, {"state", 1}},
            "PUT") << 405;
        QTest::newRow("media") << httpRequest(
            "/showTagControl",
            QJsonObject{{"trainId", 123}, {"state", 1}},
            "POST",
            "text/plain") << 415;
        QTest::newRow("body")
            << httpRequest("/showTagControl",
                           QJsonObject{{"trainId", 123}, {"state", 3}})
            << 400;
    }

    void invalidRequestStatusIsPreserved()
    {
        QFETCH(DataRelay::MessageEnvelope, message);
        QFETCH(int, status);
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY(protocol.activate(activationContext(), &error));
        const auto outputs = protocol.process(message, routeContext());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(outputs.first().message.metadata.value("http.status").toInt(),
                 status);
        QCOMPARE(outputs.first().completionHandle,
                 DataRelay::RequestHandle(42));

        if (status == 405)
        {
            const auto headers = outputs.first()
                                     .message.metadata.value("http.headers")
                                     .toArray();
            QVERIFY(std::any_of(
                headers.cbegin(),
                headers.cend(),
                [](const QJsonValue& value) {
                    const auto header = value.toObject();
                    return header.value("name").toString() == "Allow"
                           && header.value("value").toString() == "POST";
                }));
        }
    }

    void ignoresNonHttpSources()
    {
        TengdenSimulatorProtocol protocol;
        auto context = routeContext();
        context.source.pluginId = "builtin.udp";
        const auto outputs = protocol.process(
            httpRequest("/showTagControl",
                        QJsonObject{{"trainId", 123}, {"state", 1}}),
            context);
        QVERIFY(outputs.isEmpty());
    }
};

QTEST_APPLESS_MAIN(ProtocolTest)
#include "test_protocol.moc"
