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
};

QTEST_APPLESS_MAIN(ScenarioParserTest)
#include "test_scenario_parser.moc"
