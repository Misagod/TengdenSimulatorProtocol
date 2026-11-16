#include <QtTest>
#include <core/aircraft_encoder_registry.hpp>
#include <core/control_request_router.hpp>
#include <tests/test_support.hpp>
#include <training/training_aircraft.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

namespace {

QJsonObject twoPlanePublish()
{
    auto publish = validPublish();
    auto planes = publish.value("planes").toArray();
    auto second = planes.first().toObject();
    second.insert("planeId", 1002);
    second.insert("planeCode", "0X2");
    second.insert("name", "Aircraft B");
    planes.append(second);
    publish.insert("planes", planes);
    return publish;
}

QList<ScenarioAirplane> scenarioAircraft()
{
    return {{"Scenario A", "7696", "1", {0x7696, 1}},
            {"Scenario B", "0X7696", "0002", {0x7696, 2}},
            {"Not participating", "9999", "1", {0x9999, 1}}};
}

ActiveTraining activeTraining()
{
    ActiveTraining active;
    active.trainId = 123;
    QString error;
    const auto built = buildTrainingAircraftCatalog(twoPlanePublish(),
                                                     scenarioAircraft(),
                                                     &active.aircraft,
                                                     &error);
    Q_ASSERT_X(built, "activeTraining", qPrintable(error));
    return active;
}

class FakeEncoder final : public IAircraftMessageEncoder
{
public:
    explicit FakeEncoder(quint32 typeCode, quint32 failingPlaneCode = 0)
        : m_typeCode(typeCode),
          m_failingPlaneCode(failingPlaneCode)
    {
    }

    quint32 typeCode() const override { return m_typeCode; }
    bool supports(ControlRequestKind) const override { return true; }
    EncodeOutcome encode(const ControlRequest&,
                         const TrainingAircraft& target) const override
    {
        if (target.code.planeCode == m_failingPlaneCode)
            return {false, {}, 422, QStringLiteral("test failure")};
        return {true,
                {QByteArray("plane-")
                 + QByteArray::number(target.code.planeCode)},
                200,
                {}};
    }

private:
    quint32 m_typeCode;
    quint32 m_failingPlaneCode;
};

}  // namespace

class AircraftRoutingTest final : public QObject
{
    Q_OBJECT
private slots:
    void buildsCompleteAircraftCatalog()
    {
        TrainingAircraftCatalog catalog;
        QString error;
        QVERIFY2(buildTrainingAircraftCatalog(twoPlanePublish(),
                                              scenarioAircraft(),
                                              &catalog,
                                              &error),
                 qPrintable(error));
        QCOMPARE(catalog.all().size(), 2);
        QCOMPARE(catalog.findByPlaneId(1001)->code.planeCode, quint32(1));
        QCOMPARE(catalog.findByCode({0x7696, 2})->planeId, qint64(1002));
    }

    void rejectsAmbiguousAircraftMappings()
    {
        QString error;
        TrainingAircraftCatalog catalog;
        auto duplicatePublish = twoPlanePublish();
        auto planes = duplicatePublish.value("planes").toArray();
        auto duplicate = planes.at(1).toObject();
        duplicate.insert("planeId", 1001);
        planes[1] = duplicate;
        duplicatePublish.insert("planes", planes);
        QVERIFY(!buildTrainingAircraftCatalog(duplicatePublish,
                                              scenarioAircraft(),
                                              &catalog,
                                              &error));
        QVERIFY(error.contains(QStringLiteral("planeId")));

        auto duplicateScenario = scenarioAircraft();
        duplicateScenario.append(duplicateScenario.first());
        QVERIFY(!buildTrainingAircraftCatalog(twoPlanePublish(),
                                              duplicateScenario,
                                              &catalog,
                                              &error));
        QVERIFY(error.contains(QStringLiteral("multiple")));
    }

    void routesExplicitAndBroadcastRequests()
    {
        const auto active = activeTraining();
        ControlRequestRouter router;
        RoutedControlRequest routed;
        int status = 0;
        QString error;
        ControlRequest broadcast
            = TagControlRequest{123, 1, QJsonObject{{"trainId", 123}}};
        QVERIFY(router.route(broadcast, active, &routed, &status, &error));
        QCOMPARE(routed.action, ControlAction::SimulatorCommand);
        QCOMPARE(routed.targets.size(), 2);

        ControlRequest emergency = EmergencyRequest{123,
                                                    10,
                                                    1002,
                                                    1,
                                                    QJsonObject{}};
        QVERIFY(router.route(emergency, active, &routed, &status, &error));
        QCOMPARE(routed.targets.size(), 1);
        QCOMPARE(routed.targets.first()->planeId, qint64(1002));

        emergency = EmergencyRequest{123, 10, 9999, 1, QJsonObject{}};
        QVERIFY(!router.route(emergency, active, &routed, &status, &error));
        QCOMPARE(status, 409);
    }

    void selectsEncoderAndCommitsAtomically()
    {
        const auto active = activeTraining();
        QList<const TrainingAircraft*> targets;
        for (const auto& aircraft : active.aircraft.all())
            targets.append(&aircraft);
        ControlRequest request
            = TagControlRequest{123, 1, QJsonObject{{"trainId", 123}}};

        AircraftEncoderRegistry registry;
        QString error;
        QVERIFY(registry.registerEncoder(std::make_unique<FakeEncoder>(0x7696),
                                         &error));
        QVERIFY(!registry.registerEncoder(
            std::make_unique<FakeEncoder>(0x7696), &error));
        const auto encoded = registry.encode(request, targets);
        QVERIFY2(encoded.error.isEmpty(), qPrintable(encoded.error));
        QCOMPARE(encoded.datagrams.size(), 2);
        QCOMPARE(encoded.datagrams.at(1).planeId, qint64(1002));

        AircraftEncoderRegistry failing;
        QVERIFY(failing.registerEncoder(
            std::make_unique<FakeEncoder>(0x7696, 2), &error));
        const auto rejected = failing.encode(request, targets);
        QCOMPARE(rejected.status, 422);
        QVERIFY(rejected.datagrams.isEmpty());

        AircraftEncoderRegistry unsupported;
        const auto missing = unsupported.encode(request, targets);
        QCOMPARE(missing.status, 501);
        QVERIFY(missing.datagrams.isEmpty());
    }
};

QTEST_APPLESS_MAIN(AircraftRoutingTest)
#include "test_aircraft_routing.moc"
