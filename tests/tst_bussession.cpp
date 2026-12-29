#include "core/bussession.h"
#include "core/recording.h"
#include "pty.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <atomic>
#include <thread>

using namespace civ;

class TestBusSession : public QObject
{
    Q_OBJECT

private slots:
    // Complete path: port, parser, counters, recorder in separate threads.
    void recordsWithoutLoss()
    {
        QTemporaryDir dir;
        Pty pty;
        QThread ioThread;
        QThread recorderThread;
        auto *session = new BusSession(m_clock);
        auto *recorder = new Recorder;
        session->moveToThread(&ioThread);
        recorder->moveToThread(&recorderThread);
        connect(&ioThread, &QThread::finished, session, &QObject::deleteLater);
        connect(&recorderThread, &QThread::finished, recorder, &QObject::deleteLater);
        connect(session, &BusSession::events, recorder, &Recorder::append);
        ioThread.start();
        recorderThread.start();
        const auto cleanUp = qScopeGuard([&] {
            ioThread.quit();
            recorderThread.quit();
            ioThread.wait();
            recorderThread.wait();
        });

        QSignalSpy state(session, &BusSession::stateChanged);
        QSignalSpy counters(session, &BusSession::countersChanged);
        QSignalSpy stopped(recorder, &Recorder::stopped);
        QMetaObject::invokeMethod(session, [&] { session->open(portInfoFor(pty.path()), 115200); });
        QTRY_COMPARE(state.count(), 1);

        RecordingInfo info;
        // The pseudo terminal is faster than 115200 Bd, so frames are dated back further than
        // on a real line. Frames that began before the recording would not be part of it.
        info.startNs = m_clock.nowNs() - 5000000000;
        info.startedUtc = QDateTime::currentDateTimeUtc();
        const QString path = dir.filePath("run.civrec");
        QMetaObject::invokeMethod(recorder, [=] { recorder->start(info, path); });

        constexpr quint64 frames = 3000;
        const QByteArray frame = QByteArray::fromHex("FEFEE19815020120FD");
        for (quint64 i = 0; i < frames; ++i)
            QVERIFY(pty.write(frame));
        const auto received = [&] {
            return counters.isEmpty() ? 0 : counters.last()[0].value<Counters>().frames;
        };
        QTRY_COMPARE(received(), frames);
        QMetaObject::invokeMethod(recorder, [&] { recorder->stop("end", m_clock.nowNs()); });
        QTRY_COMPARE(stopped.count(), 1);

        Recording recording;
        QString error;
        QVERIFY2(readRecording(path, &recording, &error), qPrintable(error));
        QCOMPARE(recording.counters.frames, frames);
        QCOMPARE(recording.counters, counters.last()[0].value<Counters>());

    }

    void reconnects()
    {
        QTemporaryDir dir;
        const QString link = dir.filePath("adapter");
        auto pty = std::make_unique<Pty>();
        QVERIFY(QFile::link(pty->path(), link));

        BusSession session(m_clock);
        QVector<BusEvent::Type> types;
        connect(&session, &BusSession::events, this, [&](const BusEvents &events) {
            for (const BusEvent &event : events)
                types.append(event.type);
        });
        QSignalSpy state(&session, &BusSession::stateChanged);
        session.open(portInfoFor(link), 19200);
        QCOMPARE(state.count(), 1);

        pty->write(QByteArray::fromHex("FEFEE198")); // frame cut off by the interruption
        QTest::qWait(20);
        pty.reset();
        QTRY_COMPARE(state.count(), 2);
        QCOMPARE(state[1][0].value<BusSession::State>(), BusSession::State::Reconnecting);
        QFile::remove(link);
        pty = std::make_unique<Pty>();
        QVERIFY(QFile::link(pty->path(), link));
        QTRY_COMPARE(state.count(), 3);
        QCOMPARE(state[2][0].value<BusSession::State>(), BusSession::State::Connected);
        pty->write(QByteArray::fromHex("FEFEE198FBFD"));
        QTRY_COMPARE(types, (QVector<BusEvent::Type> {
                                BusEvent::Type::Discarded, BusEvent::Type::ConnectionLost,
                                BusEvent::Type::ConnectionRestored, BusEvent::Type::Frame }));
    }

    void selfTestOverPseudoTerminal()
    {
        // Echo with the timing of a 19200 Bd bus, 1 ms USB grid.
        Pty pty;
        std::atomic_bool run = true;
        std::thread adapter([&] {
            const qint64 byteNs = byteDurationNs(19200);
            while (run) {
                const QByteArray data = pty.read();
                if (data.isEmpty()) {
                    std::this_thread::sleep_for(std::chrono::microseconds(50));
                    continue;
                }
                qint64 due = m_clock.nowNs() + data.size() * byteNs + 200000;
                due = (due / 1000000 + 1) * 1000000;
                while (m_clock.nowNs() < due) { }
                pty.write(data);
            }
        });
        BusSession session(m_clock);
        session.open(portInfoFor(pty.path()), 19200);
        SelfTestResult result;
        QEventLoop loop;
        connect(&session, &BusSession::selfTestFinished, &loop, [&](const SelfTestResult &r) {
            result = r;
            loop.quit();
        });
        QTimer::singleShot(20000, &loop, &QEventLoop::quit);
        session.startSelfTest();
        loop.exec();
        run = false;
        adapter.join();
        QCOMPARE(result.status, SelfTestResult::Status::Ok);
        QCOMPARE(result.gridMs, 1.0);
        QVERIFY2(result.expandedMs > 0.5 && result.expandedMs < 2.0,
                 qPrintable(QString::number(result.expandedMs)));
    }

    void reportsOpenError()
    {
        BusSession session(m_clock);
        QSignalSpy failed(&session, &BusSession::openFailed);
        session.open(portInfoFor("/dev/does-not-exist"), 19200);
        QCOMPARE(failed.count(), 1);
    }

private:
    SteadyClock m_clock;
};

QTEST_GUILESS_MAIN(TestBusSession)
#include "tst_bussession.moc"
