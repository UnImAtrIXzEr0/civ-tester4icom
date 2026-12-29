#include "core/recording.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace civ;
using Type = BusEvent::Type;

class TestRecording : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_path = m_dir->filePath("run.civrec");
    }

    void checksum()
    {
        QCOMPARE(crc32("123456789"), 0xCBF43926u);
    }

    void countersMatchTheFile()
    {
        Recorder recorder;
        QSignalSpy stopped(&recorder, &Recorder::stopped);
        recorder.start(info(), m_path);
        QVERIFY(QFile::exists(m_path + ".part"));
        Counters expected;
        // More than any display buffer holds; the beginning must still be there.
        constexpr int count = 50000;
        for (int i = 0; i < count; ++i) {
            const BusEvent event = sample(i);
            expected.add(event, 0xE0);
            recorder.append({ event });
        }
        recorder.stop("Stopped by user", m_startNs + count * 1000LL);

        QCOMPARE(stopped.count(), 1);
        QVERIFY(!QFile::exists(m_path + ".part"));
        const Recording r = read(m_path);
        QVERIFY(r.complete && !r.damaged);
        QCOMPARE(r.events.size(), count);
        QCOMPARE(r.counters, expected);
        QCOMPARE(r.endCounters, expected.toJson());
        QCOMPARE(stopped[0][2].value<Counters>(), expected);
        QCOMPARE(r.info.port, QString("ttyACM0"));
        QCOMPARE(r.info.startedUtc, info().startedUtc);
        for (int i : { 0, 1, 2, 3, count - 1 }) {
            const BusEvent want = sample(i);
            QCOMPARE(r.events[i].type, want.type);
            QCOMPARE(r.events[i].startNs, want.startNs - m_startNs);
            QCOMPARE(r.events[i].endNs, want.endNs - m_startNs);
            QCOMPARE(r.events[i].data, want.data);
            QCOMPARE(r.events[i].reason, want.reason);
            QCOMPARE(r.events[i].text, want.text);
        }
    }

    void writesAtLeastOncePerSecond()
    {
        Recorder recorder;
        recorder.start(info(), m_path);
        recorder.append({ sample(0) });
        QTest::qWait(1000);
        QCOMPARE(read(m_path + ".part").events.size(), 1);
    }

    void savesAfterCrash()
    {
        const QByteArray content = completeFile();
        // Cut off at any point, optionally followed by zeros as after a power failure.
        for (qsizetype length = content.size() - 1; length > 400; length -= 9973) {
            for (int zeros : { 0, 4096 }) {
                QFile part(m_path + ".part");
                QVERIFY(part.open(QIODevice::WriteOnly));
                part.write(content.left(length) + QByteArray(zeros, '\0'));
                part.close();
                QCOMPARE(findIncompleteRecordings(m_dir->path()).size(), 1);
                const Recording before = read(part.fileName());
                QString error;
                const QString saved = recoverRecording(part.fileName(), &error);
                QVERIFY2(!saved.isEmpty(), qPrintable(error));
                const Recording r = read(saved);
                QVERIFY(r.complete && !r.damaged);
                QCOMPARE(r.events.size(), before.events.size());
                QCOMPARE(r.endCounters, r.counters.toJson());
                QVERIFY(!part.exists());
                QVERIFY(QFile::remove(saved));
            }
        }
    }

    void detectsChangedData()
    {
        QByteArray content = completeFile();
        content[content.size() / 2] = content[content.size() / 2] == '1' ? '2' : '1';
        QFile file(m_path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        file.close();
        const Recording r = read(m_path);
        QVERIFY(r.damaged && !r.complete);
    }

    void runningRecordingIsNotOffered()
    {
        Recorder recorder;
        recorder.start(info(), m_path);
        QVERIFY(findIncompleteRecordings(m_dir->path()).isEmpty());
    }

    void storageSpace()
    {
        Recorder recorder;
        qint64 available = 5000000000;
        recorder.freeBytes = [&](const QString &) { return available; };
        QSignalSpy warning(&recorder, &Recorder::warning);
        QSignalSpy stopped(&recorder, &Recorder::stopped);
        recorder.start(info(), m_path);
        recorder.append({ sample(0) });
        available = 900000000;
        QTRY_COMPARE(warning.count(), 1);
        QCOMPARE(stopped.count(), 0);
        recorder.append({ sample(1) });
        available = 100000000;
        QTRY_COMPARE(stopped.count(), 1);
        QCOMPARE(warning.count(), 1);
        const Recording r = read(m_path);
        QVERIFY(r.complete);
        QCOMPARE(r.events.size(), 2);
        QCOMPARE(r.endReason, QString("Recording ended: storage space exhausted"));

        QSignalSpy failed(&recorder, &Recorder::failed);
        recorder.start(info(), m_dir->filePath("second.civrec"));
        QCOMPARE(failed.count(), 1);
    }

    void neverOverwrites()
    {
        completeFile();
        Recorder recorder;
        QSignalSpy failed(&recorder, &Recorder::failed);
        recorder.start(info(), m_path);
        QCOMPARE(failed.count(), 1);
        QVERIFY(read(m_path).complete);
    }

    void rejectsOtherFiles()
    {
        QFile file(m_path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("something else\n");
        file.close();
        Recording r;
        QString error;
        QVERIFY(!readRecording(m_path, &r, &error));
        QVERIFY(!error.isEmpty());
    }

private:
    RecordingInfo info() const
    {
        RecordingInfo i;
        i.port = "ttyACM0";
        i.startedUtc = QDateTime(QDate(2026, 12, 29), QTime(10, 0, 0, 123), Qt::UTC);
        i.startNs = m_startNs;
        return i;
    }

    BusEvent sample(int i) const
    {
        BusEvent e;
        e.startNs = m_startNs + i * 1000LL;
        e.endNs = e.startNs + 500;
        switch (i % 4) {
        case 0: e.data = QByteArray::fromHex("FEFE0098000040071400FD"); break;
        case 1: e.data = QByteArray::fromHex("FEFEE19815020120FD"); break;
        case 2:
            e.type = Type::Discarded;
            e.reason = DiscardReason::MissingEnd;
            e.data = QByteArray::fromHex("FEFEE198");
            break;
        case 3:
            e.type = Type::Note;
            e.text = QString::fromUtf8("Täb\t, line\nbreak \\ and \\t");
            break;
        }
        return e;
    }

    QByteArray completeFile()
    {
        Recorder recorder;
        recorder.start(info(), m_path);
        for (int i = 0; i < 6000; ++i)
            recorder.append({ sample(i) });
        recorder.stop("end", m_startNs + 6000000);
        QFile file(m_path);
        file.open(QIODevice::ReadOnly);
        const QByteArray content = file.readAll();
        file.close();
        return content;
    }

    static Recording read(const QString &path)
    {
        Recording r;
        QString error;
        if (!readRecording(path, &r, &error))
            qWarning() << path << error;
        return r;
    }

    static constexpr qint64 m_startNs = 123456789000LL;
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
};

QTEST_GUILESS_MAIN(TestRecording)
#include "tst_recording.moc"
