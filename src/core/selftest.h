#pragma once

#include "core/buslink.h"

#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVector>

namespace civ {

// One probe of the adapter self-test: a pattern was sent and its echo received completely.
struct EchoSample
{
    int bytes = 0;
    qint64 writeNs = 0;
    qint64 echoEndNs = 0;
};

struct SelfTestResult
{
    enum class Status {
        Ok,
        NoEcho,           // uncertainty cannot be measured this way
        ByteTimeMismatch, // the echo does not match the selected baud rate
        TooManyErrors,    // collisions or busy bus
        Aborted,
    };

    Status status = Status::Aborted;
    int samples = 0;
    int collisions = 0;
    double fixedLatencyMs = 0;     // smallest value
    double medianLatencyMs = 0;
    double jitterMs = 0;           // type A: standard deviation
    double gridMs = 0;             // detected or known quantisation, 0: none
    double expandedMs = 0;         // U with k = 2
    double measuredByteTimeMs = 0; // from probes of different length
    double nominalByteTimeMs = 0;
    int latencyTimerMs = -1;       // FTDI only, -1: unknown

    bool isValid() const { return status == Status::Ok; }
    QJsonObject toJson() const;
    static SelfTestResult fromJson(const QJsonObject &json);
};

// Pure evaluation, separated from the measurement for testing.
SelfTestResult evaluateSelfTest(const QVector<EchoSample> &samples, qint32 baudRate,
                                int latencyTimerMs = -1);

// Pattern of a probe; never contains FE, FD or FC.
QByteArray selfTestPattern(int probe, int length);

// Adapter self-test (specification section 4): sends short patterns at random intervals while the
// bus is idle and measures the time until the echo.
class SelfTest : public QObject
{
    Q_OBJECT

public:
    SelfTest(BusLink *link, int latencyTimerMs, QObject *parent = nullptr);

    void start();
    void abort();
    bool isRunning() const { return m_running; }

    static constexpr int kProbes = 60;
    static constexpr int kShortProbe = 4;
    static constexpr int kLongProbe = 12;

signals:
    void progress(int done, int total);
    void finished(const civ::SelfTestResult &result);

private:
    void sendNext();
    void onSent(const SendResult &result);
    void finish(SelfTestResult result);

    BusLink *m_link;
    int m_latencyTimerMs;
    QTimer m_pause;
    bool m_running = false;
    int m_noEcho = 0;
    int m_failed = 0;
    int m_collisions = 0;
    QByteArray m_pattern;
    QVector<EchoSample> m_samples;
};

} // namespace civ

Q_DECLARE_METATYPE(civ::SelfTestResult)
