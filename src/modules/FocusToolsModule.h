#pragma once

#include <QElapsedTimer>
#include <QIODevice>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#ifdef ATOLL_HAS_MULTIMEDIA
#include <QAudioSink>
#endif

namespace Atoll {

class AppController;
class SettingsManager;

class AmbientNoiseDevice : public QIODevice {
    Q_OBJECT
public:
    explicit AmbientNoiseDevice(QObject *parent = nullptr);
    void setMode(const QString &mode);

protected:
    qint64 readData(char *data, qint64 maxlen) override;
    qint64 writeData(const char *, qint64) override { return 0; }
    qint64 bytesAvailable() const override { return 4096 + QIODevice::bytesAvailable(); }

private:
    QString m_mode = QStringLiteral("off");
    double m_brown = 0.0;
    double m_b0 = 0.0, m_b1 = 0.0, m_b2 = 0.0;
    double m_phase = 0.0;
    double m_lfo = 0.0;
    quint32 m_rng = 0x12345678u;
};

class FocusToolsModule : public QObject {
    Q_OBJECT
    // Collapsed island live clock pill (Pomodoro / Timer / Stopwatch)
    Q_PROPERTY(bool hasActiveClock READ hasActiveClock NOTIFY clockChanged)
    Q_PROPERTY(QString collapsedClockText READ collapsedClockText NOTIFY clockChanged)
    Q_PROPERTY(QString collapsedClockKind READ collapsedClockKind NOTIFY clockChanged) // pomodoro | timer | stopwatch

    // Pomodoro
    Q_PROPERTY(QString pomoPhase READ pomoPhase NOTIFY clockChanged) // focus | short | long
    Q_PROPERTY(bool pomoRunning READ pomoRunning NOTIFY clockChanged)
    Q_PROPERTY(QString pomoTimeText READ pomoTimeText NOTIFY clockChanged)
    Q_PROPERTY(double pomoProgress READ pomoProgress NOTIFY clockChanged)
    Q_PROPERTY(int sessionsCompleted READ sessionsCompleted NOTIFY clockChanged)

    // Countdown Timer
    Q_PROPERTY(bool timerRunning READ timerRunning NOTIFY clockChanged)
    Q_PROPERTY(int timerRemainingSec READ timerRemainingSec NOTIFY clockChanged)
    Q_PROPERTY(int timerTotalSec READ timerTotalSec NOTIFY clockChanged)
    Q_PROPERTY(QString timerText READ timerText NOTIFY clockChanged)
    Q_PROPERTY(double timerProgress READ timerProgress NOTIFY clockChanged)

    // Stopwatch
    Q_PROPERTY(bool stopwatchRunning READ stopwatchRunning NOTIFY clockChanged)
    Q_PROPERTY(QString stopwatchText READ stopwatchText NOTIFY clockChanged)
    Q_PROPERTY(QStringList stopwatchLaps READ stopwatchLaps NOTIFY clockChanged)

    // Ambient Soundscape
    Q_PROPERTY(QString ambientMode READ ambientMode WRITE setAmbientMode NOTIFY ambientChanged) // off | rain | brown | wind | drone
    Q_PROPERTY(double ambientVolume READ ambientVolume WRITE setAmbientVolume NOTIFY ambientChanged)

public:
    explicit FocusToolsModule(SettingsManager *settings,
                              AppController *controller,
                              QObject *parent = nullptr);
    ~FocusToolsModule() override;

    bool hasActiveClock() const;
    QString collapsedClockText() const;
    QString collapsedClockKind() const;

    QString pomoPhase() const;
    bool pomoRunning() const;
    QString pomoTimeText() const;
    double pomoProgress() const;
    int sessionsCompleted() const;

    bool timerRunning() const;
    int timerRemainingSec() const;
    int timerTotalSec() const;
    QString timerText() const;
    double timerProgress() const;

    bool stopwatchRunning() const;
    QString stopwatchText() const;
    QStringList stopwatchLaps() const;

    QString ambientMode() const;
    void setAmbientMode(const QString &mode);
    double ambientVolume() const;
    void setAmbientVolume(double vol);

    // Pomodoro actions
    Q_INVOKABLE void togglePomodoro();
    Q_INVOKABLE void resetPomodoro();
    Q_INVOKABLE void setPomodoroPhase(const QString &phase);

    // Timer actions
    Q_INVOKABLE void setTimerMinutes(int minutes);
    Q_INVOKABLE void setTimerSeconds(int seconds);
    Q_INVOKABLE void toggleTimer();
    Q_INVOKABLE void resetTimer();

    // Stopwatch actions
    Q_INVOKABLE void toggleStopwatch();
    Q_INVOKABLE void lapStopwatch();
    Q_INVOKABLE void resetStopwatch();

    // Quick Tools (Calculator + Units, Jalali<->Gregorian Date, Persian<->English Layout Fixer)
    Q_INVOKABLE QString evaluateCalcOrUnit(const QString &expression) const;
    Q_INVOKABLE QVariantMap convertDate(const QString &input) const;
    Q_INVOKABLE QString fixKeyboardLayout(const QString &input, bool toPersian) const;
    Q_INVOKABLE void copyToClipboard(const QString &text) const;

signals:
    void clockChanged();
    void ambientChanged();

private:
    void tickClocks();
    void updateAmbientAudio();
    bool isPersian() const;
    QString fmtDigits(const QString &s) const;
    static QString formatMinSec(int totalSec);
    static QString formatStopwatchMs(qint64 ms);

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;
    QTimer m_tick;

    // Pomodoro state
    QString m_pomoPhase = QStringLiteral("focus");
    bool m_pomoRunning = false;
    int m_pomoTotalSec = 25 * 60;
    int m_pomoRemainingSec = 25 * 60;
    int m_sessionsCompleted = 0;

    // Timer state
    bool m_timerRunning = false;
    int m_timerTotalSec = 5 * 60;
    int m_timerRemainingSec = 5 * 60;

    // Stopwatch state
    bool m_stopwatchRunning = false;
    qint64 m_stopwatchAccumMs = 0;
    QElapsedTimer m_stopwatchClock;
    QStringList m_stopwatchLaps;

    // Ambient audio
    QString m_ambientMode = QStringLiteral("off");
    double m_ambientVolume = 0.35;
    AmbientNoiseDevice m_noiseDevice;
#ifdef ATOLL_HAS_MULTIMEDIA
    QAudioSink *m_audioSink = nullptr;
#endif
};

} // namespace Atoll
