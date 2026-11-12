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

    void requestIsIndependentOfSourcePlugin_data()
    {
        QTest::addColumn<QString>("pluginId");
        QTest::newRow("http") << "builtin.http";
        QTest::newRow("mqtt") << "builtin.mqtt";
        QTest::newRow("tcp") << "builtin.tcp";
        QTest::newRow("udp") << "builtin.udp";
        QTest::newRow("custom") << "vendor.custom-channel";
    }

    void requestIsIndependentOfSourcePlugin()
    {
        QFETCH(QString, pluginId);
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));

        const auto input
            = controlMessage("/showTagControl",
                             QJsonObject{{"trainId", 123}, {"state", 1}});
        const auto outputs = protocol.process(input, routeContext(pluginId));
        QCOMPARE(outputs.size(), 1);
        const auto& output = outputs.constFirst();
        QCOMPARE(output.targetChannelId, QString());
        QCOMPARE(output.completionHandle, DataRelay::RequestHandle(42));
        QCOMPARE(output.message.kind, DataRelay::MessageKind::Error);
        QCOMPARE(output.message.correlationId, input.correlationId);
        QCOMPARE(output.message.metadata.value("control.status").toInt(), 501);
        QVERIFY(!output.message.metadata.contains("http.status"));
        const auto body
            = QJsonDocument::fromJson(output.message.payload).object();
        QCOMPARE(body.value("code").toInt(), 501);
    }

    void httpMetadataAddsHttpResponseFields()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));

        const auto input
            = httpRequest("/showTagControl",
                          QJsonObject{{"trainId", 123}, {"state", 1}});
        const auto outputs = protocol.process(input, routeContext());
        QCOMPARE(outputs.size(), 1);
        const auto& metadata = outputs.first().message.metadata;
        QCOMPARE(metadata.value("control.status").toInt(), 501);
        QCOMPARE(metadata.value("http.status").toInt(), 501);
        const auto headers = metadata.value("http.headers").toArray();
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

    void invalidRequestReturnsGeneric400()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        const auto input
            = controlMessage("/showTagControl",
                             QJsonObject{{"trainId", 123}, {"state", 3}});
        const auto outputs
            = protocol.process(input, routeContext("builtin.mqtt"));
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(
            outputs.first().message.metadata.value("control.status").toInt(),
            400);
        QCOMPARE(outputs.first().completionHandle,
                 DataRelay::RequestHandle(42));
    }

    void eventFailuresDoNotProduceResponses_data()
    {
        QTest::addColumn<QJsonObject>("body");
        QTest::newRow("invalid") << QJsonObject{{"trainId", 123}, {"state", 3}};
        QTest::newRow("encoder-unavailable")
            << QJsonObject{{"trainId", 123}, {"state", 1}};
    }

    void eventFailuresDoNotProduceResponses()
    {
        QFETCH(QJsonObject, body);
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        const auto input = controlMessage("/showTagControl",
                                          body,
                                          DataRelay::MessageKind::Event);
        QVERIFY(
            protocol.process(input, routeContext("builtin.mqtt")).isEmpty());
    }

    void ignoresNonCanonicalTopics_data()
    {
        QTest::addColumn<QString>("topic");
        QTest::newRow("method-prefix") << "POST /showTagControl";
        QTest::newRow("path-prefix") << "/api/showTagControl";
        QTest::newRow("wrong-case") << "/showtagControl";
        QTest::newRow("unknown") << "/other";
    }

    void ignoresNonCanonicalTopics()
    {
        QFETCH(QString, topic);
        TengdenSimulatorProtocol protocol;
        const auto input
            = controlMessage(topic,
                             QJsonObject{{"trainId", 123}, {"state", 1}});
        QVERIFY(protocol.process(input, routeContext()).isEmpty());
    }

    void ignoresNonInputKinds_data()
    {
        QTest::addColumn<DataRelay::MessageKind>("kind");
        QTest::newRow("response") << DataRelay::MessageKind::Response;
        QTest::newRow("error") << DataRelay::MessageKind::Error;
        QTest::newRow("unspecified") << DataRelay::MessageKind::Unspecified;
    }

    void ignoresNonInputKinds()
    {
        QFETCH(DataRelay::MessageKind, kind);
        TengdenSimulatorProtocol protocol;
        const auto input
            = controlMessage("/showTagControl",
                             QJsonObject{{"trainId", 123}, {"state", 1}},
                             kind);
        QVERIFY(protocol.process(input, routeContext()).isEmpty());
    }

    void requestWithoutHandleDoesNotProduceResponse()
    {
        TengdenSimulatorProtocol protocol;
        const auto input
            = controlMessage("/showTagControl",
                             QJsonObject{{"trainId", 123}, {"state", 1}});
        QVERIFY(protocol
                    .process(input,
                             routeContext("builtin.mqtt",
                                          DataRelay::InvalidRequestHandle))
                    .isEmpty());
    }
};

QTEST_APPLESS_MAIN(ProtocolTest)
#include "test_protocol.moc"
