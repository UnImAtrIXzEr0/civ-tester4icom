#include "core/serialtransport.h"
#include "pty.h"

#include <QSignalSpy>
#include <QtTest>

#include <termios.h>

using namespace civ;

class TestSerialTransport : public QObject
{
    Q_OBJECT

private slots:
    void opens8N1WithoutHandshake()
    {
        Pty pty;
        SerialTransport transport(portInfoFor(pty.path()), 19200, m_clock);
        QString error;
        QVERIFY2(transport.open(&error), qPrintable(error));

        termios settings {};
        QCOMPARE(::tcgetattr(pty.fd(), &settings), 0);
        QCOMPARE(settings.c_cflag & CSIZE, tcflag_t(CS8));
        QVERIFY(!(settings.c_cflag & (PARENB | CSTOPB | CRTSCTS)));
        QVERIFY(!(settings.c_iflag & (IXON | IXOFF)));
        QCOMPARE(::cfgetospeed(&settings), speed_t(B19200));
    }

    void transfersAllByteValues()
    {
        Pty pty;
        SerialTransport transport(portInfoFor(pty.path()), 19200, m_clock);
        QString error;
        QVERIFY(transport.open(&error));

        QByteArray all;
        for (int b = 0; b < 256; ++b)
            all.append(static_cast<char>(b));
        QByteArray received;
        qint64 lastNs = 0;
        connect(&transport, &Transport::received, this, [&](const QByteArray &data, qint64 ns) {
            received += data;
            QVERIFY(ns >= lastNs);
            lastNs = ns;
        });
        QVERIFY(pty.write(all));
        QTRY_COMPARE(received, all);

        QVERIFY(transport.send(TxKind::SelfTest, "\x55\x2A"));
        QByteArray sent;
        QTRY_COMPARE((sent += pty.read()), QByteArray("\x55\x2A"));
        QVERIFY(!transport.send(TxKind::SelfTest, QByteArray::fromHex("FEFE98E003FD")));
        QTest::qWait(30);
        QVERIFY(pty.read().isEmpty());
    }

    void reportsConnectionLoss()
    {
        Pty pty;
        SerialTransport transport(portInfoFor(pty.path()), 19200, m_clock);
        QString error;
        QVERIFY(transport.open(&error));
        QSignalSpy lost(&transport, &Transport::connectionLost);
        pty.close();
        QTRY_COMPARE(lost.count(), 1);
        QVERIFY(!transport.isOpen());
    }

    void refuses1200BaudOnPico()
    {
        Pty pty;
        PortInfo port = portInfoFor(pty.path());
        port.vendorId = 0x2E8A;
        SerialTransport transport(port, 1200, m_clock);
        QString error;
        QVERIFY(!transport.open(&error));
        QVERIFY(!error.isEmpty());
    }

    void recognisesDeviceAfterRenaming()
    {
        PortInfo before { "ttyACM0", "/dev/ttyACM0", "Pico", "E661", 0x2E8A, 0x000A };
        PortInfo after = before;
        after.name = "ttyACM1";
        QVERIFY(before.isSameDevice(after));
        after.serialNumber = "E662";
        QVERIFY(!before.isSameDevice(after));
        QVERIFY(!PortInfo().isSameDevice(PortInfo()));
    }

private:
    SteadyClock m_clock;
};

QTEST_GUILESS_MAIN(TestSerialTransport)
#include "tst_serialtransport.moc"
