#pragma once

#include <QString>

#include <optional>

namespace civ {

// Decision rule according to ILAC-G8:09/2019 (specification section 4). Equality counts as met.
enum class Conformity { Met, NotMet, Undecidable };

Conformity decide(double value, double expandedUncertainty, std::optional<double> lowerLimit,
                  std::optional<double> upperLimit);

// Half width of a time value with k = 2 in ms, rounded up to 0.1 ms, e.g. "± 1.1 ms (k = 2)".
QString formatUncertainty(double expandedMs);

// "12.4 ms ± 1.1 ms (k = 2)", or "not resolvable" if the value is smaller than its uncertainty.
QString formatTimeValue(double valueMs, double expandedMs);

} // namespace civ
