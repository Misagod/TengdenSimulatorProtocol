#include <QtTest>
#include <scenario/scenario_parser.hpp>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

class ScenarioParserTest final : public QObject
{
    Q_OBJECT
private slots:
    void parsesAndSelectsNumericHex()
    {
        const auto xml = scenarioXml(airplaneXml("0X7696", "0X1", "first")
                                     + airplaneXml("00007696", "0002", "second"));
        QList<ScenarioAirplane> airplanes;
        QString error;
        QVERIFY2(parseScenarioAirplanes(xml, &airplanes, &error),
                 qPrintable(error));
        QCOMPARE(airplanes.size(), 2);
        ScenarioAirplane selected;
        QVERIFY2(selectScenarioAirplane(airplanes,
                                        AircraftCode{0x7696, 1},
                                        &selected,
                                        &error),
                 qPrintable(error));
        QCOMPARE(selected.name, QString("first"));
    }

    void rejectsMalformedMissingAndAmbiguous()
    {
        QList<ScenarioAirplane> airplanes;
        QString error;
        QVERIFY(!parseScenarioAirplanes("<scenario><airplane>",
                                        &airplanes,
                                        &error));
        QVERIFY(!parseScenarioAirplanes(
            scenarioXml("<airplane><typeCode>1</typeCode></airplane>"),
            &airplanes,
            &error));
        QVERIFY(parseScenarioAirplanes(
            scenarioXml(airplaneXml() + airplaneXml()),
            &airplanes,
            &error));
        QVERIFY(!selectScenarioAirplane(airplanes,
                                       AircraftCode{0x7696, 1},
                                       nullptr,
                                       &error));
        QVERIFY(!selectScenarioAirplane(airplanes,
                                       AircraftCode{0x9999, 1},
                                       nullptr,
                                       &error));
    }

    void parsesAllAirplaneParameters()
    {
        const QByteArray airplane = R"xml(
<airplane>
  <typeCode>0X7696</typeCode><name>uav1</name><planeCode>0X1</planeCode>
  <initialOilVolume>650</initialOilVolume>
  <position><heading>133</heading><longitude>119.459603</longitude>
    <latitude>25.573403</latitude><altitude>5</altitude></position>
  <weapon1A>0X15</weapon1A><weapon1B>0X29</weapon1B>
  <weapon2A>0X6B</weapon2A><weapon2B>0X83</weapon2B>
  <weapon3A>0X97</weapon3A><weapon3B>0X97</weapon3B>
  <weapon4A>0XD6</weapon4A><weapon4B>0XA2</weapon4B>
  <takeOffAirport><guid>1001</guid><name>新竹机场</name>
    <a0Lon>120.899</a0Lon><a0Lat>24.7748</a0Lat><a0Alt>200</a0Alt>
    <a1Lon>120.937</a1Lon><a1Lat>24.8091</a1Lat><a1Alt>0</a1Alt>
    <a2Lon>120.948</a2Lon><a2Lat>24.8192</a2Lat><a2Alt>0</a2Alt>
    <d0Lon>120.935</d0Lon><d0Lat>24.8073</d0Lat><d0Alt>0</d0Alt>
    <d1Lon>120.935</d1Lon><d1Lat>24.8233</d1Lat><d1Alt>0</d1Alt>
    <d2Lon>120.984</d2Lon><d2Lat>24.8516</d2Lat><d2Alt>300</d2Alt>
  </takeOffAirport>
  <landAirport><guid>1002</guid><name>龙田机场</name>
    <a0Lon>119.423</a0Lon><a0Lat>25.5324</a0Lat><a0Alt>205.2</a0Alt>
    <a1Lon>119.458</a1Lon><a1Lat>25.5693</a1Lat><a1Alt>4.34</a1Alt>
    <a2Lon>119.465</a2Lon><a2Lat>25.576</a2Lat><a2Alt>4.34</a2Alt>
    <d0Lon>119.456</d0Lon><d0Lat>25.5671</d0Lat><d0Alt>4.34</d0Alt>
    <d1Lon>119.466</d1Lon><d1Lat>25.578</d1Lat><d1Alt>4.34</d1Alt>
    <d2Lon>119.502</d2Lon><d2Lat>25.615</d2Lat><d2Alt>305.2</d2Alt>
  </landAirport>
</airplane>)xml";

