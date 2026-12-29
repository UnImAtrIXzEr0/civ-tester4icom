#include "core/recording.h"

#include "core/about.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStorageInfo>

#include <array>

#ifdef Q_OS_WIN
#include <io.h>
#else
#include <unistd.h>
#endif

namespace civ {

namespace {

const QByteArray kSignature = "civ-tester4icom-recording\t1\n";
const QString kPartSuffix = QStringLiteral(".part");

struct TypeLetter { BusEvent::Type type; char letter; };
constexpr TypeLetter kTypeLetters[] = {
    { BusEvent::Type::Frame, 'F' },
    { BusEvent::Type::Discarded, 'D' },
    { BusEvent::Type::Jammer, 'J' },
    { BusEvent::Type::SentSelfTest, 'S' },
    { BusEvent::Type::SentJammer, 'K' },
    { BusEvent::Type::Collision, 'C' },
    { BusEvent::Type::SelfTestResult, 'T' },
    { BusEvent::Type::ConnectionLost, 'L' },
    { BusEvent::Type::ConnectionRestored, 'R' },
    { BusEvent::Type::Note, 'N' },
};

QByteArray escape(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    bytes.replace('\\', "\\\\").replace('\t', "\\t").replace('\n', "\\n").replace('\r', "\\r");
    return bytes;
}

QString unescape(const QByteArray &bytes)
{
    QByteArray out;
    for (int i = 0; i < bytes.size(); ++i) {
        if (bytes[i] != '\\' || i + 1 == bytes.size()) {
            out.append(bytes[i]);
            continue;
        }
        switch (bytes[++i]) {
        case 't': out.append('\t'); break;
        case 'n': out.append('\n'); break;
        case 'r': out.append('\r'); break;
        default: out.append(bytes[i]);
        }
    }
    return QString::fromUtf8(out);
}

QByteArray compactJson(const QJsonObject &json)
{
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

QByteArray encode(const BusEvent &event, qint64 originNs)
{
    char letter = '?';
    for (const TypeLetter &entry : kTypeLetters) {
        if (entry.type == event.type)
            letter = entry.letter;
    }
    QByteArray line(1, letter);
    line += '\t' + QByteArray::number(event.startNs - originNs);
    line += '\t' + QByteArray::number(event.endNs - originNs);
    line += '\t' + QByteArray::number(int(event.reason));
    line += '\t' + event.data.toHex();
    line += '\t' + escape(event.text) + '\n';
    return line;
}

bool decode(const QList<QByteArray> &fields, BusEvent *event)
{
    if (fields.size() != 6 || fields[0].size() != 1)
        return false;
    for (const TypeLetter &entry : kTypeLetters) {
        if (entry.letter != fields[0][0])
            continue;
        const int reason = fields[3].toInt();
        if (reason < 0 || reason >= kDiscardReasonCount)
            return false;
        event->type = entry.type;
        event->startNs = fields[1].toLongLong();
        event->endNs = fields[2].toLongLong();
        event->reason = DiscardReason(reason);
        event->data = QByteArray::fromHex(fields[4]);
        event->text = unescape(fields[5]);
        return true;
    }
    return false;
}

QByteArray blockMark(quint64 block, quint64 events, const QByteArray &content)
{
    return "B\t" + QByteArray::number(block) + '\t' + QByteArray::number(events) + '\t'
        + QByteArray::number(crc32(content), 16) + '\n';
}

QByteArray endRecord(qint64 endNs, const QString &reason, quint64 events, const Counters &counters)
{
    return "E\t" + QByteArray::number(endNs) + '\t' + escape(reason) + '\t'
        + QByteArray::number(events) + '\t' + compactJson(counters.toJson()) + '\n';
}

// Forces the data from the caches of the program and the operating system to the medium.
bool syncToMedium(QFile &file)
{
    if (!file.flush())
        return false;
#ifdef Q_OS_WIN
    return ::_commit(file.handle()) == 0;
#else
    return ::fsync(file.handle()) == 0;
#endif
}

QString lockPath(const QString &partPath)
{
    return partPath + QStringLiteral(".lock");
}

} // namespace

quint32 crc32(const QByteArray &data)
{
    static const auto table = [] {
        std::array<quint32, 256> t {};
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    quint32 crc = 0xFFFFFFFFu;
    for (char c : data)
        crc = table[(crc ^ static_cast<quint8>(c)) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

qint64 requiredBytes(qint32 baudRate, double hours)
{
    // Worst case: only shortest frames (6 bytes on the bus, up to about 60 bytes in the file).
    return qint64(baudRate / 10.0 * 10.0 * 3600.0 * hours);
}

QJsonObject RecordingInfo::toJson() const
{
    return {
        { "program", programName() },
        { "version", programVersion() },
        { "startedUtc", startedUtc.toString(Qt::ISODateWithMs) },
        { "port", port },
        { "adapter", adapter },
        { "baudRate", baudRate },
        { "controllerAddress", controllerAddress },
    };
}

RecordingInfo RecordingInfo::fromJson(const QJsonObject &json)
{
    RecordingInfo info;
    info.startedUtc = QDateTime::fromString(json["startedUtc"].toString(), Qt::ISODateWithMs);
    info.port = json["port"].toString();
    info.adapter = json["adapter"].toString();
    info.baudRate = json["baudRate"].toInt(19200);
    info.controllerAddress = quint8(json["controllerAddress"].toInt(kDefaultController));
    return info;
}

Recorder::Recorder(QObject *parent)
    : QObject(parent)
    , freeBytes([](const QString &path) {
        return QStorageInfo(QFileInfo(path).absolutePath()).bytesAvailable();
    })
    , m_blockTimer(this)
{
    connect(&m_blockTimer, &QTimer::timeout, this, &Recorder::writeBlock);
}

Recorder::~Recorder()
{
    if (m_file)
        end(tr("Program ended"), m_lastNs);
}

void Recorder::start(const RecordingInfo &info, const QString &path)
{
    if (m_file)
        return;
    QDir().mkpath(QFileInfo(path).absolutePath());

    if (freeBytes(path) < kStopBytes) {
        emit failed(tr("Less than 200 MB of storage space available. The recording was not "
                       "started."));
        return;
    }
    const QString partPath = path + kPartSuffix;
    if (QFile::exists(path)) {
        emit failed(tr("%1 already exists and is not overwritten.").arg(path));
        return;
    }
    m_lock = std::make_unique<QLockFile>(lockPath(partPath));
    m_lock->setStaleLockTime(0);
    m_lock->tryLock(0);

    m_file = std::make_unique<QFile>(partPath);
    if (!m_file->open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        const QString error = m_file->errorString();
        m_file.reset();
        m_lock.reset();
        emit failed(tr("The recording could not be created: %1").arg(error));
        return;
    }

    m_info = info;
    m_finalPath = path;
    m_block = 0;
    m_events = 0;
    m_counters = {};
    m_lastNs = info.startNs;
    m_warned = false;
    m_buffer = kSignature + "H\t" + compactJson(info.toJson()) + '\n';
    writeBlock();
    if (!m_file)
        return;
    m_blockTimer.start(kBlockIntervalMs);
    emit started(path);
}

void Recorder::append(const BusEvents &events)
{
    if (!m_file)
        return;
    for (const BusEvent &event : events) {
        // Events that began before the recording are complete in the monitor, but not part of it.
        if (event.startNs < m_info.startNs)
            continue;
        m_buffer += encode(event, m_info.startNs);
        m_counters.add(event, m_info.controllerAddress);
        ++m_events;
        m_lastNs = qMax(m_lastNs, event.endNs);
    }
    if (m_buffer.size() >= kBlockBytes)
        writeBlock();
}

void Recorder::stop(const QString &reason, qint64 nowNs)
{
    if (m_file)
        end(reason, nowNs);
}

void Recorder::writeBlock()
{
    if (!m_file || m_buffer.isEmpty())
        return;
    m_buffer += blockMark(++m_block, m_events, m_buffer);
    if (m_file->write(m_buffer) != m_buffer.size() || !syncToMedium(*m_file)) {
        abandon(m_file->errorString());
        return;
    }
    m_buffer.clear();
    emit progress(m_events, m_file->size());

    if (!m_blockTimer.isActive())
        return; // first or last block
    const qint64 available = freeBytes(m_finalPath);
    if (available < kStopBytes) {
        end(tr("Recording ended: storage space exhausted"), m_lastNs);
    } else if (available < kWarnBytes && !m_warned) {
        m_warned = true;
        emit warning(tr("Less than 1 GB of storage space available. Below 200 MB the recording "
                        "is ended."));
    }
}

void Recorder::end(const QString &reason, qint64 endNs)
{
    m_blockTimer.stop();
    m_buffer += endRecord(endNs - m_info.startNs, reason, m_events, m_counters);
    writeBlock();
    if (!m_file)
        return;
    m_file->close();
    QString path = m_finalPath;
    if (!m_file->rename(m_finalPath))
        path += kPartSuffix;
    m_file.reset();
    m_lock.reset();
    emit stopped(path, reason, m_counters);
}

void Recorder::abandon(const QString &error)
{
    // What has been written so far stays on the medium and can be saved at the next start.
    m_blockTimer.stop();
    m_buffer.clear();
    m_file.reset();
    m_lock.reset();
    emit failed(tr("Writing the recording failed: %1. Everything up to the last block is kept "
                   "and can be saved at the next program start.").arg(error));
}

bool readRecording(const QString &path, Recording *recording, QString *error)
{
    *recording = {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = file.errorString();
        return false;
    }
    QByteArray content = file.readLine();
    if (content != kSignature) {
        *error = Recorder::tr("The file is not a recording of this program.");
        return false;
    }

    // Records are accepted block by block, once the checksum has been verified.
    QVector<QByteArray> lines;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        if (!line.endsWith('\n'))
            break;
        if (!line.startsWith("B\t")) {
            content += line;
            lines.append(line.chopped(1));
            continue;
        }
        const QList<QByteArray> mark = line.chopped(1).split('\t');
        if (mark.size() != 4 || mark[3].toUInt(nullptr, 16) != crc32(content))
            break;
        for (const QByteArray &record : std::as_const(lines)) {
            const QList<QByteArray> fields = record.split('\t');
            BusEvent event;
            if (fields[0] == "H" && fields.size() == 2) {
                recording->info
                    = RecordingInfo::fromJson(QJsonDocument::fromJson(fields[1]).object());
            } else if (fields[0] == "E" && fields.size() == 5) {
                recording->complete = true;
                recording->endNs = fields[1].toLongLong();
                recording->endReason = unescape(fields[2]);
                recording->endCounters = QJsonDocument::fromJson(fields[4]).object();
            } else if (decode(fields, &event)) {
                recording->counters.add(event, recording->info.controllerAddress);
                recording->events.append(event);
                recording->endNs = qMax(recording->endNs, event.endNs);
            } else {
                *error = Recorder::tr("The recording contains an unknown record.");
                return false;
            }
        }
        recording->validBytes = file.pos();
        content.clear();
        lines.clear();
    }
    recording->damaged = recording->validBytes != file.size();
    if (recording->validBytes == 0) {
        *error = Recorder::tr("The recording contains no complete block.");
        return false;
    }
    return true;
}

QStringList findIncompleteRecordings(const QString &folder)
{
    QStringList result;
    const QDir dir(folder);
    const auto names = dir.entryList({ QStringLiteral("*.civrec") + kPartSuffix }, QDir::Files);
    for (const QString &name : names) {
        const QString path = dir.absoluteFilePath(name);
        QLockFile lock(lockPath(path));
        lock.setStaleLockTime(0);
        if (lock.tryLock(0)) // fails while another instance is recording
            result.append(path);
    }
    return result;
}

QString recoverRecording(const QString &partPath, QString *error)
{
    Recording source;
    if (!readRecording(partPath, &source, error))
        return {};

    const QString base = partPath.chopped(kPartSuffix.size() + int(qstrlen(".civrec")));
    QString path = base + QStringLiteral("_recovered.civrec");
    for (int i = 2; QFile::exists(path); ++i)
        path = QStringLiteral("%1_recovered%2.civrec").arg(base).arg(i);

    QFile in(partPath);
    QFile out(path);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        *error = in.isOpen() ? out.errorString() : in.errorString();
        return {};
    }
    bool ok = true;
    for (qint64 left = source.validBytes; ok && left > 0;) {
        const QByteArray part = in.read(qMin<qint64>(left, 1 << 20));
        ok = !part.isEmpty() && out.write(part) == part.size();
        left -= part.size();
    }
    if (!source.complete) {
        const QByteArray end = endRecord(source.endNs,
                                         Recorder::tr("Saved after an unexpected end"),
                                         source.counters.events, source.counters);
        ok = ok && out.write(end + blockMark(0, source.counters.events, end)) > 0;
    }
    ok = ok && syncToMedium(out);
    out.close();
    in.close();

    // The original is removed only after the copy has been read back successfully.
    Recording copy;
    if (!ok || !readRecording(path, &copy, error) || !copy.complete || copy.damaged
        || !(copy.counters == source.counters)) {
        if (error->isEmpty())
            *error = Recorder::tr("The copy could not be verified.");
        QFile::remove(path);
        return {};
    }
    QFile::remove(partPath);
    return path;
}

} // namespace civ
