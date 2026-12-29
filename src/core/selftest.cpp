#include "core/selftest.h"

#include <QRandomGenerator>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace civ {

namespace {

constexpr double kPi = 3.14159265358979323846;

double median(QVector<double> values)
{
    if (values.isEmpty())
        return 0;
    std::sort(values.begin(), values.end());
    const auto n = values.size();
    return n % 2 ? values[n / 2] : (values[n / 2 - 1] + values[n / 2]) / 2;
}

double standardDeviation(const QVector<double> &values)
{
    if (values.size() < 2)
        return 0;
    double mean = 0;
    for (double v : values)
        mean += v / values.size();
    double sum = 0;
    for (double v : values)
        sum += (v - mean) * (v - mean);
    return std::sqrt(sum / (values.size() - 1));
}

// Largest grid on which the arrival times lie. Differences of successive arrivals are used, so
// that drift between the clock of the adapter and that of the computer has no influence.
double detectGridMs(const QVector<EchoSample> &samples)
{
    for (double grid : { 16.0, 10.0, 8.0, 5.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 }) {
        double sum = 0;
        for (int i = 1; i < samples.size(); ++i) {
            const double difference = (samples[i].echoEndNs - samples[i - 1].echoEndNs) / 1e6;
            sum += std::cos(2 * kPi * difference / grid);
        }
        if (samples.size() > 1 && sum / (samples.size() - 1) >= 0.5)
            return grid;
    }
    return 0;
}

} // namespace

QByteArray selfTestPattern(int probe, int length)
{
    // Values 00 to EF only, different for every probe.
    QByteArray pattern;
    for (int i = 0; i < length; ++i)
        pattern.append(static_cast<char>((0x55 + probe * 37 + i * 83) % 0xF0));
    return pattern;
}

SelfTestResult evaluateSelfTest(const QVector<EchoSample> &samples, qint32 baudRate,
                                int latencyTimerMs)
{
    SelfTestResult result;
    result.samples = int(samples.size());
    result.nominalByteTimeMs = byteDurationNs(baudRate) / 1e6;
    result.latencyTimerMs = latencyTimerMs;

    QVector<double> all;
    QVector<double> shortProbes;
    QVector<double> longProbes;
    for (const EchoSample &sample : samples) {
        const double latency = (sample.echoEndNs - sample.writeNs) / 1e6
            - sample.bytes * result.nominalByteTimeMs;
        all.append(latency);
        (sample.bytes == SelfTest::kShortProbe ? shortProbes : longProbes).append(latency);
    }
    if (shortProbes.size() < 10 || longProbes.size() < 10) {
        result.status = SelfTestResult::Status::TooManyErrors;
        return result;
    }

    result.fixedLatencyMs = *std::min_element(all.begin(), all.end());
    result.medianLatencyMs = median(all);
    result.jitterMs = standardDeviation(all);
    result.gridMs = detectGridMs(samples);
    if (latencyTimerMs > 0)
        result.gridMs = std::max(result.gridMs, double(latencyTimerMs));

    // Type B, rectangular distribution of width gridMs.
    const double quantisation = result.gridMs / std::sqrt(12.0);
    result.expandedMs = 2 * std::hypot(result.jitterMs, quantisation);

    // The echo must take exactly as long as the selected baud rate requires. Otherwise the baud
    // rate is wrong, or the echo is generated within the adapter instead of on the bus.
    constexpr int extraBytes = SelfTest::kLongProbe - SelfTest::kShortProbe;
    const double deviation = median(longProbes) - median(shortProbes);
    result.measuredByteTimeMs = result.nominalByteTimeMs + deviation / extraBytes;
    const double spread = std::hypot(standardDeviation(shortProbes), standardDeviation(longProbes));
    const double noise = 4 * 1.25 * spread / std::sqrt(samples.size() / 2.0);
    const double tolerance = std::max(0.15 * extraBytes * result.nominalByteTimeMs, noise);
    const bool impossible = result.medianLatencyMs < -result.nominalByteTimeMs;
    result.status = std::abs(deviation) > tolerance || impossible
        ? SelfTestResult::Status::ByteTimeMismatch
        : SelfTestResult::Status::Ok;
    return result;
}

