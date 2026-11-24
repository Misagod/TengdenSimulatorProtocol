#include <QtTest>
#include <core/control_status.hpp>
#include <core/request_parser.hpp>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

class RequestParserTest final : public QObject
{
    Q_OBJECT

private slots:
    void acceptsAllEndpoints_data()
    {
        QTest::addColumn<QString>("topic");
        QTest::addColumn<QJsonObject>("body");
        QTest::addColumn<QString>("type");

        QTest::newRow("train")
            << "/trainControl"
            << QJsonObject{{"trainId", 123}, {"state", 2}, {"speed", 1}}
            << "train-control";
        QTest::newRow("weather")
            << "/sendWeather" << validWeather() << "weather";
        QTest::newRow("emi") << "/sendEMI" << validEmi() << "emi";
        QTest::newRow("tag")
            << "/showTagControl" << QJsonObject{{"trainId", 123}, {"state", 1}}
            << "tag-control";
        QTest::newRow("virtual")
            << "/sendVirtualTroops" << validVirtualTroops() << "virtual-troops";
        QTest::newRow("time") << "/sendTime"
                              << QJsonObject{{"trainId", 123},
                                             {"seasonType", 1},
                                             {"timeType", 1},
                                             {"dynamicTime", "140000"}}
                              << "time-control";
        QTest::newRow("emergency")
            << "/sendEmergency" << validEmergency() << "emergency";
    }

    void acceptsAllEndpoints()
    {
        QFETCH(QString, topic);
        QFETCH(QJsonObject, body);
        QFETCH(QString, type);
        body.insert("futureOptionalField", true);

        ControlRequest request;
        ParseError error;
        QVERIFY2(m_parser.parse(controlMessage(topic, body), &request, &error),
                 qPrintable(error.message));
        QCOMPARE(requestTypeName(request), type);
        QCOMPARE(requestTrainId(request), 123);
        if (const auto* emergency = std::get_if<EmergencyRequest>(&request))
            QCOMPARE(emergency->airplaneId, qint64(1001));
    }

    void acceptsTrainVariants()
    {
        ControlRequest request;
        ParseError error;
        QVERIFY2(m_parser.parse(controlMessage("/trainControl", validPublish()),
                                &request,
                                &error),
                 qPrintable(error.message));
        const auto* publish = std::get_if<TrainControlRequest>(&request);
        QVERIFY(publish);
        QCOMPARE(publish->aircraft.size(), 1);
        QCOMPARE(publish->aircraft.first().planeId, qint64(1001));
        QCOMPARE(publish->aircraft.first().name, QStringLiteral("Aircraft A"));
        QCOMPARE(publish->aircraft.first().code.typeCode, quint32(0x7696));
        QCOMPARE(publish->aircraft.first().code.planeCode, quint32(0x1));

        const QJsonObject restart{{"trainId", 123},
                                  {"airplaneId", 1001},
                                  {"seatId", 2001},
                                  {"computerHostId", 3001},
                                  {"softwareId", 4001},
                                  {"operation", "restart-software"}};
        QVERIFY2(m_parser.parse(controlMessage("/trainControl", restart),
                                &request,
                                &error),
                 qPrintable(error.message));
        QCOMPARE(requestTypeName(request), QString("restart-software"));

        const QJsonObject save{{"trainId", 123},
                               {"state", 6},
                               {"recordName", "checkpoint"},
                               {"recordTag", "record-1"}};
        QVERIFY2(m_parser.parse(controlMessage("/trainControl", save),
                                &request,
                                &error),
                 qPrintable(error.message));

        const QJsonObject stop{{"trainId", 123}, {"state", 5}};
        QVERIFY2(m_parser.parse(controlMessage("/trainControl", stop),
                                &request,
                                &error),
                 qPrintable(error.message));
        const auto* stopRequest = std::get_if<TrainControlRequest>(&request);
        QVERIFY(stopRequest);
        QCOMPARE(stopRequest->state, 5);
        QVERIFY(stopRequest->aircraft.isEmpty());
    }

    void acceptsRegardlessOfTransportMetadata()
    {
        ControlRequest request;
        ParseError error;
        const auto message
            = httpRequest("/sendEMI", validEmi(), "GET", "text/plain");
        QVERIFY2(m_parser.parse(message, &request, &error),
                 qPrintable(error.message));
    }

    void acceptsOnlyCanonicalTopics_data()
    {
        QTest::addColumn<QString>("topic");
        QTest::newRow("method-prefix") << "POST /sendEMI";
        QTest::newRow("path-prefix") << "/api/sendEMI";
        QTest::newRow("wrong-case") << "/sendEmi";
        QTest::newRow("trailing-slash") << "/sendEMI/";
        QTest::newRow("missing-slash") << "sendEMI";
        QTest::newRow("unknown") << "/other";
    }

    void acceptsOnlyCanonicalTopics()
    {
        QFETCH(QString, topic);
        QVERIFY(!RequestParser::supportsTopic(topic));
        ControlRequest request;
        ParseError error;
        QVERIFY(!m_parser.parse(controlMessage(topic, validEmi()),
                                &request,
                                &error));
        QCOMPARE(error.code, ControlStatus::BadRequest);
    }

