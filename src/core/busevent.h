#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QVector>

namespace civ {

constexpr quint8 kPreamble = 0xFE;
constexpr quint8 kEndOfFrame = 0xFD;
constexpr quint8 kJammer = 0xFC;
constexpr quint8 kDefaultController = 0xE0;

enum class DiscardReason {
    None,
    MissingEnd,  // no FD
    TooShort,    // no command between addresses and FD
    TooLong,     // more bytes than any frame can have
    BadPreamble, // single FE
    Jammed,      // FC received within the frame
    Garbage,     // bytes outside a frame
};
constexpr int kDiscardReasonCount = 7;

// Everything that happens on a port, in chronological order. Times are clock readings in ns.
struct BusEvent
{
    enum class Type {
        Frame,
        Discarded,
        Jammer,             // FC sent by another participant
        SentSelfTest,       // own self-test pattern, echo complete
        SentJammer,         // own FC after a collision
        Collision,          // echo differs from the bytes sent
        SelfTestResult,     // text: result as JSON
        ConnectionLost,     // text: reason
        ConnectionRestored,
        Note,               // text
    };

    Type type = Type::Frame;
    qint64 startNs = 0;
    qint64 endNs = 0;
    QByteArray data; // raw bytes including preamble and FD
    DiscardReason reason = DiscardReason::None;
    QString text;

    // Valid for Type::Frame only.
    quint8 to() const { return byteAfterPreamble(0); }
    quint8 from() const { return byteAfterPreamble(1); }
    QByteArray payload() const; // command and data without addresses and FD

private:
    int preambleLength() const;
    quint8 byteAfterPreamble(int index) const;
};

using BusEvents = QVector<BusEvent>;

enum class FrameOrigin {
    ToController,   // addressed to us, but not requested by us
    Broadcast,      // to address 00
    Foreign,        // between other participants
    AddressConflict // another participant uses our controller address
};

FrameOrigin classifyFrame(const BusEvent &frame, quint8 controllerAddress);

} // namespace civ

Q_DECLARE_METATYPE(civ::BusEvent)
