#pragma once

#include "core/buslink.h"
#include "core/counters.h"
#include "core/portlist.h"
#include "core/selftest.h"

#include <QObject>
#include <QTimer>

#include <functional>
#include <memory>

namespace civ {

// Connection to one port: reconnects automatically, runs the self-test and keeps the counters.
// Lives in the I/O thread; everything outside talks to it through queued calls and signals.
class BusSession : public QObject
{
    Q_OBJECT

public:
    enum class State { Disconnected, Connected, Reconnecting };
    Q_ENUM(State)

    explicit BusSession(const Clock &clock, QObject *parent = nullptr);
    ~BusSession() override;

    void open(const civ::PortInfo &port, qint32 baudRate);
    void close();
    void startSelfTest();
    // Repeats a successful self-test in this interval; 0 switches repetition off.
    void setSelfTestInterval(int minutes);

    using TransportFactory = std::function<std::unique_ptr<Transport>(const PortInfo &, qint32)>;
    void setTransportFactory(TransportFactory factory) { m_factory = std::move(factory); }

signals:
    void stateChanged(civ::BusSession::State state, const QString &text);
    void openFailed(const QString &error);
    void events(const civ::BusEvents &events);
    void countersChanged(const civ::Counters &counters);
    void selfTestProgress(int done, int total);
    void selfTestFinished(const civ::SelfTestResult &result);

private:
    bool connectPort(QString *error);
    void disconnectPort();
    void onConnectionLost(const QString &reason);
    void tryReconnect();
    void onEvents(const BusEvents &events);
    void onSelfTestFinished(const SelfTestResult &result);
    BusEvent makeEvent(BusEvent::Type type, const QString &text = {}) const;

    const Clock &m_clock;
    TransportFactory m_factory;
    PortInfo m_port;
    qint32 m_baudRate = 19200;
    State m_state = State::Disconnected;
    std::unique_ptr<Transport> m_transport;
    std::unique_ptr<BusLink> m_link;
    std::unique_ptr<SelfTest> m_selfTest;
    QTimer m_reconnectTimer;
    QTimer m_selfTestTimer;
    QTimer m_counterTimer;
    int m_selfTestMinutes = 30;
    double m_lastExpandedMs = 0;
    Counters m_counters;
    bool m_countersDirty = false;
};

} // namespace civ

Q_DECLARE_METATYPE(civ::PortInfo)
