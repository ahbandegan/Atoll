#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#ifdef Q_OS_WIN
#include <QSettings>
#endif

#include "core/SettingsManager.h"

class TestAutostart : public QObject {
    Q_OBJECT

private:
    QByteArray m_origHome;
    QByteArray m_origXdgConfig;
    QByteArray m_origXdgData;
    QByteArray m_origAppImage;
    bool m_hadAppImage = false;
#ifdef Q_OS_WIN
    QVariant m_origWinRunValue;
    bool m_hadWinRunValue = false;
#endif

    static QString readAllText(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return {};
        return QString::fromUtf8(f.readAll());
    }

    void setupIsolatedEnv(const QTemporaryDir &tmp)
    {
        const QByteArray home = tmp.path().toUtf8();
        qputenv("HOME", home);
        qputenv("XDG_CONFIG_HOME", (tmp.path() + QStringLiteral("/.config")).toUtf8());
        qputenv("XDG_DATA_HOME", (tmp.path() + QStringLiteral("/.local/share")).toUtf8());
        qunsetenv("APPIMAGE");
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Atoll"));
        QCoreApplication::setApplicationName(QStringLiteral("Atoll"));
        m_origHome = qgetenv("HOME");
        m_origXdgConfig = qgetenv("XDG_CONFIG_HOME");
        m_origXdgData = qgetenv("XDG_DATA_HOME");
        m_hadAppImage = qEnvironmentVariableIsSet("APPIMAGE");
        m_origAppImage = qgetenv("APPIMAGE");
#ifdef Q_OS_WIN
        QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                      QSettings::NativeFormat);
        m_hadWinRunValue = reg.contains(QStringLiteral("Atoll"));
        if (m_hadWinRunValue)
            m_origWinRunValue = reg.value(QStringLiteral("Atoll"));
#endif
    }

    void cleanupTestCase()
    {
        if (m_origHome.isEmpty()) qunsetenv("HOME"); else qputenv("HOME", m_origHome);
        if (m_origXdgConfig.isEmpty()) qunsetenv("XDG_CONFIG_HOME"); else qputenv("XDG_CONFIG_HOME", m_origXdgConfig);
        if (m_origXdgData.isEmpty()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", m_origXdgData);
        if (m_hadAppImage) qputenv("APPIMAGE", m_origAppImage); else qunsetenv("APPIMAGE");
#ifdef Q_OS_WIN
        QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                      QSettings::NativeFormat);
        if (m_hadWinRunValue)
            reg.setValue(QStringLiteral("Atoll"), m_origWinRunValue);
        else
            reg.remove(QStringLiteral("Atoll"));
#endif
    }

    void firstRunCreatesAutostartEntry()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        setupIsolatedEnv(tmp);

        Atoll::SettingsManager settings;
        QCOMPARE(settings.launchAtStartup(), true);

#ifdef Q_OS_LINUX
        const QString desktopPath = tmp.path() + QStringLiteral("/.config/autostart/atoll.desktop");
        QVERIFY2(QFileInfo::exists(desktopPath), "First run must create ~/.config/autostart/atoll.desktop");

        const QString content = readAllText(desktopPath);
        QVERIFY(content.contains(QStringLiteral("[Desktop Entry]")));
        QVERIFY(content.contains(QStringLiteral("Exec=\"%1\"").arg(QCoreApplication::applicationFilePath())));
        QVERIFY(content.contains(QStringLiteral("Icon=atoll")));
        QVERIFY(content.contains(QStringLiteral("Hidden=false")));
        QVERIFY(content.contains(QStringLiteral("X-GNOME-Autostart-enabled=true")));

        const QString validator = QStandardPaths::findExecutable(QStringLiteral("desktop-file-validate"));
        if (!validator.isEmpty()) {
            QCOMPARE(QProcess::execute(validator, { desktopPath }), 0);
        }
#elif defined(Q_OS_WIN)
        QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                      QSettings::NativeFormat);
        QVERIFY(reg.contains(QStringLiteral("Atoll")));
        const QString expected = QStringLiteral("\"%1\"").arg(
            QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
        QCOMPARE(reg.value(QStringLiteral("Atoll")).toString(), expected);
#endif
    }

    void toggleDisablesAndReenablesAutostart()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        setupIsolatedEnv(tmp);

        Atoll::SettingsManager settings;
        QVERIFY(settings.launchAtStartup());

        settings.setLaunchAtStartup(false);
        QCOMPARE(settings.launchAtStartup(), false);

