#include <QtTest>
#include <aircraft/ckt0/ckt0_message_encoder.hpp>
#include <core/aircraft_encoder_registry.hpp>
#include <core/control_request_router.hpp>
#include <core/control_status.hpp>
#include <core/request_validator.hpp>
#include <engine/engine_message_encoder.hpp>
#include <tests/test_support.hpp>
#include <training/training_aircraft.hpp>

using namespace TengdenSimulator;
using namespace TestSupport;

namespace {

TrainControlRequest parsedPublish(const QJsonObject& publish)
{
    ControlRequest request;
    QString error;
    const auto valid = validateRequest(QStringLiteral("/trainControl"),
                                       publish,
                                       &request,
                                       &error);
    Q_ASSERT_X(valid, "parsedPublish", qPrintable(error));
    return std::get<TrainControlRequest>(std::move(request));
}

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
    const auto built
        = buildTrainingAircraftCatalog(parsedPublish(twoPlanePublish()),
                                       scenarioAircraft(),
                                       &active.aircraft,
                                       &error);
    Q_ASSERT_X(built, "activeTraining", qPrintable(error));
    return active;
}

class FakeEncoder final : public IAircraftMessageEncoder
{
public:
    class Snapshot final : public IAircraftSnapshot
    {
    public:
        Snapshot(quint32 typeCode, int revision)
            : m_typeCode(typeCode), revision(revision)
        {
        }

        quint32 typeCode() const noexcept override
        {
            return m_typeCode;
        }

        const int revision;

    private:
        quint32 m_typeCode;
    };

    explicit FakeEncoder(
        quint32 typeCode,
        quint32 failingPlaneCode = 0,
        OutputChannel channel = OutputChannel::Simulator)
        : m_typeCode(typeCode),
          m_failingPlaneCode(failingPlaneCode),
          m_channel(channel)
    {
    }

