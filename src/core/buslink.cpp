#include "core/buslink.h"

#include <QRandomGenerator>

namespace civ {

BusLink::BusLink(Transport *transport, qint32 baudRate, const Clock &clock, QObject *parent)
    : QObject(parent)
    , m_transport(transport)
    , m_baudRate(baudRate)
    , m_byteNs(byteDurationNs(baudRate))
    , m_clock(clock)
    , m_parser(baudRate)
    , m_timer(this)
    , m_gapTimer(this)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &BusLink::onTimer);
    connect(&m_gapTimer, &QTimer::timeout, this, &BusLink::onGapTimer);
    m_gapTimer.start(50);
    connect(m_transport, &Transport::received, this, &BusLink::onReceived);
}

bool BusLink::sendSelfTestPattern(const QByteArray &pattern)
{
    if (m_state != State::Idle)
        return false;
    m_pattern = pattern;
    m_result = {};
    waitForIdleBus(State::WaitToSend);
    return true;
}

void BusLink::reset()
{
    BusEvents out;
    m_parser.flush(out);
    publish(out);
    if (m_state != State::Idle)
        finish(SendResult::Status::Failed);
}

int BusLink::durationMs(int bytes) const
{
    return int(bytes * m_byteNs / 1000000) + 1;
}

void BusLink::waitForIdleBus(State state)
{
    m_state = state;
    m_waitStartNs = m_clock.nowNs();
    m_timer.start(0);
}

void BusLink::onTimer()
{
    const qint64 nowNs = m_clock.nowNs();
    switch (m_state) {
    case State::Idle:
        break;
    case State::WaitToSend:
    case State::WaitToJam: {
        const qint64 remainingNs = kIdleNs - (nowNs - m_lastActivityNs);
        if (nowNs - m_waitStartNs > kBusBusyTimeoutMs * 1000000LL)
            finish(SendResult::Status::BusBusy);
        else if (remainingNs > 0)
            m_timer.start(int(remainingNs / 1000000) + 1);
        else if (m_state == State::WaitToSend)
            transmit();
        else
            transmitJammer();
        break;
    }
    case State::Echo:
        if (m_echoCount == 0) {
            finish(SendResult::Status::NoEcho);
        } else {
            // Echo incomplete: bytes were destroyed on the bus.
            BusEvents out;
            handleCollision({}, nowNs, out);
            publish(out);
        }
        break;
    case State::JammerEcho:
        retryOrGiveUp();
        break;
    case State::Backoff:
        waitForIdleBus(State::WaitToSend);
        break;
    }
}

void BusLink::transmit()
{
    m_state = State::Echo;
    m_echoCount = 0;
    ++m_result.attempts;
    m_result.writeNs = m_clock.nowNs();
    m_timer.start(durationMs(m_pattern.size()) + kEchoTimeoutMs);
    if (!m_transport->send(TxKind::SelfTest, m_pattern))
        finish(SendResult::Status::Failed);
}

void BusLink::transmitJammer()
{
    m_state = State::JammerEcho;
    m_echoCount = 0;
    m_timer.start(durationMs(kJammerLength) + 50);
    const QByteArray jammer(kJammerLength, static_cast<char>(kJammer));
    BusEvent event;
    event.type = BusEvent::Type::SentJammer;
    event.startNs = m_clock.nowNs();
    event.endNs = event.startNs + kJammerLength * m_byteNs;
    event.data = jammer;
    if (!m_transport->send(TxKind::Jammer, jammer)) {
        finish(SendResult::Status::Failed);
        return;
    }
    publish({ event });
}

void BusLink::onReceived(const QByteArray &data, qint64 arrivalNs)
{
    m_lastActivityNs = arrivalNs;
    BusEvents out;
    int used = 0;

    if (m_state == State::Echo) {
        while (used < data.size() && m_echoCount < m_pattern.size()
               && data.at(used) == m_pattern.at(m_echoCount)) {
            ++used;
            ++m_echoCount;
        }
        if (m_echoCount == m_pattern.size()) {
            m_result.echoEndNs = arrivalNs - (data.size() - used) * m_byteNs;
            BusEvent event;
            event.type = BusEvent::Type::SentSelfTest;
            event.startNs = m_result.writeNs;
            event.endNs = m_result.echoEndNs;
            event.data = m_pattern;
            out.append(event);
            if (used < data.size())
                m_parser.feed(data.mid(used), arrivalNs, out);
            publish(out);
            finish(SendResult::Status::EchoOk);
            return;
        }
        if (used < data.size()) {
            handleCollision(data.mid(used), arrivalNs, out);
            publish(out);
        }
        return;
    }

    // The echo of our own FC may follow other bytes that were still on their way.
    QByteArray others = data;
    if (m_state == State::JammerEcho) {
        for (int position = 0; m_echoCount < kJammerLength
             && (position = int(others.indexOf(static_cast<char>(kJammer)))) >= 0;) {
            others.remove(position, 1);
            ++m_echoCount;
        }
    }
    if (!others.isEmpty())
        m_parser.feed(others, arrivalNs, out);
    publish(out);
}

void BusLink::handleCollision(const QByteArray &received, qint64 arrivalNs, BusEvents &out)
{
    m_timer.stop();
    m_transport->discardOutput();
    // Bytes already handed to the adapter can no longer be recalled; the bus counts as busy
    // until they are out.
    m_lastActivityNs = qMax(m_lastActivityNs, m_result.writeNs + m_pattern.size() * m_byteNs);
    BusEvent event;
    event.type = BusEvent::Type::Collision;
    event.startNs = m_result.writeNs;
    event.endNs = arrivalNs;
    event.data = m_pattern.left(m_echoCount) + received;
    out.append(event);
    // The other participant's bytes may belong to a frame that is still readable.
    if (!received.isEmpty())
        m_parser.feed(received, arrivalNs, out);
    waitForIdleBus(State::WaitToJam);
}

void BusLink::retryOrGiveUp()
{
    if (m_result.attempts > kMaxRetries) {
        finish(SendResult::Status::Collision);
        return;
    }
    m_state = State::Backoff;
    m_timer.start(10 + QRandomGenerator::global()->bounded(31)); // 10 to 40 ms
}

void BusLink::finish(SendResult::Status status)
{
    m_timer.stop();
    m_state = State::Idle;
    m_result.status = status;
    emit sent(m_result);
}

void BusLink::onGapTimer()
{
    BusEvents out;
    m_parser.checkGap(m_clock.nowNs(), out);
    publish(out);
}

void BusLink::publish(const BusEvents &out)
{
    if (!out.isEmpty())
        emit events(out);
}

} // namespace civ
