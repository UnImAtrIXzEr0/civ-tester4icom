#include "core/serialtransport.h"

#ifdef Q_OS_UNIX
#include <cerrno>
#include <sys/ioctl.h>
#endif

namespace civ {

SerialTransport::SerialTransport(const PortInfo &port, qint32 baudRate, const Clock &clock,
                                 QObject *parent)
    : Transport(parent)
    , m_port(port)
    , m_clock(clock)
{
    m_serial.setPortName(port.location);
    m_serial.setBaudRate(baudRate);
    m_serial.setDataBits(QSerialPort::Data8);
    m_serial.setParity(QSerialPort::NoParity);
    m_serial.setStopBits(QSerialPort::OneStop);
    m_serial.setFlowControl(QSerialPort::NoFlowControl);
    connect(&m_serial, &QSerialPort::readyRead, this, &SerialTransport::onReadyRead);
    connect(&m_serial, &QSerialPort::errorOccurred, this, &SerialTransport::onError);
}

bool SerialTransport::open(QString *error)
{
    // With DTR inactive, 1200 Bd puts common RP2040 firmware into its boot loader.
    if (m_port.isRp2040() && m_serial.baudRate() == 1200) {
        *error = tr("1200 Bd is blocked for Raspberry Pi Pico adapters: this setting can restart "
                    "the Pico in boot loader mode.");
        return false;
    }

    if (!m_serial.open(QIODevice::ReadWrite)) {
        *error = m_serial.errorString();
#ifdef Q_OS_LINUX
        if (m_serial.error() == QSerialPort::PermissionError) {
            *error = tr("No access to %1. Either another program is using the port, or your user "
                        "is not a member of the group \"dialout\" "
                        "(sudo usermod -aG dialout $USER, then log in again).")
                         .arg(m_port.name);
        }
#endif
        return false;
    }

    if (!deactivateControlLines()) {
        m_serial.close();
        *error = tr("DTR and RTS could not be switched off. The port was closed again, because "
                    "these lines can trigger transmission.");
        return false;
    }
    m_serial.clear();
    return true;
}

void SerialTransport::close()
{
    if (m_serial.isOpen())
        m_serial.close();
}

void SerialTransport::discardOutput()
{
    if (m_serial.isOpen())
        m_serial.clear(QSerialPort::Output);
}

bool SerialTransport::writeBytes(const QByteArray &bytes)
{
    return m_serial.write(bytes) == bytes.size() && m_serial.flush();
}

bool SerialTransport::deactivateControlLines()
{
#ifdef Q_OS_UNIX
    // Virtual ports without modem control lines have nothing that could be active.
    int lines = 0;
    if (::ioctl(m_serial.handle(), TIOCMGET, &lines) == -1
        && (errno == ENOTTY || errno == EINVAL)) {
        return true;
    }
#endif
    const bool dtrOff = m_serial.setDataTerminalReady(false);
    const bool rtsOff = m_serial.setRequestToSend(false);
    if (!dtrOff || !rtsOff)
        return false;
    return !(m_serial.pinoutSignals()
             & (QSerialPort::DataTerminalReadySignal | QSerialPort::RequestToSendSignal));
}

void SerialTransport::onReadyRead()
{
    const qint64 arrivalNs = m_clock.nowNs();
    const QByteArray data = m_serial.readAll();
    if (!data.isEmpty())
        emit received(data, arrivalNs);
}

void SerialTransport::onError(QSerialPort::SerialPortError error)
{
    // Errors while opening are reported by open().
    const bool fatal = error == QSerialPort::ResourceError || error == QSerialPort::ReadError
        || error == QSerialPort::WriteError;
    if (!fatal || !m_serial.isOpen())
        return;
    const QString reason = m_serial.errorString();
    m_serial.close();
    emit connectionLost(reason);
}

} // namespace civ
