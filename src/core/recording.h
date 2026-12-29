#pragma once

#include "core/busevent.h"
#include "core/counters.h"

#include <QDateTime>
#include <QFile>
#include <QJsonObject>
#include <QLockFile>
#include <QObject>
#include <QTimer>

#include <functional>
#include <memory>

namespace civ {

// Recording format, version 1: UTF-8 text, one record per line, fields separated by tabs.
//   line 1   civ-tester4icom-recording <TAB> 1
//   H        header as JSON
//   event    type letter, start, end (ns since start of recording), discard reason, hex, text
//   B        block mark: block number, number of events so far, CRC-32 of all bytes since the
//            previous block mark; everything up to the last valid mark is reliable
//   E        end: ns since start, reason, number of events, counters as JSON
// While recording, the file name ends in .part.

struct RecordingInfo
{
    QString port;
    QString adapter;
    qint32 baudRate = 19200;
    quint8 controllerAddress = kDefaultController;
    QDateTime startedUtc;
    qint64 startNs = 0; // clock reading at the start

    QJsonObject toJson() const;
    static RecordingInfo fromJson(const QJsonObject &json);
};

// Writes a recording continuously to the storage medium. Lives in a thread of its own, so that a
// slow medium delays neither the bus nor the user interface.
class Recorder : public QObject
{
    Q_OBJECT

public:
    explicit Recorder(QObject *parent = nullptr);
    ~Recorder() override;

    void start(const civ::RecordingInfo &info, const QString &path);
    void append(const civ::BusEvents &events);
    void stop(const QString &reason, qint64 nowNs);

    static constexpr qint64 kWarnBytes = 1000000000LL;  // 1 GB
    static constexpr qint64 kStopBytes = 200000000LL;   // 200 MB
    static constexpr int kBlockIntervalMs = 900;
    static constexpr int kBlockBytes = 64 * 1024;

    // Replaceable for tests.
    std::function<qint64(const QString &path)> freeBytes;

signals:
    void started(const QString &path);
    void progress(quint64 events, qint64 bytes);
    void warning(const QString &text);
    void stopped(const QString &path, const QString &reason, const civ::Counters &counters);
    void failed(const QString &error);

private:
    void writeBlock();
    void end(const QString &reason, qint64 endNs);
    void abandon(const QString &error);

    std::unique_ptr<QFile> m_file;
    std::unique_ptr<QLockFile> m_lock;
    QTimer m_blockTimer;
    RecordingInfo m_info;
    QString m_finalPath;
    QByteArray m_buffer;
    quint64 m_block = 0;
    quint64 m_events = 0;
    Counters m_counters;
    qint64 m_lastNs = 0;
    bool m_warned = false;
};

struct Recording
{
    RecordingInfo info;
    BusEvents events;       // times relative to the start of the recording
    Counters counters;      // recounted from the events
    bool complete = false;  // properly ended
    bool damaged = false;   // data after the last valid block was ignored
    QString endReason;
    QJsonObject endCounters; // as written at the end of the recording
    qint64 endNs = 0;
    qint64 validBytes = 0;
};

// Reads everything up to the last valid block. Returns false if the file is not a recording.
bool readRecording(const QString &path, Recording *recording, QString *error);

// Recordings in the folder that were not ended and are not in use by another program instance.
QStringList findIncompleteRecordings(const QString &folder);

// Saves the valid part as a complete recording and removes the .part file afterwards.
// Returns the new path, or an empty string on error.
QString recoverRecording(const QString &partPath, QString *error);

// Storage needed for a fully loaded bus.
qint64 requiredBytes(qint32 baudRate, double hours);

quint32 crc32(const QByteArray &data);

} // namespace civ

Q_DECLARE_METATYPE(civ::RecordingInfo)
