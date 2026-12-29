#include "core/transmitgate.h"

#include <algorithm>

namespace civ {

bool transmitAllowed(TxKind kind, const QByteArray &bytes)
{
    if (bytes.isEmpty())
        return false;

    const auto isByte = [](int value) {
        return [value](char c) { return static_cast<quint8>(c) == value; };
    };

    switch (kind) {
    case TxKind::SelfTest:
        return std::none_of(bytes.begin(), bytes.end(), [](char c) {
            const auto b = static_cast<quint8>(c);
            return b == 0xFE || b == 0xFD || b == 0xFC;
        });
    case TxKind::Jammer:
        return bytes.size() <= 5 && std::all_of(bytes.begin(), bytes.end(), isByte(0xFC));
    }
    return false;
}

} // namespace civ
