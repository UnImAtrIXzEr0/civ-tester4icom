#pragma once

#include "core/busevent.h"

#include <QJsonObject>

#include <array>

namespace civ {

// Counters of a run. They are updated with every event over the entire duration and are never
// computed from a buffer (specification section 4).
struct Counters
{
    quint64 events = 0;
    quint64 frames = 0;
    quint64 broadcasts = 0;       // to address 00
    quint64 foreign = 0;          // between other participants
    quint64 unrequested = 0;      // to our address without a request of ours
    quint64 addressConflicts = 0; // sent by others with our address
    std::array<quint64, kDiscardReasonCount> discardedByReason {};
    quint64 jammers = 0;
    quint64 collisions = 0;
    quint64 selfTestPatterns = 0;
    quint64 jammersSent = 0;
    quint64 connectionLosses = 0;

    void add(const BusEvent &event, quint8 controllerAddress);
    quint64 discarded() const;
    QJsonObject toJson() const;

    bool operator==(const Counters &other) const { return toJson() == other.toJson(); }
};

} // namespace civ

Q_DECLARE_METATYPE(civ::Counters)
