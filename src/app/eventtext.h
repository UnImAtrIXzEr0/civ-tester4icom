#pragma once

#include "core/busevent.h"

#include <QCoreApplication>

namespace civ {

// Texts and classification of events for the display.
enum class Severity { Ok, Info, Warning, Error };

struct EventText
{
    Q_DECLARE_TR_FUNCTIONS(civ::EventText)

public:
    static QString address(quint8 value);             // "98h"
    static QString route(const BusEvent &event);      // "98 → E0"
    static QString decoded(const BusEvent &event);
    static QString evaluation(const BusEvent &event, quint8 controllerAddress);
    static Severity severity(const BusEvent &event, quint8 controllerAddress);
    static QString discardReason(DiscardReason reason);
};

} // namespace civ