    void rejectsMalformedJson()
    {
        auto message = controlMessage("/sendEMI", validEmi());
        message.payload = "{";
        ControlRequest request;
        ParseError error;
        QVERIFY(!m_parser.parse(message, &request, &error));
        QCOMPARE(error.code, ControlStatus::BadRequest);
    }

    void rejectsInvalidTrainControls_data()
    {
        QTest::addColumn<QJsonObject>("body");
        QTest::newRow("state-eight")
            << QJsonObject{{"trainId", 123}, {"state", 8}};
        QTest::newRow("speed-required")
            << QJsonObject{{"trainId", 123}, {"state", 10}};
        QTest::newRow("save-fields")
            << QJsonObject{{"trainId", 123}, {"state", 6}};
        QTest::newRow("unknown-operation")
            << QJsonObject{{"trainId", 123}, {"operation", "other"}};
        QTest::newRow("publish-fields-on-start")
            << QJsonObject{{"trainId", 123},
                           {"state", 2},
                           {"subject", QJsonObject{}}};
        QTest::newRow("publish-fields-on-stop")
            << QJsonObject{{"trainId", 123},
                           {"state", 5},
                           {"subject", QJsonObject{}}};
        QTest::newRow("record-fields-on-pause")
            << QJsonObject{{"trainId", 123},
                           {"state", 3},
                           {"recordName", "unexpected"}};

        auto badPublish = validPublish();
        auto engine = badPublish.value("engineSeat").toObject();
        engine.insert("user",
                      QJsonArray{QJsonObject{{"id", 1}, {"name", "X"}}});
        badPublish.insert("engineSeat", engine);
        QTest::newRow("engine-users") << badPublish;

        badPublish = validPublish();
        auto planes = badPublish.value("planes").toArray();
        auto plane = planes.first().toObject();
        auto seats = plane.value("seats").toArray();
        auto seat = seats.first().toObject();
        auto hosts = seat.value("hosts").toArray();
        auto host = hosts.first().toObject();
        auto software = host.value("soft").toArray();
        auto soft = software.first().toObject();
        auto features = soft.value("statusFeatures").toObject();
        features.insert("criterion",
                        QJsonArray{QJsonObject{{"index", 16}, {"value", 170}}});
        soft.insert("statusFeatures", features);
        software.replace(0, soft);
        host.insert("soft", software);
        hosts.replace(0, host);
        seat.insert("hosts", hosts);
        seats.replace(0, seat);
        plane.insert("seats", seats);
        planes.replace(0, plane);
        badPublish.insert("planes", planes);
        QTest::newRow("criterion-range") << badPublish;

        badPublish = validPublish();
        planes = badPublish.value("planes").toArray();
        plane = planes.first().toObject();
        plane.insert("typeCode", "not-hex");
        planes.replace(0, plane);
        badPublish.insert("planes", planes);
        QTest::newRow("type-code-format") << badPublish;

        badPublish = validPublish();
        planes = badPublish.value("planes").toArray();
        plane = planes.first().toObject();
        plane.insert("planeCode", "100000000");
        planes.replace(0, plane);
        badPublish.insert("planes", planes);
        QTest::newRow("plane-code-range") << badPublish;
    }

    void rejectsInvalidTrainControls()
    {
        QFETCH(QJsonObject, body);
        ControlRequest request;
        ParseError error;
        QVERIFY(!m_parser.parse(controlMessage("/trainControl", body),
                                &request,
                                &error));
        QCOMPARE(error.code, ControlStatus::BadRequest);
    }

    void rejectsEndpointSpecificErrors_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QJsonObject>("body");

        auto weather = validWeather();
        weather.insert("points",
                       QJsonArray{QJsonObject{{"lon", 118.5}, {"lat", 24.8}}});
        QTest::newRow("weather-polygon") << "/sendWeather" << weather;

        auto emi = validEmi();
        emi.insert("side", 4);
        QTest::newRow("emi-side") << "/sendEMI" << emi;

        QTest::newRow("tag-state")
            << "/showTagControl" << QJsonObject{{"trainId", 123}, {"state", 0}};

        auto troops = validVirtualTroops();
        troops.insert("points", QJsonArray{});
        QTest::newRow("troop-points") << "/sendVirtualTroops" << troops;

        QTest::newRow("dynamic-period")
            << "/sendTime"
            << QJsonObject{{"trainId", 123},
                           {"seasonType", 1},
                           {"timeType", 1},
                           {"dynamicTime", "140000"},
                           {"period", 2}};
        QTest::newRow("invalid-time") << "/sendTime"
                                      << QJsonObject{{"trainId", 123},
                                                     {"seasonType", 1},
                                                     {"timeType", 1},
                                                     {"dynamicTime", "256199"}};

        auto emergency = validEmergency();
        emergency.insert("state", 2);
        QTest::newRow("emergency-state") << "/sendEmergency" << emergency;
    }

    void rejectsEndpointSpecificErrors()
    {
        QFETCH(QString, path);
        QFETCH(QJsonObject, body);
        ControlRequest request;
        ParseError error;
        QVERIFY(!m_parser.parse(controlMessage(path, body), &request, &error));
        QCOMPARE(error.code, ControlStatus::BadRequest);
    }

private:
    RequestParser m_parser;
};

QTEST_APPLESS_MAIN(RequestParserTest)
#include "test_request_parser.moc"
