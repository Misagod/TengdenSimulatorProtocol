#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>
#include <agent_protocol/frame_codec.hpp>
#include <agent_protocol/message_codec.hpp>
#include <algorithm>
#include <core/control_status.hpp>
#include <tengden_simulator_protocol.hpp>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

class ProtocolTest final : public QObject
{
    Q_OBJECT

private slots:
    void agentHandshakeIsFramedAndTargeted()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        auto hello = AgentProtocol::makeMessage(
            QStringLiteral("hello"),
            QJsonObject{
                {"hostId", 3001},
                {"agentInstanceId", "instance"},
                {"agentVersion", "0.3.0"},
                {"hostname", "host"},
                {"capabilities",
                 QJsonArray{"launch-transaction-v3",
                            "cancel-v2",
                            "status-v2"}}});
        DataRelay::MessageEnvelope input;
        input.payload
            = AgentProtocol::frame(AgentProtocol::encodeMessage(hello));
        input.metadata = {{"sourcePeer", "127.0.0.1:5000"}};
        auto context
            = routeContext("builtin.tcp", DataRelay::InvalidRequestHandle);
        context.source = channel("agent-1", "builtin.tcp", "launch-agent");
        QSignalSpy ready(&protocol,
                         &DataRelay::IForwardProtocol::outboundReady);
        QVERIFY(protocol.process(input, context).isEmpty());
        QCOMPARE(ready.size(), 1);
        const auto outputs = qvariant_cast<QList<DataRelay::ProtocolOutput>>(
            ready.takeFirst().constFirst());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(outputs.first().targetChannelId, QStringLiteral("agent-1"));
        QCOMPARE(outputs.first().message.metadata.value("peer").toString(),
                 QStringLiteral("127.0.0.1:5000"));
        AgentProtocol::FrameDecoder decoder;
        const auto frames
            = decoder.append(outputs.first().message.payload, &error);
        QCOMPARE(frames.size(), 1);
        AgentProtocol::Message ack;
        QVERIFY2(AgentProtocol::decodeMessage(frames.first(), &ack, &error),
                 qPrintable(error));
        QCOMPARE(ack.type, QStringLiteral("hello.ack"));
        QCOMPARE(ack.correlationId, hello.messageId);
        QVERIFY(!ack.sessionId.isEmpty());
    }

    void activationRequiresExactlyOneTarget()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        auto context = activationContext();
        QVERIFY2(protocol.activate(context, &error), qPrintable(error));

        context.availableChannels.removeLast();
        QVERIFY(!protocol.activate(context, &error));

        context = activationContext();
        context.availableChannels.append(
            channel("udp-2", "builtin.udp", "tengden-simulator"));
        QVERIFY(!protocol.activate(context, &error));

        context = activationContext();
        context.availableChannels.append(
            channel("engine-2", "builtin.udp", "simulation-engine"));
        QVERIFY(!protocol.activate(context, &error));

        context = activationContext();
        context.availableChannels.append(
            channel("environment-2", "builtin.udp", "environment-control"));
        QVERIFY(!protocol.activate(context, &error));

        context = activationContext();
        context.availableChannels.append(
            channel("status-2", "builtin.tcp", "training-center-status"));
        QVERIFY(!protocol.activate(context, &error));

        context = activationContext();
        context.availableChannels.append(
            channel("telemetry-2", "builtin.udp", "tengden-telemetry"));
        QVERIFY(!protocol.activate(context, &error));
    }

    void telemetrySourceBypassesControlRequestParsing()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));

        auto route = routeContext();
        route.source
            = channel("telemetry-1", "builtin.udp", "tengden-telemetry");
        const auto controlShapedTelemetry
            = controlMessage("/showTagControl",
                             QJsonObject{{"trainId", 123}, {"state", 1}});

        QVERIFY(protocol.process(controlShapedTelemetry, route).isEmpty());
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
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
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
        QCOMPARE(output.message.metadata.value("control.status").toInt(),
                 ControlStatus::Conflict);
        QVERIFY(!output.message.metadata.contains("http.status"));
        const auto body
            = QJsonDocument::fromJson(output.message.payload).object();
        QCOMPARE(body.value("code").toInt(), ControlStatus::Conflict);
    }

    void httpMetadataAddsHttpResponseFields()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));

        const auto input
            = httpRequest("/showTagControl",
                          QJsonObject{{"trainId", 123}, {"state", 1}});
        const auto outputs = protocol.process(input, routeContext());
        QCOMPARE(outputs.size(), 1);
        const auto& metadata = outputs.first().message.metadata;
        QCOMPARE(metadata.value("control.status").toInt(),
                 ControlStatus::Conflict);
        QCOMPARE(metadata.value("http.status").toInt(),
                 ControlStatus::Conflict);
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
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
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
            ControlStatus::BadRequest);
        QCOMPARE(outputs.first().completionHandle,
                 DataRelay::RequestHandle(42));
    }

    void publishRejectsAircraftWithoutEncoder()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));

        auto publish = validPublish();
        auto planes = publish.value("planes").toArray();
        auto unsupported = planes.first().toObject();
        unsupported.insert("planeId", 1002);
        unsupported.insert("typeCode", QStringLiteral("9999"));
        unsupported.insert("planeCode", QStringLiteral("2"));
        planes.append(unsupported);
        publish.insert("planes", planes);

        const auto outputs
            = protocol.process(httpRequest("/trainControl", publish),
                               routeContext());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(
            outputs.constFirst()
                .message.metadata.value("control.status")
                .toInt(),
            ControlStatus::NotImplemented);
        QVERIFY(QString::fromUtf8(outputs.constFirst().message.payload)
                    .contains(QStringLiteral("aircraft 1002 with typeCode "
                                             "0X9999")));

        const auto repeated
            = protocol.process(httpRequest("/trainControl", publish),
                               routeContext());
        QCOMPARE(repeated.size(), 1);
        QCOMPARE(repeated.constFirst()
                     .message.metadata.value("control.status")
                     .toInt(),
                 ControlStatus::NotImplemented);
    }

    void publishResolvesScenarioBeforeEncoding()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const auto archive
            = storedZip({{"PAC3/scenario.xml", scenarioXml(airplaneXml())}});
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            auto* socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [socket, archive] {
                socket->readAll();
                const auto headers = QByteArray(
                                         "HTTP/1.1 200 OK\r\nContent-Type: "
                                         "application/zip\r\nContent-Length: ")
                                     + QByteArray::number(archive.size())
                                     + "\r\nConnection: close\r\n\r\n";
                socket->write(headers + archive);
                socket->disconnectFromHost();
            });
        });

        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        QSignalSpy ready(&protocol,
                         &DataRelay::IForwardProtocol::outboundReady);
        auto publish = validPublish();
        auto scenario = publish.value("scenario").toObject();
        scenario.insert("url",
                        QStringLiteral("http://127.0.0.1:%1/scenario.zip")
                            .arg(server.serverPort()));
        publish.insert("scenario", scenario);

        QVERIFY(
            protocol
                .process(httpRequest("/trainControl", publish), routeContext())
                .isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 3000);
        const auto outputs = qvariant_cast<QList<DataRelay::ProtocolOutput>>(
            ready.takeFirst().constFirst());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(outputs.constFirst()
                     .message.metadata.value("control.status")
                     .toInt(),
                 ControlStatus::ServiceUnavailable);

        const auto afterFailure = protocol.process(
            httpRequest("/showTagControl",
                        QJsonObject{{"trainId", 123}, {"state", 1}}),
            routeContext());
        QCOMPARE(afterFailure.size(), 1);
        QCOMPARE(afterFailure.constFirst()
                     .message.metadata.value("control.status")
                     .toInt(),
                 ControlStatus::Conflict);
    }

    void publishRejectsRelativeScenarioUrl()
    {
        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        auto publish = validPublish();
        auto scenario = publish.value("scenario").toObject();
        scenario.insert("url", "/scenario.zip");
        publish.insert("scenario", scenario);
        const auto outputs
            = protocol.process(httpRequest("/trainControl", publish),
                               routeContext());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(outputs.constFirst()
                     .message.metadata.value("control.status")
                     .toInt(),
                 ControlStatus::BadRequest);
    }

    void publicationBuildsLaunchesForEveryPlane()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const auto archive
            = storedZip({{"scenario.xml",
                          scenarioXml(airplaneXml("7696", "1", "first")
                                      + airplaneXml("7696", "2", "second"))}});
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            auto* socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [socket, archive] {
                socket->readAll();
                socket->write(QByteArray("HTTP/1.1 200 OK\r\nContent-Length: ")
                              + QByteArray::number(archive.size())
                              + "\r\nConnection: close\r\n\r\n" + archive);
                socket->disconnectFromHost();
            });
        });

        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        QSignalSpy ready(&protocol,
                         &DataRelay::IForwardProtocol::outboundReady);

        auto hello = AgentProtocol::makeMessage(
            QStringLiteral("hello"),
            QJsonObject{
                {"hostId", 3001},
                {"agentInstanceId", "first-host"},
                {"agentVersion", "0.6.0"},
                {"hostname", "host"},
                {"capabilities",
                 QJsonArray{"launch-transaction-v3",
                            "cancel-v2",
                            "status-v2"}}});
        DataRelay::MessageEnvelope agentInput;
        agentInput.payload
            = AgentProtocol::frame(AgentProtocol::encodeMessage(hello));
        agentInput.metadata = {{"sourcePeer", "peer-3001"}};
        auto agentRoute
            = routeContext("builtin.tcp", DataRelay::InvalidRequestHandle);
        agentRoute.source = channel("agent-1", "builtin.tcp", "launch-agent");
        protocol.process(agentInput, agentRoute);
        QCOMPARE(ready.size(), 1);
        ready.clear();

        auto publish = validPublish();
        auto planes = publish.value("planes").toArray();
        auto second = planes.first().toObject();
        second.insert("planeId", 1002);
        second.insert("planeCode", "2");
        auto seats = second.value("seats").toArray();
        auto seat = seats.first().toObject();
        auto hosts = seat.value("hosts").toArray();
        auto host = hosts.first().toObject();
        host.insert("id", 3002);
        auto software = host.value("soft").toArray();
        auto soft = software.first().toObject();
        soft.insert("id", 4002);
        software[0] = soft;
        host.insert("soft", software);
        hosts[0] = host;
        seat.insert("hosts", hosts);
        seats[0] = seat;
        second.insert("seats", seats);
        planes.append(second);
        publish.insert("planes", planes);
        auto scenario = publish.value("scenario").toObject();
        scenario.insert("url",
                        QStringLiteral("http://127.0.0.1:%1/scenario.zip")
                            .arg(server.serverPort()));
        publish.insert("scenario", scenario);

        QVERIFY(
            protocol
                .process(httpRequest("/trainControl", publish), routeContext())
                .isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 3000);
        const auto outputs = qvariant_cast<QList<DataRelay::ProtocolOutput>>(
            ready.takeFirst().constFirst());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(
            outputs.first().message.metadata.value("control.status").toInt(),
            ControlStatus::ServiceUnavailable);
        QVERIFY(QString::fromUtf8(outputs.first().message.payload)
                    .contains(QStringLiteral("3002")));
    }

    void publishesDifferentTrainingsConcurrently()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const auto archive
            = storedZip({{"PAC3/scenario.xml", scenarioXml(airplaneXml())}});
        int connectionNumber = 0;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (server.hasPendingConnections())
            {
                auto* socket = server.nextPendingConnection();
                const auto delay = connectionNumber++ == 0 ? 80 : 10;
                connect(
                    socket,
                    &QTcpSocket::readyRead,
                    socket,
                    [socket, archive, delay] {
                        socket->readAll();
                        QTimer::singleShot(delay,
                                           socket,
                                           [socket, archive] {
                                               const auto headers
                                    = QByteArray(
                                          "HTTP/1.1 200 OK\r\nContent-Type: "
                                          "application/zip\r\nContent-Length: ")
                                      + QByteArray::number(archive.size())
                                      + "\r\nConnection: close\r\n\r\n";
                                               socket->write(headers + archive);
                                               socket->disconnectFromHost();
                                           });
                    });
            }
        });

        TengdenSimulatorProtocol protocol;
        QString error;
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        QSignalSpy ready(&protocol,
                         &DataRelay::IForwardProtocol::outboundReady);
        auto first = validPublish();
        auto firstScenario = first.value("scenario").toObject();
        firstScenario.insert("url",
                             QStringLiteral("http://127.0.0.1:%1/first.zip")
                                 .arg(server.serverPort()));
        first.insert("scenario", firstScenario);
        auto second = first;
        second.insert("trainId", 124);
        auto secondScenario = second.value("scenario").toObject();
        secondScenario.insert("url",
                              QStringLiteral("http://127.0.0.1:%1/second.zip")
                                  .arg(server.serverPort()));
        second.insert("scenario", secondScenario);

        QVERIFY(
            protocol
                .process(httpRequest("/trainControl", first), routeContext())
                .isEmpty());
        QVERIFY(
            protocol
                .process(httpRequest("/trainControl", second), routeContext())
                .isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 2, 3000);
        for (int index = 0; index < 2; ++index)
        {
            const auto outputs
                = qvariant_cast<QList<DataRelay::ProtocolOutput>>(
                    ready.at(index).constFirst());
            QCOMPARE(outputs.size(), 1);
            QCOMPARE(outputs.first()
                         .message.metadata.value("control.status")
                         .toInt(),
                     ControlStatus::ServiceUnavailable);
        }
    }

    void rejectsPublicationBeyondConfiguredLimit()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (server.hasPendingConnections())
            {
                auto* socket = server.nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, socket, [socket] {
                    socket->readAll();
                });
            }
        });

        TengdenSimulatorProtocol protocol;
        QString error;
        auto config = validConfig();
        config.insert("maxConcurrentTrainings", 1);
        QVERIFY2(protocol.configure(config, &error), qPrintable(error));
        QVERIFY2(protocol.activate(activationContext(), &error),
                 qPrintable(error));
        auto first = validPublish();
        auto scenario = first.value("scenario").toObject();
        scenario.insert("url",
                        QStringLiteral("http://127.0.0.1:%1/pending.zip")
                            .arg(server.serverPort()));
        first.insert("scenario", scenario);
        QVERIFY(
            protocol
                .process(httpRequest("/trainControl", first), routeContext())
                .isEmpty());

        auto second = first;
        second.insert("trainId", 124);
        const auto outputs
            = protocol.process(httpRequest("/trainControl", second),
                               routeContext());
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(
            outputs.first().message.metadata.value("control.status").toInt(),
            ControlStatus::ServiceUnavailable);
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
        QVERIFY2(protocol.configure(validConfig(), &error), qPrintable(error));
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

QTEST_GUILESS_MAIN(ProtocolTest)
#include "test_protocol.moc"
