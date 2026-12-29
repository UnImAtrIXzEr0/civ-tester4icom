#include "app/mainwindow.h"

#include "app/monitorview.h"
#include "core/about.h"
#include "core/uncertainty.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStorageInfo>
#include <QVBoxLayout>

namespace civ {

namespace {

QString selfTestSummary(const SelfTestResult &r)
{
    const QLocale locale;
    const auto ms = [&](double value) { return locale.toString(value, 'f', 2) + " ms"; };
    const auto tr = [](const char *text) { return MainWindow::tr(text); };

    switch (r.status) {
    case SelfTestResult::Status::Ok: break;
    case SelfTestResult::Status::NoEcho:
        return tr("✗ <b>No echo.</b> Nothing that was sent came back. Check the wiring, or the "
                  "adapter has no echo. The uncertainty cannot be measured this way.");
    case SelfTestResult::Status::ByteTimeMismatch:
        return tr("✗ <b>Baud rate does not match.</b> Measured byte time %1, expected %2. Either "
                  "another baud rate is set on the bus, or the echo is generated in the adapter.")
            .arg(ms(r.measuredByteTimeMs), ms(r.nominalByteTimeMs));
    case SelfTestResult::Status::TooManyErrors:
        return tr("✗ <b>Not possible.</b> The bus is too busy or there are too many collisions "
                  "(%1). Repeat the test.").arg(r.collisions);
    case SelfTestResult::Status::Aborted:
        return tr("✗ <b>Aborted.</b>");
    }

    const auto row = [](const QString &name, const QString &value) {
        return QStringLiteral("<tr><td style='padding-right:14px'>%1</td><td><b>%2</b></td></tr>")
            .arg(name, value);
    };
    QString text = QStringLiteral("<table>");
    text += row(tr("Result"), tr("✓ echo present"));
    text += row(tr("Fixed latency (min.)"), ms(r.fixedLatencyMs));
    text += row(tr("Jitter (type A, s)"), ms(r.jitterMs));
    text += row(tr("Quantisation (type B)"),
                r.gridMs > 0 ? tr("%1 ms grid").arg(locale.toString(r.gridMs))
                             : tr("no grid detected"));
    text += row(tr("U"), formatUncertainty(r.expandedMs));
    text += row(tr("Probes"), tr("%1, collisions: %2").arg(r.samples).arg(r.collisions));
    text += row(tr("Last run"), locale.toString(QTime::currentTime(), QLocale::ShortFormat));
    text += QStringLiteral("</table>");
    if (r.latencyTimerMs > 1) {
        text += tr("<p>Note: the FTDI latency timer is set to %1 ms. 1 ms is recommended.</p>")
                    .arg(r.latencyTimerMs);
    }
    return text;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_session(new BusSession(m_clock))
    , m_recorder(new Recorder)
{
    buildUi();

    // Serial traffic and recording run independently of the user interface.
    m_session->moveToThread(&m_ioThread);
    m_recorder->moveToThread(&m_recorderThread);
    connect(&m_ioThread, &QThread::finished, m_session, &QObject::deleteLater);
    connect(&m_recorderThread, &QThread::finished, m_recorder, &QObject::deleteLater);
    connect(m_session, &BusSession::events, m_recorder, &Recorder::append);

    connect(m_session, &BusSession::events, this,
            [this](const BusEvents &events) { m_monitor->append(events); });
    connect(m_session, &BusSession::countersChanged, this,
            [this](const Counters &counters) { m_monitor->setCounters(counters); });
    connect(m_session, &BusSession::stateChanged, this, &MainWindow::onStateChanged);
    connect(m_session, &BusSession::openFailed, this, [this](const QString &error) {
        updateControls();
        QMessageBox::warning(this, tr("Connection failed"), error);
    });
    connect(m_session, &BusSession::selfTestProgress, this, [this](int done, int total) {
        m_selfTestRunning = true;
        m_selfTestText->setText(tr("Running: %1 of %2 probes").arg(done).arg(total));
        updateControls();
    });
    connect(m_session, &BusSession::selfTestFinished, this, &MainWindow::onSelfTestFinished);

    connect(m_recorder, &Recorder::started, this, [this](const QString &path) {
        m_recording = true;
        m_recordingLabel->setText(tr("Recording to %1").arg(QFileInfo(path).fileName()));
        if (!m_sleepInhibitor.acquire()) {
            statusBar()->showMessage(tr("System sleep could not be prevented. Switch it off for "
                                        "long recordings."), 15000);
        }
        updateControls();
    });
    connect(m_recorder, &Recorder::progress, this, [this](quint64 events, qint64 bytes) {
        if (m_recording) {
            m_recordingLabel->setText(tr("● Recording: %1 entries, %2")
                                          .arg(QLocale().toString(events),
                                               QLocale().formattedDataSize(bytes)));
        }
    });
    connect(m_recorder, &Recorder::warning, this,
            [this](const QString &text) { statusBar()->showMessage("⚠ " + text); });
    connect(m_recorder, &Recorder::stopped, this,
            [this](const QString &path, const QString &reason, const Counters &counters) {
                onRecordingEnded();
                m_recordingLabel->setText(
                    tr("Saved: %1 (%2 entries, %3 frames)")
                        .arg(QFileInfo(path).fileName(), QLocale().toString(counters.events),
                             QLocale().toString(counters.frames)));
                m_recordingLabel->setToolTip(path + "\n" + reason);
                statusBar()->showMessage(reason, 15000);
            });
    connect(m_recorder, &Recorder::failed, this, [this](const QString &error) {
        onRecordingEnded();
        m_recordingLabel->setText(tr("✗ Not recording"));
        QMessageBox::warning(this, tr("Recording"), error);
    });

    m_ioThread.start(QThread::TimeCriticalPriority);
    m_recorderThread.start();
    refreshPorts();
    updateControls();
}

MainWindow::~MainWindow()
{
    // Close the port first, so that the last events still reach the recorder.
    QMetaObject::invokeMethod(m_session, &BusSession::close, Qt::BlockingQueuedConnection);
    m_ioThread.quit();
    m_ioThread.wait();
    const qint64 nowNs = m_clock.nowNs();
    QMetaObject::invokeMethod(
        m_recorder, [this, nowNs] { m_recorder->stop(tr("Program closed"), nowNs); },
        Qt::BlockingQueuedConnection);
    m_recorderThread.quit();
    m_recorderThread.wait();
}

QString MainWindow::recordingFolder()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath(QStringLiteral("civ-tester4icom/recordings"));
}

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("%1 %2").arg(programName(), programVersion()));
    resize(1200, 780);

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(tr("&Open recording…"), this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Open recording"), recordingFolder(),
            tr("Recordings (*.civrec *.civrec.part)"));
        if (!path.isEmpty())
            openRecording(path);
    });
    fileMenu->addSeparator();
    fileMenu->addAction(tr("&Quit"), this, &QWidget::close);
    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("&About"), this, &MainWindow::showAbout);

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);

    auto *connection = new QHBoxLayout;
    m_portBox = new QComboBox;
    m_portBox->setEditable(true); // e.g. /dev/rfcomm0
    m_portBox->setMinimumWidth(320);
    m_refreshButton = new QPushButton(tr("Refresh"));
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    m_baudBox = new QComboBox;
    for (qint32 rate : { 1200, 4800, 9600, 19200, 38400, 57600, 115200 })
        m_baudBox->addItem(tr("%1 Bd").arg(rate), rate);
    m_baudBox->setCurrentIndex(m_baudBox->findData(19200));
    m_connectButton = new QPushButton;
    connect(m_connectButton, &QPushButton::clicked, this, &MainWindow::toggleConnection);
    m_stateLabel = new QLabel(tr("Not connected"));
    connection->addWidget(new QLabel(tr("Port")));
    connection->addWidget(m_portBox);
    connection->addWidget(m_refreshButton);
    connection->addWidget(m_baudBox);
    connection->addWidget(m_connectButton);
    connection->addWidget(m_stateLabel, 1);
    layout->addLayout(connection);

    auto *panels = new QHBoxLayout;
    auto *selfTestBox = new QGroupBox(tr("Adapter self-test"));
    auto *selfTestLayout = new QVBoxLayout(selfTestBox);
    auto *selfTestBar = new QHBoxLayout;
    m_selfTestButton = new QPushButton(tr("Start self-test"));
    m_selfTestButton->setToolTip(tr("Sends 480 harmless bytes while the bus is idle. They never "
                                    "form a CI-V command."));
    connect(m_selfTestButton, &QPushButton::clicked, m_session, &BusSession::startSelfTest);
    m_repeatBox = new QCheckBox(tr("Repeat every 30 min"));
    m_repeatBox->setChecked(true);
    connect(m_repeatBox, &QCheckBox::toggled, m_session,
            [session = m_session](bool on) { session->setSelfTestInterval(on ? 30 : 0); });
    selfTestBar->addWidget(m_selfTestButton);
    selfTestBar->addWidget(m_repeatBox);
    selfTestBar->addStretch();
    m_selfTestText = new QLabel(tr("Not run yet"));
    m_selfTestText->setWordWrap(true);
    m_selfTestText->setTextFormat(Qt::RichText);
    selfTestLayout->addLayout(selfTestBar);
    selfTestLayout->addWidget(m_selfTestText, 1, Qt::AlignTop);
    panels->addWidget(selfTestBox, 1);

    auto *recordingBox = new QGroupBox(tr("Recording"));
    auto *recordingLayout = new QVBoxLayout(recordingBox);
    auto *recordingBar = new QHBoxLayout;
    m_recordButton = new QPushButton;
    connect(m_recordButton, &QPushButton::clicked, this, &MainWindow::toggleRecording);
    m_duration = new QDoubleSpinBox;
    m_duration->setRange(0.5, 720);
    m_duration->setDecimals(1);
    m_duration->setValue(5);
    m_duration->setSuffix(tr(" h planned"));
    m_duration->setToolTip(tr("Only used to check the storage space before the start. The "
                              "recording runs until you stop it."));
    recordingBar->addWidget(m_recordButton);
    recordingBar->addWidget(m_duration);
    recordingBar->addStretch();
    m_recordingLabel = new QLabel(tr("Not recording"));
    m_recordingLabel->setWordWrap(true);
    auto *folderLabel = new QLabel(tr("Folder: %1").arg(QDir::toNativeSeparators(recordingFolder())));
    folderLabel->setWordWrap(true);
    folderLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    recordingLayout->addLayout(recordingBar);
    recordingLayout->addWidget(m_recordingLabel);
    recordingLayout->addWidget(folderLabel);
    recordingLayout->addStretch();
    panels->addWidget(recordingBox, 1);
    layout->addLayout(panels);

    m_monitor = new MonitorView(true);
    layout->addWidget(m_monitor, 1);
    setCentralWidget(central);
    statusBar();
}

