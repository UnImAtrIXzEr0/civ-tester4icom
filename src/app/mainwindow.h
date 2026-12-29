#pragma once

#include "app/eventmodel.h"
#include "core/bussession.h"
#include "core/clock.h"
#include "core/recording.h"
#include "core/sleepinhibitor.h"

#include <QMainWindow>
#include <QThread>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QPushButton;

namespace civ {

class MonitorView;

// Bus monitor (package P06), arranged according to docs/ui-draft/Lauf.dc.html.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Asks what to do with recordings that were not ended.
    void offerRecovery();

    static QString recordingFolder();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    void refreshPorts();
    void toggleConnection();
    void toggleRecording();
    void startRecording();
    void openRecording(const QString &path);
    void onStateChanged(BusSession::State state, const QString &text);
    void onSelfTestFinished(const SelfTestResult &result);
    void onRecordingEnded();
    void updateControls();
    void showAbout();

    SteadyClock m_clock;
    QThread m_ioThread;
    QThread m_recorderThread;
    BusSession *m_session;
    Recorder *m_recorder;
    SleepInhibitor m_sleepInhibitor;

    BusSession::State m_state = BusSession::State::Disconnected;
    bool m_recording = false;
    bool m_selfTestRunning = false;
    PortInfo m_port;
    qint32 m_baudRate = 19200;

    QComboBox *m_portBox = nullptr;
    QComboBox *m_baudBox = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QPushButton *m_connectButton = nullptr;
    QPushButton *m_selfTestButton = nullptr;
    QPushButton *m_recordButton = nullptr;
    QDoubleSpinBox *m_duration = nullptr;
    QCheckBox *m_repeatBox = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_recordingLabel = nullptr;
    QLabel *m_selfTestText = nullptr;
    MonitorView *m_monitor = nullptr;
};

} // namespace civ
