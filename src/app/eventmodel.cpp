#include "app/eventmodel.h"

#include "app/eventtext.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QLocale>
#include <QPalette>

namespace civ {

void EventModel::setTimeBase(const TimeBase &base)
{
    m_base = base;
}

void EventModel::setExpandedUncertainty(double ms)
{
    m_expandedMs = ms;
    if (rowCount() > 0)
        emit dataChanged(index(0, Time), index(rowCount() - 1, Time));
}

void EventModel::setLimit(int limit)
{
    m_limit = limit;
    trim();
}

void EventModel::append(const BusEvents &events)
{
    if (events.isEmpty())
        return;
    const int first = rowCount();
    beginInsertRows({}, first, first + int(events.size()) - 1);
    m_events.insert(m_events.end(), events.begin(), events.end());
    endInsertRows();
    trim();
}

void EventModel::trim()
{
    const int surplus = rowCount() - m_limit;
    if (m_limit <= 0 || surplus <= 0)
        return;
    beginRemoveRows({}, 0, surplus - 1);
    m_events.erase(m_events.begin(), m_events.begin() + surplus);
    endRemoveRows();
}

void EventModel::clear()
{
    beginResetModel();
    m_events.clear();
    endResetModel();
}

int EventModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_events.size());
}

int EventModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QString EventModel::timeText(const BusEvent &event) const
{
    const qint64 relativeNs = event.startNs - m_base.startNs;
    if (m_expandedMs <= 0) {
        return m_base.startUtc.addMSecs(relativeNs / 1000000)
            .toLocalTime()
            .toString(QStringLiteral("HH:mm:ss"));
    }
    return QStringLiteral("%1%2").arg(relativeNs < 0 ? "" : "+",
                                      QLocale().toString(relativeNs / 1e9, 'f', 3));
}

QVariant EventModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const BusEvent &event = m_events[size_t(index.row())];

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case Time: return timeText(event);
        case Port: return m_port;
        case Route: return EventText::route(event);
        case Raw: return QString::fromLatin1(event.data.toHex(' ')).toUpper();
        case Decoded: return EventText::decoded(event);
        case Evaluation: return EventText::evaluation(event, m_controller);
        }
        break;
    case Qt::ToolTipRole:
        if (index.column() == Raw || index.column() == Evaluation)
            return data(index, Qt::DisplayRole);
        break;
    case Qt::FontRole:
        if (index.column() == Time || index.column() == Route || index.column() == Raw)
            return QFontDatabase::systemFont(QFontDatabase::FixedFont);
        break;
    case Qt::ForegroundRole:
        if (index.column() == Evaluation) {
            const bool dark = QGuiApplication::palette().color(QPalette::Base).lightness() < 128;
            switch (EventText::severity(event, m_controller)) {
            case Severity::Ok: return QColor(dark ? "#86EFAC" : "#14532D");
            case Severity::Warning: return QColor(dark ? "#FCD34D" : "#92400E");
            case Severity::Error: return QColor(dark ? "#FCA5A5" : "#991B1B");
            case Severity::Info: break;
            }
        }
        break;
    }
    return {};
}

QVariant EventModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
        return {};
    switch (section) {
    case Time: return tr("Time");
    case Port: return tr("Port");
    case Route: return tr("From → To");
    case Raw: return tr("Raw bytes");
    case Decoded: return tr("Decoded");
    case Evaluation: return tr("Evaluation");
    }
    return {};
}

void EventFilter::setMode(Mode mode)
{
    m_mode = mode;
    invalidateFilter();
}

void EventFilter::setAddress(int address)
{
    m_address = address;
    invalidateFilter();
}

bool EventFilter::filterAcceptsRow(int row, const QModelIndex &) const
{
    const auto *model = static_cast<const EventModel *>(sourceModel());
    const BusEvent &event = model->event(row);
    const bool frame = event.type == BusEvent::Type::Frame;
    if (m_address >= 0 && !(frame && (event.from() == m_address || event.to() == m_address)))
        return false;
    switch (m_mode) {
    case Mode::All: return true;
    case Mode::ErrorsOnly: {
        const Severity severity = EventText::severity(event, model->controllerAddress());
        return severity == Severity::Error || severity == Severity::Warning;
    }
    case Mode::ForeignOnly:
        return frame
            && classifyFrame(event, model->controllerAddress()) != FrameOrigin::ToController;
    }
    return true;
}

} // namespace civ
