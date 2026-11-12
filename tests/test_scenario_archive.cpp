#include <QtTest>
#include <scenario/zip_archive_reader.hpp>
#include <tests/test_support.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

class ScenarioArchiveTest final : public QObject
{
    Q_OBJECT
private slots:
    void extractsNestedCaseInsensitivePath()
    {
        const auto xml = scenarioXml(airplaneXml());
        const auto archive = storedZip({{"PAC3/SCENARIO.XML", xml}});
        QByteArray output;
        QString error;
        QVERIFY2(extractScenarioXml(archive, 1024 * 1024, &output, &error),
                 qPrintable(error));
        QCOMPARE(output, xml);
    }

    void rejectsMissingDuplicateCorruptAndOversize()
    {
        QByteArray output;
        QString error;
        QVERIFY(!extractScenarioXml(storedZip({{"other.txt", "x"}}),
                                    1024,
                                    &output,
                                    &error));
        QVERIFY(!extractScenarioXml(storedZip({{"a/scenario.xml", "a"},
                                               {"b/scenario.xml", "b"}}),
                                    1024,
                                    &output,
                                    &error));
        QVERIFY(!extractScenarioXml("not-a-zip", 1024, &output, &error));
        QVERIFY(!extractScenarioXml(storedZip({{"scenario.xml", "12345"}}),
                                    4,
                                    &output,
                                    &error));

        auto corrupt = storedZip({{"scenario.xml", "xml"}});
        corrupt[42] = char(corrupt[42] ^ 0x01);
        QVERIFY(!extractScenarioXml(corrupt, 1024, &output, &error));
    }
};

QTEST_APPLESS_MAIN(ScenarioArchiveTest)
#include "test_scenario_archive.moc"