QJsonObject SelfTestResult::toJson() const
{
    return {
        { "status", int(status) },
        { "samples", samples },
        { "collisions", collisions },
        { "fixedLatencyMs", fixedLatencyMs },
        { "medianLatencyMs", medianLatencyMs },
        { "jitterMs", jitterMs },
        { "gridMs", gridMs },
        { "expandedMs", expandedMs },
        { "measuredByteTimeMs", measuredByteTimeMs },
        { "nominalByteTimeMs", nominalByteTimeMs },
        { "latencyTimerMs", latencyTimerMs },
    };
}

SelfTestResult SelfTestResult::fromJson(const QJsonObject &json)
{
    SelfTestResult r;
    r.status = Status(json["status"].toInt(int(Status::Aborted)));
    r.samples = json["samples"].toInt();
    r.collisions = json["collisions"].toInt();
    r.fixedLatencyMs = json["fixedLatencyMs"].toDouble();
    r.medianLatencyMs = json["medianLatencyMs"].toDouble();
    r.jitterMs = json["jitterMs"].toDouble();
    r.gridMs = json["gridMs"].toDouble();
    r.expandedMs = json["expandedMs"].toDouble();
    r.measuredByteTimeMs = json["measuredByteTimeMs"].toDouble();
    r.nominalByteTimeMs = json["nominalByteTimeMs"].toDouble();
    r.latencyTimerMs = json["latencyTimerMs"].toInt(-1);
    return r;
}

SelfTest::SelfTest(BusLink *link, int latencyTimerMs, QObject *parent)
    : QObject(parent)
    , m_link(link)
    , m_latencyTimerMs(latencyTimerMs)
    , m_pause(this)
{
    m_pause.setSingleShot(true);
    m_pause.setTimerType(Qt::PreciseTimer);
    connect(&m_pause, &QTimer::timeout, this, &SelfTest::sendNext);
    connect(m_link, &BusLink::sent, this, &SelfTest::onSent);
}

void SelfTest::start()
{
    if (m_running)
        return;
    m_running = true;
    m_noEcho = 0;
    m_failed = 0;
    m_collisions = 0;
    m_samples.clear();
    emit progress(0, kProbes);
    sendNext();
}

void SelfTest::abort()
{
    if (m_running)
        finish({});
}

void SelfTest::sendNext()
{
    if (!m_running)
        return;
    // Timers run in whole milliseconds and start at the arrival of an echo. Without a random
    // fraction the probes would be locked to the time grid of a USB adapter, and probes of
    // different length would show different latencies.
    std::this_thread::sleep_for(
        std::chrono::microseconds(QRandomGenerator::global()->bounded(1000)));

    const int probe = int(m_samples.size());
    m_pattern = selfTestPattern(probe, probe % 2 ? kLongProbe : kShortProbe);
    if (!m_link->sendSelfTestPattern(m_pattern))
        m_pause.start(5);
}

void SelfTest::onSent(const SendResult &sent)
{
    if (!m_running)
        return;

    SelfTestResult result;
    switch (sent.status) {
    case SendResult::Status::EchoOk:
        m_collisions += sent.attempts - 1;
        m_samples.append({ int(m_pattern.size()), sent.writeNs, sent.echoEndNs });
        break;
    case SendResult::Status::NoEcho:
        if (++m_noEcho >= 3 && m_samples.isEmpty()) {
            result.status = SelfTestResult::Status::NoEcho;
            finish(result);
            return;
        }
        ++m_failed;
        break;
    case SendResult::Status::Collision:
        m_collisions += sent.attempts;
        ++m_failed;
        break;
    case SendResult::Status::BusBusy:
        result.status = SelfTestResult::Status::TooManyErrors;
        finish(result);
        return;
    case SendResult::Status::Failed:
        finish(result);
        return;
    }

    if (m_failed > kProbes / 4) {
        result.status = SelfTestResult::Status::TooManyErrors;
        finish(result);
        return;
    }
    emit progress(int(m_samples.size()), kProbes);
    if (m_samples.size() == kProbes) {
        finish(evaluateSelfTest(m_samples, m_link->baudRate(), m_latencyTimerMs));
        return;
    }
    // Longer than the bus-idle time, so that the moment of sending depends on this pause only.
    m_pause.start(int(BusLink::kIdleNs / 1000000) + 1 + QRandomGenerator::global()->bounded(20));
}

void SelfTest::finish(SelfTestResult result)
{
    m_running = false;
    m_pause.stop();
    result.collisions = m_collisions;
    emit finished(result);
}

} // namespace civ
