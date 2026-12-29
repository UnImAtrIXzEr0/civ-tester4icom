#pragma once

#include <memory>

namespace civ {

// Prevents system sleep for as long as the object is active.
class SleepInhibitor
{
public:
    SleepInhibitor();
    ~SleepInhibitor();

    bool acquire(); // false if the system does not support or allow it
    void release();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace civ
