#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>

namespace Atoll {

class AppController;
class SettingsManager;

class SolarExtrasModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(int systemVolume READ systemVolume NOTIFY telemetryChanged)
    Q_PROPERTY(bool systemMuted READ systemMuted NOTIFY telemetryChanged)
    Q_PROPERTY(int brightnessPercent READ brightnessPercent NOTIFY telemetryChanged)
    Q_PROPERTY(bool cameraActive READ cameraActive NOTIFY privacyChanged)
    Q_PROPERTY(bool micActive READ micActive NOTIFY privacyChanged)
    Q_PROPERTY(bool micMuted READ micMuted NOTIFY telemetryChanged)
    Q_PROPERTY(QString keyboardLayout READ keyboardLayout NOTIFY telemetryChanged)
    Q_PROPERTY(bool capsLockOn READ capsLockOn NOTIFY telemetryChanged)
    Q_PROPERTY(bool keepAwakeActive READ keepAwakeActive NOTIFY keepAwakeChanged)
    Q_PROPERTY(QVariantList previewSamples READ previewSamples NOTIFY samplesChanged)
    Q_PROPERTY(QString updateStatus READ updateStatus NOTIFY updateStatusChanged)
    Q_PROPERTY(bool checkingUpdate READ checkingUpdate NOTIFY updateStatusChanged)

public:
    explicit SolarExtrasModule(SettingsManager *settings,
                               AppController *controller,
                               QObject *parent = nullptr);
    ~SolarExtrasModule() override;

    int systemVolume() const;
    bool systemMuted() const;
    int brightnessPercent() const;
    bool cameraActive() const;
    bool micActive() const;
    bool micMuted() const;
    QString keyboardLayout() const;
    bool capsLockOn() const;
    bool keepAwakeActive() const;
    QVariantList previewSamples() const;
    QString updateStatus() const;
    bool checkingUpdate() const;

    Q_INVOKABLE void previewAlert(int sampleIndex);
    Q_INVOKABLE void setSystemVolume(int percent);
    Q_INVOKABLE void toggleKeepAwake();
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void notifyHeadsetConnected(const QString &deviceName, int batteryPercent = -1);

signals:
    void telemetryChanged();
    void privacyChanged();
    void keepAwakeChanged();
    void samplesChanged();
    void updateStatusChanged();

private:
    void pollFastSignals();
    void pollSlowSignalsAsync();
    void applyKeepAwake(bool enabled);
    void updatePrivacyDot();
    void triggerAlert(const QString &title,
                      const QString &body,
                      const QString &icon,
                      int progress = -1,
                      const QString &severity = QStringLiteral("info"));
    bool isPersian() const;
    QString fmtNum(const QString &s) const;

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;
    QNetworkAccessManager m_nam;

    QTimer m_fastTimer;
    QTimer m_slowTimer;
    QTimer m_previewDotTimer;

    bool m_initializedFast = false;
    bool m_initializedSlow = false;
    bool m_slowBusy = false;

    int m_systemVolume = -1;
    bool m_systemMuted = false;
    int m_brightnessPercent = -1;
    bool m_micMuted = false;
    bool m_cameraActive = false;
    bool m_micActive = false;
    int m_previewPrivacyDot = 0;

    bool m_capsLockOn = false;
    QString m_keyboardLayout;
    int m_acOnline = -1;
    QSet<QString> m_knownMounts;

    bool m_keepAwakeActive = false;
    quint32 m_inhibitCookie = 0;

    QString m_updateStatus;
    bool m_checkingUpdate = false;
};

} // namespace Atoll
