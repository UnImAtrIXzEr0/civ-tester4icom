#pragma once

#include "core/busevent.h"

namespace civ {

// Duration of one byte on the bus (8N1: 10 bits).
constexpr qint64 byteDurationNs(qint32 baudRate)
{
    return 10 * 1000000000LL / baudRate;
}

// Splits the received bytes into frames. No byte is lost: whatever does not belong to a valid
// frame is reported as Discarded or Jammer.
class FrameParser
{
public:
    explicit FrameParser(qint32 baudRate);

    // arrivalNs is the arrival time of the last byte; earlier bytes are dated back by the
    // duration of a byte each.
    void feed(const QByteArray &bytes, qint64 arrivalNs, BusEvents &out);

    // To be called regularly: closes a frame whose continuation has not arrived.
    void checkGap(qint64 nowNs, BusEvents &out);

    // Closes whatever is pending, e.g. when the connection is lost.
    void flush(BusEvents &out);

    static constexpr qint64 kGapNs = 100 * 1000000LL;
    static constexpr int kMaxLength = 1024;

private:
    enum class State { Idle, Preamble, Frame, Garbage, Jammer };

    void feedByte(quint8 byte, qint64 startNs, qint64 endNs, BusEvents &out);
    void begin(State state, quint8 byte, qint64 startNs);
    void finish(BusEvent::Type type, DiscardReason reason, BusEvents &out);

    qint64 m_byteNs;
    State m_state = State::Idle;
    DiscardReason m_garbageReason = DiscardReason::Garbage;
    int m_preamble = 0;
    QByteArray m_buffer;
    qint64 m_startNs = 0;
    qint64 m_endNs = 0;
};

} // namespace civ
