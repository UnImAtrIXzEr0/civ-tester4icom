#include "core/selftest.h"
#include "core/transmitgate.h"
#include "core/uncertainty.h"
#include "fakebus.h"

#include <QRandomGenerator>
#include <QtTest>

#include <cmath>

using namespace civ;
using Status = SelfTestResult::Status;

class TestSelfTest : public QObject
{
    Q_OBJECT

private slots:
    void patternContainsNoControlBytes()
    {
        QByteArray previous;
        for (int probe = 0; probe < 1000; ++probe) {
            const QByteArray pattern = selfTestPattern(probe, SelfTest::kLongProbe);
            QVERIFY(transmitAllowed(TxKind::SelfTest, pattern));
            QVERIFY(pattern != previous);
            previous = pattern;
        }
    }

    void evaluatesLatencyAndJitter()
    {
        // Latency 2 ms plus uniformly distributed 0 to 0.4 ms, no grid.
        QRandomGenerator random(7);
        const auto r = evaluateSelfTest(
            samples(random, [&](double) { return 2.0 + random.generateDouble() * 0.4; }), 19200);
        QCOMPARE(r.status, Status::Ok);
        QVERIFY(std::abs(r.fixedLatencyMs - 2.0) < 0.05);
        QVERIFY(std::abs(r.jitterMs - 0.4 / std::sqrt(12)) < 0.03);
        QCOMPARE(r.gridMs, 0.0);
        QVERIFY(std::abs(r.expandedMs - 2 * r.jitterMs) < 1e-9);
    }

    void detectsGrid_data()
    {
        QTest::addColumn<double>("grid");
        QTest::newRow("USB frame") << 1.0;
        QTest::newRow("FTDI factory setting") << 16.0;
        QTest::newRow("2 ms") << 2.0;
    }

    void detectsGrid()
    {
        QFETCH(double, grid);
        int detected = 0;
        for (quint32 seed = 1; seed <= 50; ++seed) {
            QRandomGenerator random(seed);
            // The echo becomes visible at the next point of the grid; clock drift 100 ppm.
            const auto r = evaluateSelfTest(samples(random, [&](double end) {
                const double g = grid * 1.0001;
                return std::ceil((end + 0.3) / g) * g - end + random.generateDouble() * 0.05;
            }), 19200);
            QCOMPARE(r.status, Status::Ok);
            detected += r.gridMs == grid;
            const double u = 2 * std::sqrt(r.jitterMs * r.jitterMs + r.gridMs * r.gridMs / 12);
            QVERIFY(std::abs(r.expandedMs - u) < 1e-9);
        }
        QCOMPARE(detected, 50);
    }

    void knownLatencyTimerCounts()
    {
        QRandomGenerator random(3);
        const auto r = evaluateSelfTest(samples(random, [](double) { return 1.0; }), 19200, 16);
        QCOMPARE(r.gridMs, 16.0);
    }

    void detectsWrongBaudRate()
    {
        QRandomGenerator random(5);
        const auto measure = [&](qint32 wire, qint32 selected) {
            return evaluateSelfTest(
                samples(random, [&](double) { return 1.5 + random.generateDouble(); }, wire),
                selected);
        };
        QCOMPARE(measure(19200, 19200).status, Status::Ok);
        QCOMPARE(measure(9600, 9600).status, Status::Ok);
        QCOMPARE(measure(115200, 115200).status, Status::Ok);
        QCOMPARE(measure(19200, 9600).status, Status::ByteTimeMismatch);
        const auto r = measure(19200, 115200);
        QCOMPARE(r.status, Status::ByteTimeMismatch);
        QVERIFY(std::abs(10 / r.measuredByteTimeMs - 19.2) < 2.5);
    }

    void measuresOnSimulatedBus()
    {
        FakeBus bus(19200, m_clock);
        bus.latencyUs = [] { return 2000 + int(QRandomGenerator::global()->bounded(300)); };
        const auto r = run(bus, 19200);
        QCOMPARE(r.status, Status::Ok);
        QCOMPARE(r.samples, SelfTest::kProbes);
        QVERIFY2(r.fixedLatencyMs > 1.9 && r.fixedLatencyMs < 2.5,
                 qPrintable(QString::number(r.fixedLatencyMs)));
        for (const QByteArray &bytes : std::as_const(bus.writes))
            QVERIFY(transmitAllowed(TxKind::SelfTest, bytes));
        const auto copy = SelfTestResult::fromJson(r.toJson());
        QCOMPARE(copy.toJson(), r.toJson());
    }

    void reportsMissingEcho()
    {
        FakeBus bus(19200, m_clock);
        bus.echo = [](const QByteArray &) { return QByteArray(); };
        QCOMPARE(run(bus, 19200).status, Status::NoEcho);
        QCOMPARE(bus.writes.size(), 3);
    }

    void decisionRule()
    {
        QCOMPARE(decide(9, 1, {}, 10), Conformity::Met); // equality counts as met
        QCOMPARE(decide(9.5, 1, {}, 10), Conformity::Undecidable);
        QCOMPARE(decide(11, 1, {}, 10), Conformity::Undecidable);
        QCOMPARE(decide(11.1, 1, {}, 10), Conformity::NotMet);
        QCOMPARE(decide(6, 1, 5, {}), Conformity::Met);
        QCOMPARE(decide(3.9, 1, 5, {}), Conformity::NotMet);
        QCOMPARE(decide(6, 1, 5, 10), Conformity::Met);
        QCOMPARE(decide(7, 3, 5, 10), Conformity::Undecidable);
    }

    void formatting()
    {
        QLocale::setDefault(QLocale::c());
        QCOMPARE(formatTimeValue(12.44, 1.01), QString("12.4 ms ± 1.1 ms (k = 2)"));
        QCOMPARE(formatTimeValue(0.5, 1.0), QString("not resolvable"));
    }

private:
    // latency(end): latency in ms for an echo that ends on the bus at the time end (ms).
    template<typename Latency>
    static QVector<EchoSample> samples(QRandomGenerator &random, Latency latency,
                                       qint32 wireBaud = 19200)
    {
        QVector<EchoSample> list;
        double now = 1000;
        for (int i = 0; i < SelfTest::kProbes; ++i) {
            const int bytes = i % 2 ? SelfTest::kLongProbe : SelfTest::kShortProbe;
            const double end = now + bytes * 10000.0 / wireBaud;
            const double arrival = end + latency(end);
            list.append({ bytes, qint64(now * 1e6), qint64(arrival * 1e6) });
            now = arrival + 6 + random.generateDouble() * 20;
        }
        return list;
    }

    SelfTestResult run(FakeBus &bus, qint32 baud)
    {
        BusLink link(&bus, baud, m_clock);
        SelfTest test(&link, -1);
        SelfTestResult result;
        QEventLoop loop; // QTRY_* would only look for events every 10 ms
        connect(&test, &SelfTest::finished, this, [&](const SelfTestResult &r) {
            result = r;
            loop.quit();
        });
        test.start();
        QTimer::singleShot(20000, &loop, &QEventLoop::quit);
        loop.exec();
        return result;
    }

    SteadyClock m_clock;
};

QTEST_GUILESS_MAIN(TestSelfTest)
#include "tst_selftest.moc"