void MainWindow::refreshPorts()
{
    const QString current = m_portBox->currentText();
    m_portBox->clear();
    const auto ports = availablePorts();
    for (const PortInfo &port : ports)
        m_portBox->addItem(port.label(), port.location);
    const int index = m_portBox->findText(current);
    if (index >= 0)
        m_portBox->setCurrentIndex(index);
    if (ports.isEmpty())
        statusBar()->showMessage(tr("No serial port found. Plug in the adapter and refresh."), 8000);
}

void MainWindow::toggleConnection()
{
    if (m_state != BusSession::State::Disconnected) {
        QMetaObject::invokeMethod(m_session, &BusSession::close);
        return;
    }
    // Selected entry or a path typed in by hand.
    const int index = m_portBox->findText(m_portBox->currentText());
    const QString location
        = index >= 0 ? m_portBox->itemData(index).toString() : m_portBox->currentText().trimmed();
    if (location.isEmpty()) {
        statusBar()->showMessage(tr("Select a port first."), 5000);
        return;
    }
    m_port = portInfoFor(location);
    m_baudRate = m_baudBox->currentData().toInt();
    m_monitor->clear();
    m_monitor->setExpandedUncertainty(0);
    m_monitor->model()->setTimeBase({ m_clock.nowNs(), QDateTime::currentDateTimeUtc() });
    m_monitor->model()->setPort(m_port.name);
    m_selfTestText->setText(tr("Not run yet"));
    m_connectButton->setEnabled(false);
    QMetaObject::invokeMethod(m_session, [session = m_session, port = m_port, baud = m_baudRate] {
        session->open(port, baud);
    });
}

