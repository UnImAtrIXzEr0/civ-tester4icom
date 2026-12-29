#pragma once

#include "core/clock.h"
#include "core/portlist.h"
#include "core/transport.h"

#include <QSerialPort>

namespace civ {

// Serial port, always 8N1 without handshake and with DTR and RTS inactive.
class SerialTransport : public Transport
{
    Q_OBJECT

public:
    SerialTransport(const PortInfo &port, qint32 baudRate, const Clock &clock,
                    QObject *parent = nullptr);

    bool open(QString *error) override;
    void close() override;
    bool isOpen() const override { return m_serial.isOpen(); }
    void discardOutput() override;

private:
    bool writeBytes(const QByteArray &bytes) override;
    bool deactivateControlLines();
    void onReadyRead();
    void onError(QSerialPort::SerialPortError error);

    QSerialPort m_serial;
    PortInfo m_port;
    const Clock &m_clock;
};

} // namespace civ
