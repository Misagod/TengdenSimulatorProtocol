#include <QtTest>
#include <training/training_session.hpp>

using namespace TengdenSimulator;

class TrainingSessionTest final : public QObject
{
    Q_OBJECT
private slots:
    void publicationLifecycle()
    {
        TrainingSession session;
        QString error;
        QCOMPARE(session.state(), TrainingSession::State::Idle);
        QVERIFY(session.beginPublish(123, &error));
        QVERIFY(!session.beginPublish(123, &error));
        QVERIFY(!session.authorize(123, &error));
        session.rollbackPublish();
        QCOMPARE(session.state(), TrainingSession::State::Idle);

        QVERIFY(session.beginPublish(123, &error));
        ActiveTraining active;
        active.trainId = 123;
        QVERIFY(session.commitPublish(active, &error));
        QVERIFY(session.authorize(123, &error));
        QVERIFY(!session.authorize(124, &error));
        QVERIFY(!session.beginPublish(123, &error));
        QVERIFY(session.completeEnd(123, &error));
        QCOMPARE(session.state(), TrainingSession::State::Idle);
    }

    void commitMustMatchPendingTrain()
    {
        TrainingSession session;
        QString error;
        QVERIFY(session.beginPublish(123, &error));
        ActiveTraining wrong;
        wrong.trainId = 124;
        QVERIFY(!session.commitPublish(wrong, &error));
        QCOMPARE(session.state(), TrainingSession::State::Publishing);
        session.rollbackPublish();
    }
};

QTEST_APPLESS_MAIN(TrainingSessionTest)
#include "test_training_session.moc"
