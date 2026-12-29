#include "core/uncertainty.h"

#include <QCoreApplication>
#include <QLocale>

#include <cmath>

namespace civ {

Conformity decide(double value, double u, std::optional<double> lowerLimit,
                  std::optional<double> upperLimit)
{
    if ((lowerLimit && value + u < *lowerLimit) || (upperLimit && value - u > *upperLimit))
        return Conformity::NotMet;
    if ((!lowerLimit || value - u >= *lowerLimit) && (!upperLimit || value + u <= *upperLimit))
        return Conformity::Met;
    return Conformity::Undecidable;
}

QString formatUncertainty(double expandedMs)
{
    const double rounded = std::ceil(expandedMs * 10 - 1e-9) / 10;
    return QStringLiteral("± %1 ms (k = 2)").arg(QLocale().toString(rounded, 'f', 1));
}

QString formatTimeValue(double valueMs, double expandedMs)
{
    if (std::abs(valueMs) < expandedMs)
        return QCoreApplication::translate("civ", "not resolvable");
    return QStringLiteral("%1 ms %2").arg(QLocale().toString(valueMs, 'f', 1),
                                          formatUncertainty(expandedMs));
}

} // namespace civ
