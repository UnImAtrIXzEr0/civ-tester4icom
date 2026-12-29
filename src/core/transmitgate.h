#pragma once

#include <QByteArray>

namespace civ {

enum class TxKind { SelfTest, Jammer };

// The single check point for everything the program sends. Before package P08 only the
// self-test pattern (never containing FE, FD or FC) and up to five FC are allowed.
bool transmitAllowed(TxKind kind, const QByteArray &bytes);

} // namespace civ
