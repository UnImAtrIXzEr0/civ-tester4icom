#include "core/transmitgate.h"

#include <QtTest>

using namespace civ;

class TestTransmitGate : public QObject
{
    Q_OBJECT

private slots:
    void selfTestNeverContainsControlBytes()
    {
        for (int b = 0; b < 256; ++b) {
            const QByteArray bytes = QByteArray("\x55") + static_cast<char>(b);
            const bool control = b == 0xFE || b == 0xFD || b == 0xFC;
            QCOMPARE(transmitAllowed(TxKind::SelfTest, bytes), !control);
        }
    }

    void jammerIsOnlyFc()
    {
        QVERIFY(transmitAllowed(TxKind::Jammer, QByteArray(5, '\xFC')));
        QVERIFY(!transmitAllowed(TxKind::Jammer, QByteArray(6, '\xFC')));
        QVERIFY(!transmitAllowed(TxKind::Jammer, QByteArray::fromHex("FCFCFE")));
        QVERIFY(!transmitAllowed(TxKind::Jammer, {}));
    }

    void framesAreBlocked()
    {
        const QByteArray ptt = QByteArray::fromHex("FEFE98E01C0001FD");
        QVERIFY(!transmitAllowed(TxKind::SelfTest, ptt));
        QVERIFY(!transmitAllowed(TxKind::Jammer, ptt));
    }
};

QTEST_APPLESS_MAIN(TestTransmitGate)
#include "tst_transmitgate.moc"
