#include "core/counters.h"
#include "core/frameparser.h"

#include <QRandomGenerator>
#include <QtTest>

using namespace civ;
using Type = BusEvent::Type;
using Reason = DiscardReason;

class TestFrameParser : public QObject
{
    Q_OBJECT

private slots:
    void recognises_data()
    {
        QTest::addColumn<QByteArray>("input");
        QTest::addColumn<QString>("expected");
        const auto row = [](const char *name, const char *hex, const char *expected) {
            QTest::newRow(name) << QByteArray::fromHex(hex) << QString(expected);
        };
        row("frame", "FEFE98E003FD", "F");
        row("two frames", "FEFE98E003FDFEFEE098FBFD", "F F");
        row("long preamble", "FEFEFEFEFEFE98E01801FD", "F");
        row("missing end", "FEFE98E003FEFEE098FBFD", "1 F");
        row("too short", "FEFE98E0FD", "2");
        row("empty", "FEFEFD", "2");
        row("single preamble", "FE98E003FD", "4");
        row("garbage before frame", "0102FEFE98E003FD", "6 F");
        row("jammed frame", "FEFE98E003FCFCFCFCFCFEFE98E003FD", "5 J F");
        row("jammer only", "FCFCFCFCFC", "J");
        row("lonely end", "FD", "6");
        row("cut off", "FEFE98E003", "1");
    }

    void recognises()
    {
        QFETCH(QByteArray, input);
        QFETCH(QString, expected);
        // Result must not depend on how the adapter splits the data.
        for (int chunk : { 1, 2, 3, 64 }) {
            const BusEvents events = parse(input, chunk);
            QCOMPARE(describe(events), expected);
            QByteArray all;
            for (const BusEvent &event : events)
                all += event.data;
            QCOMPARE(all, input);
        }
    }

    void tooLongFrameIsDiscarded()
    {
        const auto events = parse(QByteArray::fromHex("FEFE98E0") + QByteArray(2000, '\x11'), 64);
        QCOMPARE(events.first().reason, Reason::TooLong);
    }

    void randomBytesAreNeverLost()
    {
        QRandomGenerator random(1);
        const QByteArray set = QByteArray::fromHex("FEFEFEFDFC98E00003FB");
        for (int run = 0; run < 300; ++run) {
            QByteArray input;
            for (int i = 0; i < 200; ++i)
                input.append(set.at(int(random.bounded(quint32(set.size())))));
            QByteArray all;
            qint64 last = 0;
            for (const BusEvent &event : parse(input, 1 + int(random.bounded(20u)))) {
                QVERIFY(event.startNs >= last && event.endNs >= event.startNs);
                last = event.endNs;
                all += event.data;
            }
            QCOMPARE(all, input);
        }
    }

    void timesAreDatedBack()
    {
        FrameParser parser(19200);
        BusEvents events;
        parser.feed(QByteArray::fromHex("FEFE98E003FD"), 1000000000, events);
        QCOMPARE(events.size(), 1);
        QCOMPARE(events[0].endNs, 1000000000);
        QCOMPARE(events[0].startNs, 1000000000 - 6 * byteDurationNs(19200));
    }

    void fieldsOfAFrame()
    {
        const BusEvent frame = parse(QByteArray::fromHex("FEFEE0981502 0120FD"), 64).first();
        QCOMPARE(frame.to(), quint8(0xE0));
        QCOMPARE(frame.from(), quint8(0x98));
        QCOMPARE(frame.payload(), QByteArray::fromHex("15020120"));
    }

    void countersCoverEveryEvent()
    {
        Counters counters;
        const auto events = parse(QByteArray::fromHex("FEFE0098000040071400FD" // broadcast
                                                      "FEFEE1981502 0120FD"    // foreign
                                                      "FEFEE098FBFD"           // to us
                                                      "FEFE98E003FD"           // our address
                                                      "FEFE98E003"             // missing end
                                                      "FEFE98E0FD"),           // too short
                                  7);
        for (const BusEvent &event : events)
            counters.add(event, 0xE0);
        QCOMPARE(counters.events, quint64(6));
        QCOMPARE(counters.frames, quint64(4));
        QCOMPARE(counters.broadcasts, quint64(1));
        QCOMPARE(counters.foreign, quint64(1));
        QCOMPARE(counters.unrequested, quint64(1));
        QCOMPARE(counters.addressConflicts, quint64(1));
        QCOMPARE(counters.discarded(), quint64(2));
    }

private:
    static BusEvents parse(const QByteArray &input, int chunk)
    {
        FrameParser parser(19200);
        BusEvents events;
        qint64 ns = 1000000000;
        for (int i = 0; i < input.size(); i += chunk) {
            const QByteArray part = input.mid(i, chunk);
            ns += part.size() * byteDurationNs(19200);
            parser.feed(part, ns, events);
        }
        parser.checkGap(ns + FrameParser::kGapNs + 1, events);
        return events;
    }

    static QString describe(const BusEvents &events)
    {
        QStringList list;
        for (const BusEvent &event : events) {
            if (event.type == Type::Frame)
                list << "F";
            else if (event.type == Type::Jammer)
                list << "J";
            else
                list << QString::number(int(event.reason));
        }
        return list.join(' ');
    }
};

QTEST_APPLESS_MAIN(TestFrameParser)
#include "tst_frameparser.moc"
