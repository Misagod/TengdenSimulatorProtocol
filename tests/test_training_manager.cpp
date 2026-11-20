#include <QtTest>
#include <core/control_status.hpp>
#include <training/training_manager.hpp>

using namespace TengdenSimulator;

class TrainingManagerTest final : public QObject
{
    Q_OBJECT
private slots:
    void managesIndependentTrainingLifecycles()
    {
        TrainingManager manager;
        QString error;
        int status = 0;
        QVERIFY(manager.beginPublish(123, &status, &error));
        QVERIFY(manager.beginPublish(124, &status, &error));
        QCOMPARE(manager.size(), qsizetype(2));
        QVERIFY(!manager.authorize(123, &error));

        ActiveTraining first;
        first.trainId = 123;
        ActiveTraining second;
        second.trainId = 124;
        QVERIFY(manager.commitPublish(123, first, &error));
        QVERIFY(manager.commitPublish(124, second, &error));
        QVERIFY(manager.authorize(123, &error));
        QVERIFY(manager.authorize(124, &error));

        QVERIFY(manager.beginStop(123, &error));
        QVERIFY(!manager.authorize(123, &error));
        QVERIFY(manager.authorize(124, &error));
        QVERIFY(manager.completeEnd(123, &error));
        QVERIFY(!manager.state(123).has_value());
        QVERIFY(manager.authorize(124, &error));
    }

    void enforcesLimitAndDuplicateIds()
    {
        TrainingManager manager(2);
        QString error;
        int status = 0;
        QVERIFY(manager.beginPublish(1, &status, &error));
        QVERIFY(!manager.beginPublish(1, &status, &error));
        QCOMPARE(status, ControlStatus::Conflict);
        QVERIFY(manager.beginPublish(2, &status, &error));
        QVERIFY(!manager.beginPublish(3, &status, &error));
        QCOMPARE(status, ControlStatus::ServiceUnavailable);
        manager.rollbackPublish(1);
        QVERIFY(manager.beginPublish(3, &status, &error));
    }

    void restoresStoppingTrainingWithoutAffectingOthers()
    {
        TrainingManager manager;
        QString error;
        int status = 0;
        QVERIFY(manager.beginPublish(10, &status, &error));
        QVERIFY(manager.beginPublish(20, &status, &error));
        ActiveTraining first;
        first.trainId = 10;
        ActiveTraining second;
        second.trainId = 20;
        QVERIFY(manager.commitPublish(10, first, &error));
        QVERIFY(manager.commitPublish(20, second, &error));
        QVERIFY(manager.authorize(10, &error));
        QVERIFY(manager.authorize(20, &error));
        QVERIFY(manager.beginStop(10, &error));
        QVERIFY(manager.restoreActive(10, &error));
        QVERIFY(manager.authorize(10, &error));
        QVERIFY(manager.authorize(20, &error));
    }
};

QTEST_APPLESS_MAIN(TrainingManagerTest)
#include "test_training_manager.moc"
