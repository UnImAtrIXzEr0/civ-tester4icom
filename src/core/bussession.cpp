#include "core/bussession.h"

#include "core/serialtransport.h"
#include "core/uncertainty.h"

#include <QJsonDocument>

namespace civ {

BusSession::BusSession(const Clock &clock, QObject *parent)
    : QObject(parent)
    , m_clock(clock)
    , m_factory([&clock](const PortInfo &port, qint32 baudRate) -> std::unique_ptr<Transport> {
        return std::make_unique<SerialTransport>(port, baudRate, clock);
    })
    , m_reconnectTimer(this)
    , m_selfTestTimer(this)
    , m_counterTimer(this)
{
    m_reconnectTimer.setInterval(1000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &BusSession::tryReconnect);
    m_selfTestTimer.setSingleShot(true);
    connect(&m_selfTestTimer, &QTimer::timeout, this, &BusSession::startSelfTest);
    m_counterTimer.setInterval(200);
    connect(&m_counterTimer, &QTimer::timeout, this, [this] {
        if (m_countersDirty)
            emit countersChanged(m_counters);
        m_countersDirty = false;
    });
}

BusSession::~BusSession()
{
    disconnectPort();
}

void BusSession::open(const PortInfo &port, qint32 baudRate)
{
    close();
    m_port = port;
    m_baudRate = baudRate;
    m_counters = {};
    m_lastExpandedMs = 0;
    QString error;
    if (!connectPort(&error)) {
        emit openFailed(error);
        return;
    }
    emit countersChanged(m_counters);
    m_counterTimer.start();
    m_state = State::Connected;
    emit stateChanged(m_state, m_port.name);
}

void BusSession::close()
{
    m_reconnectTimer.stop();
    m_counterTimer.stop();
    m_selfTestTimer.stop();
    if (m_state == State::Disconnected)
        return;
    disconnectPort();
    emit countersChanged(m_counters);
    m_countersDirty = false;
    m_state = State::Disconnected;
    emit stateChanged(m_state, {});
}

bool BusSession::connectPort(QString *error)
{
    m_transport = m_factory(m_port, m_baudRate);
    if (!m_transport->open(error)) {
        m_transport.reset();
        return false;
    }
    connect(m_transport.get(), &Transport::connectionLost, this, &BusSession::onConnectionLost,
            Qt::QueuedConnection);
    m_link = std::make_unique<BusLink>(m_transport.get(), m_baudRate, m_clock);
    connect(m_link.get(), &BusLink::events, this, &BusSession::onEvents);
    m_selfTest = std::make_unique<SelfTest>(m_link.get(), ftdiLatencyTimerMs(m_port));
    connect(m_selfTest.get(), &SelfTest::progress, this, &BusSession::selfTestProgress);
    connect(m_selfTest.get(), &SelfTest::finished, this, &BusSession::onSelfTestFinished);
    return true;
}

void BusSession::disconnectPort()
{
    if (!m_transport)
        return;
    m_selfTest->abort();
    m_link->reset(); // reports bytes still pending
    m_transport->close();
    m_selfTest.reset();
    m_link.reset();
    m_transport.reset();
}

void BusSession::onConnectionLost(const QString &reason)
{
    if (m_state != State::Connected || !m_transport)
        return;
    disconnectPort();
    m_selfTestTimer.stop();
    onEvents({ makeEvent(BusEvent::Type::ConnectionLost, reason) });
    m_state = State::Reconnecting;
    emit stateChanged(m_state, reason);
    m_reconnectTimer.start();
}

void BusSession::tryReconnect()
{
    // A USB adapter can return under another port name.
    if (m_port.vendorId != 0) {
        const auto ports = availablePorts();
        bool found = false;
        for (const PortInfo &port : ports) {
            if (port.isSameDevice(m_port)) {
                m_port = port;
                found = true;
                break;
            }
        }
        if (!found)
            return;
    }
    QString error;
    if (!connectPort(&error))
        return;
    m_reconnectTimer.stop();
    onEvents({ makeEvent(BusEvent::Type::ConnectionRestored, m_port.name) });
    m_state = State::Connected;
    emit stateChanged(m_state, m_port.name);
    // The adapter may behave differently after the interruption.
    if (m_selfTestMinutes > 0 && m_lastExpandedMs > 0)
        startSelfTest();
}

void BusSession::startSelfTest()
{
    if (m_selfTest)
        m_selfTest->start();
}

void BusSession::setSelfTestInterval(int minutes)
{
    m_selfTestMinutes = minutes;
    m_selfTestTimer.stop();
    if (minutes > 0 && m_lastExpandedMs > 0 && m_state == State::Connected)
        m_selfTestTimer.start(minutes * 60000);
}

void BusSession::onSelfTestFinished(const SelfTestResult &result)
{
    onEvents({ makeEvent(BusEvent::Type::SelfTestResult,
                         QString::fromUtf8(QJsonDocument(result.toJson())
                                               .toJson(QJsonDocument::Compact))) });
    if (result.isValid()) {
        if (m_lastExpandedMs > 0 && result.expandedMs > 1.5 * m_lastExpandedMs
            && result.expandedMs > m_lastExpandedMs + 0.5) {
            onEvents({ makeEvent(BusEvent::Type::Note,
                                 tr("Measurement uncertainty has become worse: %1, before %2")
                                     .arg(formatUncertainty(result.expandedMs),
                                          formatUncertainty(m_lastExpandedMs))) });
        }
        m_lastExpandedMs = result.expandedMs;
    }
    // Repetition only follows a test that the user has started once.
    if (m_selfTestMinutes > 0 && m_lastExpandedMs > 0)
        m_selfTestTimer.start(m_selfTestMinutes * 60000);
    emit selfTestFinished(result);
}

void BusSession::onEvents(const BusEvents &events)
{
    for (const BusEvent &event : events)
        m_counters.add(event, kDefaultController);
    m_countersDirty = true;
    emit this->events(events);
}

BusEvent BusSession::makeEvent(BusEvent::Type type, const QString &text) const
{
    BusEvent event;
    event.type = type;
    event.startNs = m_clock.nowNs();
    event.endNs = event.startNs;
    event.text = text;
    return event;
}

} // namespace civ