void MainWindow::onStateChanged(BusSession::State state, const QString &text)
{
    m_state = state;
    switch (state) {
    case BusSession::State::Disconnected:
        m_stateLabel->setText(tr("Not connected"));
        break;
    case BusSession::State::Connected:
        m_stateLabel->setText(tr("✓ Connected: %1, %2 Bd, DTR/RTS off").arg(text).arg(m_baudRate));
        m_monitor->model()->setPort(text);
        break;
    case BusSession::State::Reconnecting:
        m_stateLabel->setText(tr("⚠ Connection lost, trying to reconnect…"));
        m_monitor->setExpandedUncertainty(0);
        break;
    }
    updateControls();
}

void MainWindow::onSelfTestFinished(const SelfTestResult &result)
{
    m_selfTestRunning = false;
    m_selfTestText->setText(selfTestSummary(result));
    m_monitor->setExpandedUncertainty(result.isValid() ? result.expandedMs : 0);
    updateControls();
}

void MainWindow::toggleRecording()
{
    if (!m_recording) {
        startRecording();
        return;
    }
    const qint64 nowNs = m_clock.nowNs();
    QMetaObject::invokeMethod(m_recorder, [recorder = m_recorder, nowNs] {
        recorder->stop(MainWindow::tr("Stopped by user"), nowNs);
    });
}

