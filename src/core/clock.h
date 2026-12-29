#pragma once

#include <QtGlobal>

#include <chrono>

namespace civ {

// Timestamp source. Exchangeable, so that a hardware probe can be added later.
class Clock
{
public:
    virtual ~Clock() = default;
    virtual qint64 nowNs() const = 0;
};

// Monotonic system clock; not affected by changes of the wall clock.
class SteadyClock : public Clock
{
public:
    qint64 nowNs() const override
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
};

} // namespace civ
