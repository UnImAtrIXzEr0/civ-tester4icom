#include "core/portlist.h"

#include <QFile>
#include <QSerialPortInfo>

#include <algorithm>

namespace civ {

namespace {

PortInfo fromQt(const QSerialPortInfo &info)
{
    PortInfo port;
    port.name = info.portName();
    port.location = info.systemLocation();
    port.description = info.description();
    port.serialNumber = info.serialNumber();
    port.vendorId = info.hasVendorIdentifier() ? info.vendorIdentifier() : 0;
    port.productId = info.hasProductIdentifier() ? info.productIdentifier() : 0;
    return port;
}

} // namespace

QString PortInfo::adapterName() const
{
    switch (vendorId) {
    case 0x0403: return QStringLiteral("FTDI");
    case 0x10C4: return QStringLiteral("CP210x");
    case 0x1A86: return QStringLiteral("CH340");
    case 0x2E8A: return QStringLiteral("Raspberry Pi Pico");
    case 0x067B: return QStringLiteral("Prolific");
    default: return {};
    }
}

QString PortInfo::label() const
{
    QString details = adapterName();
    if (!description.isEmpty() && description != details)
        details += (details.isEmpty() ? QString() : QStringLiteral(", ")) + description;
    return details.isEmpty() ? name : QStringLiteral("%1 – %2").arg(name, details);
}

bool PortInfo::isSameDevice(const PortInfo &other) const
{
    return vendorId != 0 && vendorId == other.vendorId && productId == other.productId
        && serialNumber == other.serialNumber;
}

QVector<PortInfo> availablePorts()
{
    QVector<PortInfo> ports;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos)
        ports.append(fromQt(info));
    // USB adapters first, then by name.
    std::sort(ports.begin(), ports.end(), [](const PortInfo &a, const PortInfo &b) {
        if ((a.vendorId != 0) != (b.vendorId != 0))
            return a.vendorId != 0;
        return a.name < b.name;
    });
    return ports;
}

PortInfo portInfoFor(const QString &nameOrPath)
{
    const auto ports = availablePorts();
    for (const PortInfo &port : ports) {
        if (port.name == nameOrPath || port.location == nameOrPath)
            return port;
    }
    PortInfo port;
    port.name = nameOrPath.section(QLatin1Char('/'), -1);
    port.location = nameOrPath;
    return port;
}

int ftdiLatencyTimerMs(const PortInfo &port)
{
    if (!port.isFtdi())
        return -1;
    QFile file(QStringLiteral("/sys/class/tty/%1/device/latency_timer").arg(port.name));
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    bool ok = false;
    const int value = file.readAll().trimmed().toInt(&ok);
    return ok ? value : -1;
}

} // namespace civ
