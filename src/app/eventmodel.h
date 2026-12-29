#pragma once

#include "core/busevent.h"

#include <QAbstractTableModel>
#include <QDateTime>
#include <QSortFilterProxyModel>

#include <deque>

namespace civ {

// Relation between the monotonic clock and the time of day.
struct TimeBase
{
    qint64 startNs = 0;
    QDateTime startUtc;
};

// The last events for display. Only a view: counters and recordings do not depend on it.
class EventModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { Time, Port, Route, Raw, Decoded, Evaluation, ColumnCount };

    using QAbstractTableModel::QAbstractTableModel;

    void setTimeBase(const TimeBase &base);
    void setPort(const QString &port) { m_port = port; }
    void setControllerAddress(quint8 address) { m_controller = address; }
    quint8 controllerAddress() const { return m_controller; }
    // Without a known uncertainty only the time of day in whole seconds is shown.
    void setExpandedUncertainty(double ms);
    void setLimit(int limit); // 0: unlimited

    void append(const BusEvents &events);
    void clear();
    const BusEvent &event(int row) const { return m_events[size_t(row)]; }

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QString timeText(const BusEvent &event) const;
    void trim();

    std::deque<BusEvent> m_events;
    TimeBase m_base;
    QString m_port;
    quint8 m_controller = kDefaultController;
    double m_expandedMs = 0;
    int m_limit = 5000;
};

class EventFilter : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    enum class Mode { All, ErrorsOnly, ForeignOnly };

    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setMode(Mode mode);
    void setAddress(int address); // -1: all

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;

private:
    Mode m_mode = Mode::All;
    int m_address = -1;
};

} // namespace civ
