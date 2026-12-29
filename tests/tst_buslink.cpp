#include "core/buslink.h"
#include "fakebus.h"

#include <QSignalSpy>
#include <QtTest>

using namespace civ;
using Status = SendResult::Status;
using Type = BusEvent::Type;

class TestBusLink : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_bus = std::make_unique<FakeBus>(19200, m_clock);
        m_link = std::make_unique<BusLink>(m_bus.get(), 19200, m_clock);
        m_events.clear();
        m_results.clear();
        connect(m_link.get(), &BusLink::events, this, [this](const BusEvents &e) { m_events += e; });
        connect(m_link.get(), &BusLink::sent, this, [this](const SendResult &r) { m_results += r; });
    }

    void completeEcho()
    {
        QVERIFY(m_link->sendSelfTestPattern("\x55\x2A\x00\x10"));
        QVERIFY(!m_link->sendSelfTestPattern("\x55"));
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::EchoOk);
        QCOMPARE(m_results[0].attempts, 1);
        QCOMPARE(count(Type::SentSelfTest), 1);
        QCOMPARE(m_events.size(), 1); // own echo is not reported as garbage
    }

    void foreignFrameRightAfterEcho()
    {
        const QByteArray frame = QByteArray::fromHex("FEFEE198FBFD");
        m_bus->echo = [=](const QByteArray &b) { return b + frame; };
        m_link->sendSelfTestPattern("\x55\x2A");
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::EchoOk);
        QCOMPARE(count(Type::Frame), 1);
    }

    void collisionJamsAndRetries()
    {
        int call = 0;
        m_bus->echo = [&](const QByteArray &b) {
            return ++call == 1 ? QByteArray("\x55\x00", 2) : b;
        };
        m_link->sendSelfTestPattern("\x55\x2A\x11");
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::EchoOk);
        QCOMPARE(m_results[0].attempts, 2);
        QCOMPARE(m_bus->writes, (QVector<QByteArray> { "\x55\x2A\x11", QByteArray(5, '\xFC'),
                                                       "\x55\x2A\x11" }));
        QCOMPARE(m_bus->discards, 1);
        QCOMPARE(count(Type::Collision), 1);
        QCOMPARE(count(Type::SentJammer), 1);
        QCOMPARE(count(Type::Jammer), 0); // own FC is not counted as foreign
        // Back-off of at least 10 ms after the end of the jammer.
        QVERIFY(m_bus->writeTimes[2] - m_bus->writeTimes[1] > 10 * 1000000);
    }

    void ownJammerIsRecognisedBehindOtherBytes()
    {
        int call = 0;
        m_bus->echo = [&](const QByteArray &b) {
            ++call;
            return call == 1 ? QByteArray(b.size(), '\0') : call == 2 ? "\x11\x22" + b : b;
        };
        m_link->sendSelfTestPattern("\x55\x2A");
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::EchoOk);
        QCOMPARE(count(Type::Jammer), 0);
        QCOMPARE(count(Type::SentJammer), 1);
    }

    void givesUpAfterThreeRetries()
    {
        m_bus->echo = [](const QByteArray &b) {
            return b.at(0) == '\xFC' ? b : QByteArray(b.size(), '\0');
        };
        m_link->sendSelfTestPattern("\x55\x2A");
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::Collision);
        QCOMPARE(m_results[0].attempts, 4);
        QCOMPARE(count(Type::Collision), 4);
        QCOMPARE(count(Type::SentJammer), 4);
    }

    void incompleteEchoIsACollision()
    {
        int call = 0;
        m_bus->echo = [&](const QByteArray &b) { return ++call == 1 ? b.left(1) : b; };
        m_link->sendSelfTestPattern("\x55\x2A");
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].attempts, 2);
        QCOMPARE(count(Type::Collision), 1);
    }

    void withoutEchoNothingIsJammed()
    {
        m_bus->echo = [](const QByteArray &) { return QByteArray(); };
        m_link->sendSelfTestPattern("\x55\x2A");
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::NoEcho);
        QCOMPARE(m_bus->writes.size(), 1);
    }

    void waitsForIdleBus()
    {
        m_bus->inject(QByteArray::fromHex("FEFEE198FBFD"));
        const qint64 end = m_clock.nowNs();
        m_link->sendSelfTestPattern("\x55");
        QTRY_COMPARE(m_results.size(), 1);
        QVERIFY(m_bus->writeTimes[0] - end >= BusLink::kIdleNs - 100000);
    }

    void neverSendsForbiddenBytes()
    {
        m_link->sendSelfTestPattern(QByteArray::fromHex("FEFE98E01C0001FD"));
        QTRY_COMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::Failed);
        QVERIFY(m_bus->writes.isEmpty());
    }

    void resetEndsTransmission()
    {
        m_bus->inject(QByteArray::fromHex("FEFEE198"));
        m_link->sendSelfTestPattern("\x55");
        m_link->reset();
        QCOMPARE(m_results.size(), 1);
        QCOMPARE(m_results[0].status, Status::Failed);
        QCOMPARE(count(Type::Discarded), 1);
    }

private:
    int count(Type type) const
    {
        return int(std::count_if(m_events.begin(), m_events.end(),
                                 [=](const BusEvent &e) { return e.type == type; }));
    }

    SteadyClock m_clock;
    std::unique_ptr<FakeBus> m_bus;
    std::unique_ptr<BusLink> m_link;
    BusEvents m_events;
    QVector<SendResult> m_results;
};

QTEST_GUILESS_MAIN(TestBusLink)
#include "tst_buslink.moc"
