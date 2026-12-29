#include "core/counters.h"

#include <numeric>

namespace civ {

void Counters::add(const BusEvent &event, quint8 controllerAddress)
{
    ++events;
    switch (event.type) {
    case BusEvent::Type::Frame:
        ++frames;
        switch (classifyFrame(event, controllerAddress)) {
        case FrameOrigin::Broadcast: ++broadcasts; break;
        case FrameOrigin::Foreign: ++foreign; break;
        case FrameOrigin::ToController: ++unrequested; break;
        case FrameOrigin::AddressConflict: ++addressConflicts; break;
        }
        break;
    case BusEvent::Type::Discarded: ++discardedByReason[size_t(event.reason)]; break;
    case BusEvent::Type::Jammer: ++jammers; break;
    case BusEvent::Type::SentSelfTest: ++selfTestPatterns; break;
    case BusEvent::Type::SentJammer: ++jammersSent; break;
    case BusEvent::Type::Collision: ++collisions; break;
    case BusEvent::Type::ConnectionLost: ++connectionLosses; break;
    case BusEvent::Type::SelfTestResult:
    case BusEvent::Type::ConnectionRestored:
    case BusEvent::Type::Note: break;
    }
}

quint64 Counters::discarded() const
{
    return std::accumulate(discardedByReason.begin(), discardedByReason.end(), quint64(0));
}

QJsonObject Counters::toJson() const
{
    const auto byReason = [this](DiscardReason reason) {
        return qint64(discardedByReason[size_t(reason)]);
    };
    return {
        { "events", qint64(events) },
        { "frames", qint64(frames) },
        { "broadcasts", qint64(broadcasts) },
        { "foreign", qint64(foreign) },
        { "unrequested", qint64(unrequested) },
        { "addressConflicts", qint64(addressConflicts) },
        { "discarded", qint64(discarded()) },
        { "discardedMissingEnd", byReason(DiscardReason::MissingEnd) },
        { "discardedTooShort", byReason(DiscardReason::TooShort) },
        { "discardedTooLong", byReason(DiscardReason::TooLong) },
        { "discardedBadPreamble", byReason(DiscardReason::BadPreamble) },
        { "discardedJammed", byReason(DiscardReason::Jammed) },
        { "discardedGarbage", byReason(DiscardReason::Garbage) },
        { "jammers", qint64(jammers) },
        { "collisions", qint64(collisions) },
        { "selfTestPatterns", qint64(selfTestPatterns) },
        { "jammersSent", qint64(jammersSent) },
        { "connectionLosses", qint64(connectionLosses) },
    };
}

} // namespace civ
