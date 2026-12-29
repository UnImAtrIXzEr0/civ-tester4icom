#pragma once

#include "core/clock.h"
#include "core/transport.h"

#include <QTimer>

#include <functional>

// Bus adapter simulated in real time: returns the echo after the transmission time plus latency.
class FakeBus : public civ::Transport
{
public:
    FakeBus(qint32 wireBaud, const civ::Clock &clock)
        : m_byteNs(10 * 1000000000LL / wireBaud)
        , m_clock(clock)
    {
    }

    bool open(QString *) override { return m_open = true; }
    void close() override { m_open = false; }
    bool isOpen() const override { return m_open; }
    void discardOutput() override { ++discards; }

    void inject(const QByteArray &data) { emit received(data, m_clock.nowNs()); }

    std::function<int()> latencyUs = [] { return 1000; };
    std::function<QByteArray(const QByteArray &)> echo = [](const QByteArray &b) { return b; };
    QVector<QByteArray> writes;
    QVector<qint64> writeTimes;
    int discards = 0;

private:
    bool writeBytes(const QByteArray &bytes) override
    {
        const qint64 now = m_clock.nowNs();
        writes.append(bytes);
        writeTimes.append(now);
        const QByteArray reply = echo(bytes);
        if (reply.isEmpty())
            return true;
        const qint64 due = now + bytes.size() * m_byteNs + latencyUs() * 1000LL;
        // Precise to well below the simulated latency: coarse timer, then the exact due time.
        QTimer::singleShot(int((due - now) / 1000000), Qt::PreciseTimer, this, [=] {
            while (m_clock.nowNs() < due) { }
            emit received(reply, m_clock.nowNs());
        });
        return true;
    }

    bool m_open = true;
    qint64 m_byteNs;
    const civ::Clock &m_clock;
};
