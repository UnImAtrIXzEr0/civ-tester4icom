#include "core/frameparser.h"

namespace civ {

FrameParser::FrameParser(qint32 baudRate)
    : m_byteNs(byteDurationNs(baudRate))
{
}

void FrameParser::feed(const QByteArray &bytes, qint64 arrivalNs, BusEvents &out)
{
    checkGap(arrivalNs - bytes.size() * m_byteNs, out);
    for (int i = 0; i < bytes.size(); ++i) {
        // Bytes collected by the adapter arrive together; never date back before the last one.
        const qint64 endNs = qMax(m_endNs, arrivalNs - (bytes.size() - 1 - i) * m_byteNs);
        const qint64 startNs = qMax(m_endNs, endNs - m_byteNs);
        feedByte(static_cast<quint8>(bytes.at(i)), startNs, endNs, out);
    }
}

void FrameParser::feedByte(quint8 byte, qint64 startNs, qint64 endNs, BusEvents &out)
{
    // FC invalidates the current frame (CI-V manual 5-4).
    if (byte == kJammer) {
        if (m_state == State::Jammer) {
            m_buffer.append(static_cast<char>(byte));
        } else {
            if (m_state == State::Garbage)
                finish(BusEvent::Type::Discarded, m_garbageReason, out);
            else if (m_state != State::Idle)
                finish(BusEvent::Type::Discarded, DiscardReason::Jammed, out);
            begin(State::Jammer, byte, startNs);
        }
        m_endNs = endNs;
        return;
    }
    if (m_state == State::Jammer)
        finish(BusEvent::Type::Jammer, DiscardReason::None, out);

    switch (m_state) {
    case State::Idle:
        begin(byte == kPreamble ? State::Preamble : State::Garbage, byte, startNs);
        m_garbageReason = DiscardReason::Garbage;
        m_endNs = endNs;
        if (byte == kEndOfFrame)
            finish(BusEvent::Type::Discarded, DiscardReason::Garbage, out);
        break;

    case State::Garbage:
        if (byte == kPreamble) {
            finish(BusEvent::Type::Discarded, m_garbageReason, out);
            begin(State::Preamble, byte, startNs);
            m_endNs = endNs;
            break;
        }
        m_buffer.append(static_cast<char>(byte));
        m_endNs = endNs;
        if (byte == kEndOfFrame || m_buffer.size() >= kMaxLength)
            finish(BusEvent::Type::Discarded, m_garbageReason, out);
        break;

    case State::Preamble:
        m_buffer.append(static_cast<char>(byte));
        m_endNs = endNs;
        if (byte == kPreamble) {
            ++m_preamble; // more than two are allowed, e.g. before power-on
        } else if (m_preamble < 2) {
            m_state = State::Garbage;
            m_garbageReason = DiscardReason::BadPreamble;
            if (byte == kEndOfFrame)
                finish(BusEvent::Type::Discarded, m_garbageReason, out);
        } else if (byte == kEndOfFrame) {
            finish(BusEvent::Type::Discarded, DiscardReason::TooShort, out);
        } else {
            m_state = State::Frame;
        }
        break;

    case State::Frame:
        if (byte == kPreamble) {
            finish(BusEvent::Type::Discarded, DiscardReason::MissingEnd, out);
            begin(State::Preamble, byte, startNs);
            m_endNs = endNs;
            break;
        }
        m_buffer.append(static_cast<char>(byte));
        m_endNs = endNs;
        if (byte == kEndOfFrame) {
            // Two addresses, at least one command byte, FD.
            if (m_buffer.size() - m_preamble >= 4)
                finish(BusEvent::Type::Frame, DiscardReason::None, out);
            else
                finish(BusEvent::Type::Discarded, DiscardReason::TooShort, out);
        } else if (m_buffer.size() - m_preamble >= kMaxLength) {
            finish(BusEvent::Type::Discarded, DiscardReason::TooLong, out);
        }
        break;

    case State::Jammer:
        break; // handled above
    }
}

void FrameParser::begin(State state, quint8 byte, qint64 startNs)
{
    m_state = state;
    m_preamble = byte == kPreamble ? 1 : 0;
    m_buffer = QByteArray(1, static_cast<char>(byte));
    m_startNs = startNs;
}

void FrameParser::finish(BusEvent::Type type, DiscardReason reason, BusEvents &out)
{
    BusEvent event;
    event.type = type;
    event.startNs = m_startNs;
    event.endNs = m_endNs;
    event.data = m_buffer;
    event.reason = reason;
    out.append(event);
    m_state = State::Idle;
    m_buffer.clear();
}

void FrameParser::checkGap(qint64 nowNs, BusEvents &out)
{
    if (m_state != State::Idle && nowNs - m_endNs > kGapNs)
        flush(out);
}

void FrameParser::flush(BusEvents &out)
{
    switch (m_state) {
    case State::Idle: break;
    case State::Preamble:
    case State::Frame: finish(BusEvent::Type::Discarded, DiscardReason::MissingEnd, out); break;
    case State::Garbage: finish(BusEvent::Type::Discarded, m_garbageReason, out); break;
    case State::Jammer: finish(BusEvent::Type::Jammer, DiscardReason::None, out); break;
    }
}

} // namespace civ