        QList<ScenarioAirplane> airplanes;
        QString error;
        QVERIFY2(parseScenarioAirplanes(scenarioXml(airplane),
                                        &airplanes,
                                        &error),
                 qPrintable(error));
        QCOMPARE(airplanes.size(), 1);
        const auto& parsed = airplanes.constFirst();
        QCOMPARE(parsed.name, QStringLiteral("uav1"));
        QCOMPARE(parsed.code.typeCode, quint32(0x7696));
        QCOMPARE(parsed.code.planeCode, quint32(1));
        QCOMPARE(parsed.initialOilVolume, std::optional<double>(650));
        QVERIFY(parsed.position);
        QCOMPARE(parsed.position->heading, std::optional<double>(133));
        QCOMPARE(parsed.position->longitude,
                 std::optional<double>(119.459603));
        QCOMPARE(parsed.position->latitude, std::optional<double>(25.573403));
        QCOMPARE(parsed.position->altitude, std::optional<double>(5));
        QCOMPARE(parsed.weapon1A, std::optional<quint32>(0x15));
        QCOMPARE(parsed.weapon1B, std::optional<quint32>(0x29));
        QCOMPARE(parsed.weapon2A, std::optional<quint32>(0x6B));
        QCOMPARE(parsed.weapon2B, std::optional<quint32>(0x83));
        QCOMPARE(parsed.weapon3A, std::optional<quint32>(0x97));
        QCOMPARE(parsed.weapon3B, std::optional<quint32>(0x97));
        QCOMPARE(parsed.weapon4A, std::optional<quint32>(0xD6));
        QCOMPARE(parsed.weapon4B, std::optional<quint32>(0xA2));

        QVERIFY(parsed.takeOffAirport);
        QCOMPARE(parsed.takeOffAirport->guid, std::optional<qint64>(1001));
        QCOMPARE(parsed.takeOffAirport->name, QStringLiteral("新竹机场"));
        QCOMPARE(parsed.takeOffAirport->approach0.longitude,
                 std::optional<double>(120.899));
        QCOMPARE(parsed.takeOffAirport->approach1.latitude,
                 std::optional<double>(24.8091));
        QCOMPARE(parsed.takeOffAirport->approach2.altitude,
                 std::optional<double>(0));
        QCOMPARE(parsed.takeOffAirport->departure0.longitude,
                 std::optional<double>(120.935));
        QCOMPARE(parsed.takeOffAirport->departure1.latitude,
                 std::optional<double>(24.8233));
        QCOMPARE(parsed.takeOffAirport->departure2.altitude,
                 std::optional<double>(300));

        QVERIFY(parsed.landAirport);
        QCOMPARE(parsed.landAirport->guid, std::optional<qint64>(1002));
        QCOMPARE(parsed.landAirport->name, QStringLiteral("龙田机场"));
        QCOMPARE(parsed.landAirport->approach0.altitude,
                 std::optional<double>(205.2));
        QCOMPARE(parsed.landAirport->approach1.longitude,
                 std::optional<double>(119.458));
        QCOMPARE(parsed.landAirport->approach2.latitude,
                 std::optional<double>(25.576));
        QCOMPARE(parsed.landAirport->departure0.altitude,
                 std::optional<double>(4.34));
        QCOMPARE(parsed.landAirport->departure1.longitude,
                 std::optional<double>(119.466));
        QCOMPARE(parsed.landAirport->departure2.latitude,
                 std::optional<double>(25.615));
    }

    void rejectsInvalidExtendedParameters()
    {
        QList<ScenarioAirplane> airplanes;
        QString error;
        QVERIFY(!parseScenarioAirplanes(
            scenarioXml(
                "<airplane><typeCode>7696</typeCode><planeCode>1</planeCode>"
                "<initialOilVolume>lots</initialOilVolume></airplane>"),
            &airplanes,
            &error));
        QVERIFY(error.contains(QStringLiteral("initialOilVolume")));

        QVERIFY(!parseScenarioAirplanes(
            scenarioXml(
                "<airplane><typeCode>7696</typeCode><planeCode>1</planeCode>"
                "<weapon1A>not-hex</weapon1A></airplane>"),
            &airplanes,
            &error));
        QVERIFY(error.contains(QStringLiteral("weapon1A")));
    }
};

QTEST_APPLESS_MAIN(ScenarioParserTest)
#include "test_scenario_parser.moc"
