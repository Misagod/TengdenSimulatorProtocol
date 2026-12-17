#include <QJsonDocument>
#include <QtTest>
#include <agent_protocol/frame_codec.hpp>
#include <agent_protocol/message_codec.hpp>

using namespace TengdenSimulator::AgentProtocol;

class AgentProtocolTest final : public QObject
{
    Q_OBJECT
private slots:
    void fragmentedAndCoalescedFrames()
    {
        const auto first = frame(QByteArrayLiteral("{\"one\":1}"));
        const auto second = frame(QByteArrayLiteral("{\"two\":2}"));
        FrameDecoder decoder;
        QString error;
        QVERIFY(decoder.append(first.left(3), &error).isEmpty());
        QCOMPARE(decoder.append(first.mid(3) + second, &error),
                 QList<QByteArray>({QByteArrayLiteral("{\"one\":1}"),
                                    QByteArrayLiteral("{\"two\":2}")}));
        QVERIFY(error.isEmpty());
    }

    void rejectsBadMagicAndOversize()
    {
        FrameDecoder decoder(8);
        QString error;
        QVERIFY(decoder.append(QByteArrayLiteral("BAD!\0\0\0\1x"), &error)
                    .isEmpty());
        QVERIFY(decoder.failed());
        decoder.reset();
        QByteArray oversized("TLA1", 4);
        oversized.append(QByteArray::fromHex("00000009"));
        QVERIFY(decoder.append(oversized, &error).isEmpty());
        QVERIFY(decoder.failed());
    }

    void messageRoundTripAndValidation()
    {
        auto original = makeMessage(QStringLiteral("launch.prepare"),
                                    QJsonObject{{"hostId", 1}});
        original.sessionId = QStringLiteral("session");
        original.expiresAtUtc = QDateTime::currentDateTimeUtc().addSecs(3);
        Message decoded;
        QString error;
        QVERIFY2(decodeMessage(encodeMessage(original), &decoded, &error),
                 qPrintable(error));
        QCOMPARE(decoded.messageId, original.messageId);
        QCOMPARE(decoded.type, original.type);
        QCOMPARE(decoded.body.value("hostId").toInt(), 1);

        auto object = QJsonDocument::fromJson(encodeMessage(original)).object();
        object.insert("version", 1);
        QVERIFY(
            !decodeMessage(QJsonDocument(object).toJson(QJsonDocument::Compact),
                           &decoded,
                           &error));
    }
};

QTEST_GUILESS_MAIN(AgentProtocolTest)
#include "test_agent_protocol.moc"