#ifdef Q_OS_LINUX
        const QString desktopPath = tmp.path() + QStringLiteral("/.config/autostart/atoll.desktop");
        const bool hasSystemEntry = QFileInfo::exists(QStringLiteral("/etc/xdg/autostart/atoll.desktop"));
        if (hasSystemEntry) {
            QVERIFY(QFileInfo::exists(desktopPath));
            const QString disabledContent = readAllText(desktopPath);
            QVERIFY(disabledContent.contains(QStringLiteral("Hidden=true")));
            QVERIFY(disabledContent.contains(QStringLiteral("X-GNOME-Autostart-enabled=false")));
        } else {
            QVERIFY(!QFileInfo::exists(desktopPath));
        }

        // Reloading from disk must preserve disabled state
        Atoll::SettingsManager reloaded;
        QCOMPARE(reloaded.launchAtStartup(), false);

        // Re-enabling must restore an active entry
        reloaded.setLaunchAtStartup(true);
        QCOMPARE(reloaded.launchAtStartup(), true);
        QVERIFY(QFileInfo::exists(desktopPath));
        const QString enabledContent = readAllText(desktopPath);
        QVERIFY(enabledContent.contains(QStringLiteral("Hidden=false")));
        QVERIFY(enabledContent.contains(QStringLiteral("X-GNOME-Autostart-enabled=true")));
#elif defined(Q_OS_WIN)
        QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                      QSettings::NativeFormat);
        QVERIFY(!reg.contains(QStringLiteral("Atoll")));

        settings.setLaunchAtStartup(true);
        QVERIFY(reg.contains(QStringLiteral("Atoll")));
#endif
    }

#ifdef Q_OS_LINUX
    void appImageEnvOverridesExecPath()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        setupIsolatedEnv(tmp);

        const QString fakeAppImage = tmp.path() + QStringLiteral("/Atoll-0.2.0-x86_64.AppImage");
        {
            QFile f(fakeAppImage);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("dummy");
        }

        qputenv("APPIMAGE", fakeAppImage.toUtf8());
        Atoll::SettingsManager settings;

        const QString desktopPath = tmp.path() + QStringLiteral("/.config/autostart/atoll.desktop");
        QVERIFY(QFileInfo::exists(desktopPath));
        const QString content = readAllText(desktopPath);
        QVERIFY2(content.contains(QStringLiteral("Exec=\"%1\"").arg(fakeAppImage)),
                 qPrintable("Unexpected Exec line:\n" + content));

        // Non-existent APPIMAGE must fall back to applicationFilePath()
        qputenv("APPIMAGE", (tmp.path() + QStringLiteral("/missing.AppImage")).toUtf8());
        settings.syncAutostart();
        const QString fallbackContent = readAllText(desktopPath);
        QVERIFY(fallbackContent.contains(
            QStringLiteral("Exec=\"%1\"").arg(QCoreApplication::applicationFilePath())));
    }

    void corruptSettingsStillSyncsDefaultAutostart()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        setupIsolatedEnv(tmp);

        // Pre-create corrupt settings.json before constructing SettingsManager
        const QString cfgDir = tmp.path() + QStringLiteral("/.config/Atoll/Atoll");
        QVERIFY(QDir().mkpath(cfgDir));
        {
            QFile f(cfgDir + QStringLiteral("/settings.json"));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("{invalid json");
        }

        Atoll::SettingsManager settings;
        QCOMPARE(settings.launchAtStartup(), true);

        const QString desktopPath = tmp.path() + QStringLiteral("/.config/autostart/atoll.desktop");
        QVERIFY(QFileInfo::exists(desktopPath));
        QVERIFY(readAllText(desktopPath).contains(QStringLiteral("X-GNOME-Autostart-enabled=true")));
    }
#endif
};

QTEST_GUILESS_MAIN(TestAutostart)
#include "test_autostart.moc"
