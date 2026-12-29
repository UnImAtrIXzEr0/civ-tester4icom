#pragma once

#include <QString>
#include <QVector>

namespace civ {

struct PortInfo
{
    QString name;        // e.g. ttyACM0, COM5
    QString location;    // name or path to open
    QString description; // as reported by the system
    QString serialNumber;
    quint16 vendorId = 0; // 0: no USB device
    quint16 productId = 0;

    QString adapterName() const; // chip family derived from the USB vendor ID
    QString label() const;       // text for the port selection
    bool isRp2040() const { return vendorId == 0x2E8A; }
    bool isFtdi() const { return vendorId == 0x0403; }

    // Same USB device, even if it was given another port name after reconnecting.
    bool isSameDevice(const PortInfo &other) const;
};

QVector<PortInfo> availablePorts();
PortInfo portInfoFor(const QString &nameOrPath);

// FTDI latency timer in ms, or -1 if unknown (Linux only for now).
int ftdiLatencyTimerMs(const PortInfo &port);

} // namespace civ
