#include "app/monitorview.h"

#include "app/eventtext.h"
#include "core/uncertainty.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QRadioButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QTableView>
#include <QVBoxLayout>

namespace civ {

MonitorView::MonitorView(bool live, QWidget *parent)
    : QWidget(parent)
    , m_model(new EventModel(this))
    , m_filter(new EventFilter(this))
{
    m_filter->setSourceModel(m_model);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins({});

    auto *tiles = new QHBoxLayout;
    m_frames = addTile(tiles, tr("Frames"));
    m_foreign = addTile(tiles, tr("Foreign frames"));
    m_discarded = addTile(tiles, tr("Discarded frames"));
    m_collisions = addTile(tiles, tr("Collisions"));
    m_losses = addTile(tiles, tr("Connection losses"));
    layout->addLayout(tiles);

    m_conflict = new QLabel;
    m_conflict->setWordWrap(true);
    m_conflict->setFrameShape(QFrame::StyledPanel);
    m_conflict->hide();
    layout->addWidget(m_conflict);

    auto *bar = new QHBoxLayout;
    bar->addWidget(new QLabel(QStringLiteral("<b>%1</b>").arg(tr("Bus monitor"))));
    auto *modes = new QButtonGroup(this);
    const auto addMode = [&](const QString &text, EventFilter::Mode mode) {
        auto *button = new QRadioButton(text);
        button->setChecked(mode == EventFilter::Mode::All);
        modes->addButton(button);
        bar->addWidget(button);
        connect(button, &QRadioButton::toggled, this, [=](bool on) {
            if (on)
                m_filter->setMode(mode);
        });
    };
    addMode(tr("All"), EventFilter::Mode::All);
    addMode(tr("Errors only"), EventFilter::Mode::ErrorsOnly);
    addMode(tr("Foreign only"), EventFilter::Mode::ForeignOnly);

    m_address = new QComboBox;
    m_address->addItem(tr("All addresses"), -1);
    m_address->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_address, &QComboBox::currentIndexChanged, this,
            [this] { m_filter->setAddress(m_address->currentData().toInt()); });
    bar->addWidget(m_address);

    if (live) {
        auto *limit = new QSpinBox;
        limit->setRange(100, 200000);
        limit->setSingleStep(1000);
        limit->setValue(5000);
        limit->setPrefix(tr("Last "));
        limit->setToolTip(tr("Number of entries shown. Counters and recording always cover "
                             "everything."));
        connect(limit, &QSpinBox::valueChanged, m_model, &EventModel::setLimit);
        bar->addWidget(limit);
    } else {
        m_model->setLimit(0);
    }
    bar->addStretch();
    m_timeNote = new QLabel;
    bar->addWidget(m_timeNote);
    layout->addLayout(bar);

    m_table = new QTableView;
    m_table->setModel(m_filter);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_table->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 8);
    m_table->horizontalHeader()->setStretchLastSection(true);
    const int widths[] = { 110, 90, 110, 380, 120 };
    for (int column = 0; column < 5; ++column)
        m_table->setColumnWidth(column, widths[column]);
    layout->addWidget(m_table, 1);

    // Follow new entries until the user scrolls away from the end of the list.
    if (live) {
        QScrollBar *scrollBar = m_table->verticalScrollBar();
        connect(scrollBar, &QScrollBar::rangeChanged, this, [=](int, int maximum) {
            if (m_follow)
                scrollBar->setValue(maximum);
        });
        connect(scrollBar, &QScrollBar::valueChanged, this, [=](int value) {
            const bool atEnd = value >= scrollBar->maximum();
            if (atEnd || scrollBar->isSliderDown() || m_table->underMouse() || m_table->hasFocus())
                m_follow = atEnd;
        });
    }

    setExpandedUncertainty(0);
    setCounters({});
}

MonitorView::Tile MonitorView::addTile(QLayout *layout, const QString &title)
{
    auto *frame = new QFrame;
    frame->setFrameShape(QFrame::StyledPanel);
    auto *box = new QVBoxLayout(frame);
    box->setSpacing(1);
    box->addWidget(new QLabel(title));
    Tile tile { new QLabel, new QLabel };
    QFont font = tile.value->font();
    font.setPointSizeF(font.pointSizeF() * 1.7);
    font.setBold(true);
    tile.value->setFont(font);
    box->addWidget(tile.value);
    box->addWidget(tile.detail);
    layout->addWidget(frame);
    return tile;
}

void MonitorView::append(const BusEvents &events)
{
    for (const BusEvent &event : events) {
        if (event.type != BusEvent::Type::Frame)
            continue;
        for (quint8 address : { event.from(), event.to() }) {
            if (address == 0 || m_seen[address])
                continue;
            m_seen[address] = true;
            int position = 1;
            while (position < m_address->count() && m_address->itemData(position).toInt() < address)
                ++position;
            m_address->insertItem(position, tr("Address %1").arg(EventText::address(address)),
                                  int(address));
        }
    }
    m_model->append(events);
}

void MonitorView::clear()
{
    m_model->clear();
    m_seen.reset();
    m_address->setCurrentIndex(0);
    while (m_address->count() > 1)
        m_address->removeItem(1);
    setCounters({});
}

void MonitorView::setCounters(const Counters &counters)
{
    const QLocale locale;
    const auto number = [&](quint64 value) { return locale.toString(value); };
    m_frames.value->setText(number(counters.frames));
    m_frames.detail->setText(tr("%1 broadcasts").arg(number(counters.broadcasts)));
    m_foreign.value->setText(number(counters.foreign + counters.addressConflicts));
    m_foreign.detail->setText(tr("%1 to our address").arg(number(counters.unrequested)));
    m_discarded.value->setText(number(counters.discarded()));
    m_discarded.detail->setText(
        tr("%1 without FD, %2 outside a frame")
            .arg(number(counters.discardedByReason[size_t(DiscardReason::MissingEnd)]),
                 number(counters.discardedByReason[size_t(DiscardReason::Garbage)])));
    m_collisions.value->setText(number(counters.collisions));
    m_collisions.detail->setText(tr("%1 FC signals from others").arg(number(counters.jammers)));
    m_losses.value->setText(number(counters.connectionLosses));
    m_losses.detail->setText(tr("%1 self-test patterns sent")
                                 .arg(number(counters.selfTestPatterns)));
    updateConflict(counters);
}

void MonitorView::updateConflict(const Counters &counters)
{
    m_conflict->setVisible(counters.addressConflicts > 0);
    if (counters.addressConflicts == 0)
        return;
    QString suggestion = tr("No free address in the range E1h to EFh.");
    for (int address = 0xE1; address <= 0xEF; ++address) {
        if (!m_seen[size_t(address)]) {
            suggestion = tr("Address %1 has not been seen on the bus so far.")
                             .arg(EventText::address(quint8(address)));
            break;
        }
    }
    m_conflict->setText(tr("⚠ Another participant also uses the controller address %1. %2")
                            .arg(EventText::address(m_model->controllerAddress()), suggestion));
}

void MonitorView::setExpandedUncertainty(double ms)
{
    m_model->setExpandedUncertainty(ms);
    m_timeNote->setText(ms > 0
                            ? tr("Times in s since connecting or start of recording · %1")
                                  .arg(formatUncertainty(ms))
                            : tr("Time of day · measurement uncertainty unknown, run the "
                                 "self-test"));
}

} // namespace civ