void MainWindow::startRecording()
{
    QDir().mkpath(recordingFolder());
    const qint64 available = QStorageInfo(recordingFolder()).bytesAvailable();
    const qint64 required = requiredBytes(m_baudRate, m_duration->value());
    if (available - Recorder::kStopBytes < required) {
        const auto answer = QMessageBox::warning(
            this, tr("Storage space"),
            tr("A fully loaded bus would need up to %1 for %2 h, but only %3 is available. "
               "Start anyway?")
                .arg(QLocale().formattedDataSize(required),
                     QLocale().toString(m_duration->value()),
                     QLocale().formattedDataSize(available)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }

    RecordingInfo info;
    info.port = m_port.name;
    info.adapter = m_port.adapterName();
    info.baudRate = m_baudRate;
    info.startedUtc = QDateTime::currentDateTimeUtc();
    info.startNs = m_clock.nowNs();
    const QString path = QDir(recordingFolder())
                             .filePath(QStringLiteral("%1_%2_recording_%3.civrec")
                                           .arg(programName(), programVersion(),
                                                QDateTime::currentDateTime().toString(
                                                    QStringLiteral("yyyy-MM-dd_HHmmss"))));
    QMetaObject::invokeMethod(m_recorder,
                              [recorder = m_recorder, info, path] { recorder->start(info, path); });
}

void MainWindow::onRecordingEnded()
{
    m_recording = false;
    m_sleepInhibitor.release();
    updateControls();
}

void MainWindow::updateControls()
{
    const bool disconnected = m_state == BusSession::State::Disconnected;
    m_portBox->setEnabled(disconnected);
    m_baudBox->setEnabled(disconnected);
    m_refreshButton->setEnabled(disconnected);
    m_connectButton->setEnabled(true);
    m_connectButton->setText(disconnected ? tr("Connect") : tr("Disconnect"));
    m_selfTestButton->setEnabled(m_state == BusSession::State::Connected && !m_selfTestRunning);
    m_recordButton->setEnabled(m_recording || !disconnected);
    m_recordButton->setText(m_recording ? tr("■ Stop recording") : tr("● Start recording"));
    m_duration->setEnabled(!m_recording);
}

void MainWindow::offerRecovery()
{
    const QStringList paths = findIncompleteRecordings(recordingFolder());
    for (const QString &path : paths) {
        QMessageBox box(QMessageBox::Question, tr("Recording"),
                        tr("Incomplete recording found – save it?\n\n%1")
                            .arg(QFileInfo(path).fileName()),
                        QMessageBox::NoButton, this);
        QPushButton *save = box.addButton(tr("Save"), QMessageBox::AcceptRole);
        box.addButton(tr("Ask again later"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() != save)
            continue;
        QString error;
        const QString saved = recoverRecording(path, &error);
        if (saved.isEmpty())
            QMessageBox::warning(this, tr("Recording"), error);
        else
            statusBar()->showMessage(tr("Saved: %1").arg(saved), 15000);
    }
}

void MainWindow::openRecording(const QString &path)
{
    Recording recording;
    QString error;
    if (!readRecording(path, &recording, &error)) {
        QMessageBox::warning(this, tr("Open recording"), error);
        return;
    }

    auto *window = new QWidget(this, Qt::Window);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setWindowTitle(QFileInfo(path).fileName());
    window->resize(1100, 700);
    auto *layout = new QVBoxLayout(window);

    const QTime duration = QTime(0, 0).addMSecs(int(recording.endNs / 1000000 % 86400000));
    const qint64 days = recording.endNs / 1000000 / 86400000;
    QString text = tr("Start: %1 · duration: %2%3 · port: %4 %5 · %6 Bd")
                       .arg(QLocale().toString(recording.info.startedUtc.toLocalTime(),
                                               QLocale::ShortFormat),
                            days > 0 ? tr("%1 d ").arg(days) : QString(),
                            duration.toString(QStringLiteral("HH:mm:ss")), recording.info.port,
                            recording.info.adapter)
                       .arg(recording.info.baudRate);
    text += "\n" + (recording.complete ? tr("End: %1").arg(recording.endReason)
                                       : tr("⚠ The recording was not ended properly."));
    if (recording.damaged)
        text += "\n" + tr("⚠ Data after the last complete block was ignored.");
    if (recording.complete && recording.endCounters != recording.counters.toJson())
        text += "\n" + tr("⚠ The counters at the end do not match the entries.");
    layout->addWidget(new QLabel(text));

    auto *view = new MonitorView(false);
    view->model()->setControllerAddress(recording.info.controllerAddress);
    view->model()->setTimeBase({ 0, recording.info.startedUtc });
    view->model()->setPort(recording.info.port);
    double expandedMs = 0;
    for (const BusEvent &event : std::as_const(recording.events)) {
        if (event.type != BusEvent::Type::SelfTestResult)
            continue;
        const auto result = SelfTestResult::fromJson(
            QJsonDocument::fromJson(event.text.toUtf8()).object());
        if (result.isValid()) // the largest value applies to the whole recording
            expandedMs = qMax(expandedMs, result.expandedMs);
    }
    view->append(recording.events);
    view->setCounters(recording.counters);
    view->setExpandedUncertainty(expandedMs);
    layout->addWidget(view, 1);
    window->show();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_recording) {
        const auto answer = QMessageBox::question(
            this, tr("Recording"), tr("A recording is running. End it and quit the program?"));
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    event->accept();
}

void MainWindow::showAbout()
{
    const Language language = QLocale().language() == QLocale::German ? Language::German
                                                                      : Language::English;
    QMessageBox::about(this,
                       tr("About %1").arg(programName()),
                       QStringLiteral("%1 %2\n%3\n\n%4")
                           .arg(programName(),
                                programVersion(),
                                copyrightNotice(),
                                independenceNotice(language)));
}

} // namespace civ
