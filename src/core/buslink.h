#pragma once

#include "core/clock.h"
#include "core/frameparser.h"
#include "core/transport.h"

#include <QObject>
#include <QTimer>

namespace civ {

struct SendResult
{
    enum class Status {
        EchoOk,
        NoEcho,    // nothing came back: adapter without echo or no bus
        Collision, // echo differed, all retries used up
        BusBusy,   // the bus did not become idle
        Failed,    // not connected, not allowed or write error
    };

    Status status = Status::Failed;
    int attempts = 0;
    qint64 writeNs = 0;    // start of the last attempt
    qint64 echoEndNs = 0;  // arrival of the last echo byte
};

// Bus layer of one port: receives through the frame parser and sends with bus-idle check, echo
// comparison and collision handling (CI-V manual 1-6 and 5-4).
class BusLink : public QObject
{
    Q_OBJECT

public:
    BusLink(Transport *transport, qint32 baudRate, const Clock &clock, QObject *parent = nullptr);

    // Sends the self-test pattern. Returns false if a transmission is still in progress.
    bool sendSelfTestPattern(const QByteArray &pattern);
    bool isSending() const { return m_state != State::Idle; }

    // Ends a transmission and reports pending bytes, e.g. after the connection was lost.
    void reset();

    qint32 baudRate() const { return m_baudRate; }

    static constexpr qint64 kIdleNs = 5 * 1000000LL;
    static constexpr int kMaxRetries = 3;
    static constexpr int kJammerLength = 5;
    static constexpr int kEchoTimeoutMs = 300;     // in addition to the transmission time
    static constexpr int kBusBusyTimeoutMs = 5000;

signals:
    void events(const civ::BusEvents &events);
    void sent(const civ::SendResult &result);

private:
    enum class State { Idle, WaitToSend, Echo, WaitToJam, JammerEcho, Backoff };

    void onReceived(const QByteArray &data, qint64 arrivalNs);
    void onTimer();
    void onGapTimer();
    void waitForIdleBus(State state);
    void transmit();
    void transmitJammer();
    void handleCollision(const QByteArray &received, qint64 arrivalNs, BusEvents &out);
    void retryOrGiveUp();
    void finish(SendResult::Status status);
    void publish(const BusEvents &out);
    int durationMs(int bytes) const;

    Transport *m_transport;
    qint32 m_baudRate;
    qint64 m_byteNs;
    const Clock &m_clock;
    FrameParser m_parser;
    QTimer m_timer;
    QTimer m_gapTimer;

    State m_state = State::Idle;
    QByteArray m_pattern;
    int m_echoCount = 0;
    SendResult m_result;
    qint64 m_lastActivityNs = 0;
    qint64 m_waitStartNs = 0;
};

} // namespace civ

Q_DECLARE_METATYPE(civ::SendResult)