    quint32 typeCode() const override
    {
        return m_typeCode;
    }
    bool supports(ControlRequestKind) const override
    {
        return true;
    }
    EncodeOutcome encode(const ControlRequest&,
                         const AircraftEncodeContext& context) const override
    {
        const auto& target = context.target;
        if (target.code.planeCode == m_failingPlaneCode)
            return EncodeOutcome::rejected(QStringLiteral("test failure"));
        const auto current
            = std::dynamic_pointer_cast<const Snapshot>(
                context.currentSnapshot);
        const auto revision = current ? current->revision + 1 : 1;
        return EncodeOutcome::accepted(
            {{QByteArray("plane-") + QByteArray::number(target.code.planeCode),
              0,
              m_channel}},
            std::make_shared<Snapshot>(m_typeCode, revision));
    }

private:
    quint32 m_typeCode;
    quint32 m_failingPlaneCode;
    OutputChannel m_channel;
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
        QVERIFY2(buildTrainingAircraftCatalog(parsedPublish(twoPlanePublish()),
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
        QVERIFY(!buildTrainingAircraftCatalog(parsedPublish(duplicatePublish),
                                              scenarioAircraft(),
                                              &catalog,
                                              &error));
        QVERIFY(error.contains(QStringLiteral("planeId")));

        auto duplicateScenario = scenarioAircraft();
        duplicateScenario.append(duplicateScenario.first());
        QVERIFY(!buildTrainingAircraftCatalog(parsedPublish(twoPlanePublish()),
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

        ControlRequest emergency
            = EmergencyRequest{123, 10, 1002, 1, QJsonObject{}};
        QVERIFY(router.route(emergency, active, &routed, &status, &error));
        QCOMPARE(routed.targets.size(), 1);
        QCOMPARE(routed.targets.first()->planeId, qint64(1002));

        emergency = EmergencyRequest{123, 10, 9999, 1, QJsonObject{}};
        QVERIFY(!router.route(emergency, active, &routed, &status, &error));
        QCOMPARE(status, ControlStatus::Conflict);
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
        ChannelBindings channels;
        channels.bind(OutputChannel::Simulator, QStringLiteral("udp-1"));
        channels.bind(OutputChannel::EnvironmentControl,
                      QStringLiteral("environment-1"));
        QString error;
        QVERIFY(registry.registerEncoder(std::make_unique<FakeEncoder>(0x7696),
                                         &error));
        QVERIFY(registry.supports(0x7696, ControlRequestKind::TrainControl));
        QVERIFY(!registry.supports(0x9999, ControlRequestKind::TrainControl));
        QVERIFY(!registry.registerEncoder(std::make_unique<FakeEncoder>(0x7696),
                                          &error));
        AircraftSnapshotStore snapshots;
        const auto encoded
            = registry.encode(request, targets, channels, snapshots);
        QVERIFY2(encoded.error.isEmpty(), qPrintable(encoded.error));
        QCOMPARE(encoded.datagrams.size(), 2);
        QCOMPARE(encoded.pendingSnapshotUpdates.size(), 2);
        QVERIFY(snapshots.isEmpty());
        QCOMPARE(encoded.datagrams.at(1).planeId, qint64(1002));
        QCOMPARE(encoded.datagrams.at(1).targetChannelId,
                 QStringLiteral("udp-1"));
        snapshots.apply(encoded.pendingSnapshotUpdates);
        QCOMPARE(snapshots.size(), 2);
        QCOMPARE(std::dynamic_pointer_cast<const FakeEncoder::Snapshot>(
                     snapshots.find(1001))
                     ->revision,
                 1);

        const auto encodedAgain
            = registry.encode(request, targets, channels, snapshots);
        snapshots.apply(encodedAgain.pendingSnapshotUpdates);
        QCOMPARE(std::dynamic_pointer_cast<const FakeEncoder::Snapshot>(
                     snapshots.find(1001))
                     ->revision,
                 2);

        AircraftEncoderRegistry failing;
        QVERIFY(
            failing.registerEncoder(std::make_unique<FakeEncoder>(0x7696, 2),
                                    &error));
        const auto rejected
            = failing.encode(request, targets, channels, snapshots);
        QCOMPARE(rejected.status, ControlStatus::UnprocessableContent);
        QVERIFY(rejected.datagrams.isEmpty());
        QVERIFY(rejected.pendingSnapshotUpdates.isEmpty());

        AircraftEncoderRegistry unsupported;
        const auto missing
            = unsupported.encode(request, targets, channels, snapshots);
        QCOMPARE(missing.status, ControlStatus::NotImplemented);
        QVERIFY(missing.datagrams.isEmpty());

        AircraftEncoderRegistry environment;
        QVERIFY(environment.registerEncoder(
            std::make_unique<FakeEncoder>(
                0x7696, 0, OutputChannel::EnvironmentControl),
            &error));
        const auto environmentResult
            = environment.encode(request, targets, channels, snapshots);
        QVERIFY2(environmentResult.error.isEmpty(),
                 qPrintable(environmentResult.error));
        QCOMPARE(environmentResult.datagrams.size(), 2);
        QCOMPARE(environmentResult.datagrams.constFirst().targetChannelId,
                 QStringLiteral("environment-1"));

        const ChannelBindings noChannels;
        const auto unavailable
            = registry.encode(request, targets, noChannels, snapshots);
        QCOMPARE(unavailable.status, ControlStatus::InternalServerError);
        QVERIFY(unavailable.datagrams.isEmpty());
        QVERIFY(unavailable.pendingSnapshotUpdates.isEmpty());

        snapshots.clear();
        QVERIFY(snapshots.isEmpty());
    }

    void stateTwoSeparatesEngineAndAircraftMessages()
    {
        const auto active = activeTraining();
        const auto& aircraft = active.aircraft.all().constFirst();
        TrainControlRequest train;
        train.trainId = active.trainId;
        train.state = 2;
        const ControlRequest request = train;

        Ckt0MessageEncoder aircraftEncoder;
        const auto aircraftResult = aircraftEncoder.encode(
            request, AircraftEncodeContext{aircraft, {}});
        QVERIFY(aircraftResult.success);
        QCOMPARE(aircraftResult.payloads.size(), 1);
        QCOMPARE(aircraftResult.payloads.constFirst().payload,
                 QByteArray("FlowControl"));
        QCOMPARE(aircraftResult.payloads.constFirst().delayMs, 3000);

        EngineMessageEncoder engineEncoder;
        const auto enginePayload = engineEncoder.encode(request);
        QVERIFY(enginePayload.has_value());
        QCOMPARE(enginePayload->payload.size(), 14);
        QCOMPARE(enginePayload->payload, QByteArray("Initialization"));
        QCOMPARE(enginePayload->channel, OutputChannel::SimulationEngine);

        train.state = 3;
        QVERIFY(!engineEncoder.encode(ControlRequest{train}).has_value());
    }

};

QTEST_APPLESS_MAIN(AircraftRoutingTest)
#include "test_aircraft_routing.moc"
