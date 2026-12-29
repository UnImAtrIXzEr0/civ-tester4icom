#pragma once

#include "core/transmitgate.h"

#include <QByteArray>
#include <QObject>
#include <QString>

namespace civ {

// Byte transport to the bus. Lives in the I/O thread.
class Transport : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual bool open(QString *error) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual void discardOutput() = 0;

    // Only way to send. Every byte passes the transmit gate here, in the I/O path.
    bool send(TxKind kind, const QByteArray &bytes)
    {
        return isOpen() && transmitAllowed(kind, bytes) && writeBytes(bytes);
    }

signals:
    // arrivalNs: clock reading when the data became available.
    void received(const QByteArray &data, qint64 arrivalNs);
    void connectionLost(const QString &reason);

private:
    virtual bool writeBytes(const QByteArray &bytes) = 0;
};

} // namespace civ
