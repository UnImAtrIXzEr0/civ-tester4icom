#pragma once

#include "app/eventmodel.h"
#include "core/counters.h"

#include <QWidget>

#include <bitset>

class QComboBox;
class QLabel;
class QTableView;

namespace civ {

// Key figures, filters and event list; used for the running bus and for loaded recordings.
class MonitorView : public QWidget
{
    Q_OBJECT

public:
    explicit MonitorView(bool live, QWidget *parent = nullptr);

    EventModel *model() const { return m_model; }
    void append(const BusEvents &events);
    void clear();
    void setCounters(const Counters &counters);
    void setExpandedUncertainty(double ms);

private:
    struct Tile { QLabel *value; QLabel *detail; };
    Tile addTile(class QLayout *layout, const QString &title);
    void updateConflict(const Counters &counters);

    EventModel *m_model;
    EventFilter *m_filter;
    QTableView *m_table;
    QComboBox *m_address;
    QLabel *m_timeNote;
    QLabel *m_conflict;
    Tile m_frames;
    Tile m_foreign;
    Tile m_discarded;
    Tile m_collisions;
    Tile m_losses;
    bool m_follow = true;    // keep the newest entry visible
    std::bitset<256> m_seen; // addresses seen on the bus
};

} // namespace civ
