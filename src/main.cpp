#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QTextStream>
#include <iostream>
#include <memory>

#include "core/AppController.h"
#include "core/LocalizationManager.h"
#include "core/SecurityVault.h"
#include "core/SettingsManager.h"
#include "core/ThemeManager.h"
#include "modules/AiUsageModule.h"
#include "modules/ClipboardShelfModule.h"
#include "modules/DeviceBatteriesModule.h"
#include "modules/FocusToolsModule.h"
#include "modules/LocalMusicModule.h"
#include "modules/MediaModule.h"
#include "modules/NoticesAgentsModule.h"
#include "modules/PlannerModule.h"
#include "modules/SolarExtrasModule.h"
#include "modules/SystemMonitorModule.h"
#include "modules/TranslateModule.h"
#include "modules/WeatherModule.h"
#include "atena/AtenaController.h"

#ifdef Q_OS_WIN
#include "platform/windows/SmtcMediaProvider.h"
#include "platform/windows/WinDeviceBatteryProvider.h"
#include "platform/windows/WinFullscreenDetector.h"
#include "platform/windows/WinGlobalShortcuts.h"
#include "platform/windows/WinNotificationListener.h"
#include "platform/windows/WinPlatformWindow.h"
#include "platform/windows/WinSystemStatsProvider.h"
#else
#include "platform/linux/LinuxDeviceBatteryProvider.h"
#include "platform/linux/LinuxFullscreenDetector.h"
#include "platform/linux/LinuxGlobalShortcuts.h"
#include "platform/linux/LinuxNotificationListener.h"
#include "platform/linux/LinuxPlatformWindow.h"
#include "platform/linux/LinuxSystemStatsProvider.h"
#include "platform/linux/MprisMediaProvider.h"
#endif

namespace {

// Built-in lightweight CLI bridge so Claude Code / Codex hooks can invoke:
//   atoll hook claude
//   atoll hook codex
//   atoll agent report --tool <name> --session <id> --state <working|approval|done|failed> [--title ...] [--code ...]
int runHookCliMode(int argc, char *argv[])
{
    QCoreApplication cliApp(argc, argv);
    const QStringList args = cliApp.arguments();
    if (args.size() < 3)
        return 0;

    QJsonObject payload;
    bool wait = false;

    if (args[1] == QStringLiteral("hook")) {
        const QString format = args[2];
        // Read JSON from stdin
        QFile stdinFile;
        QJsonObject inObj;
        if (stdinFile.open(stdin, QIODevice::ReadOnly))
            inObj = QJsonDocument::fromJson(stdinFile.readAll()).object();

        const QString ev = inObj.value("hook_event_name").toString();
        payload["appId"] = format;
        payload["appName"] = (format == "codex") ? QStringLiteral("Codex") : QStringLiteral("Claude Code");
        payload["session"] = inObj.value("session_id").toString(QStringLiteral("default"));
        payload["context"] = inObj.value("cwd").toString().section('/', -1);

        if (ev == "PermissionRequest") {
            payload["state"] = QStringLiteral("approval");
            payload["title"] = QStringLiteral("Wants to run %1").arg(inObj.value("tool_name").toString("tool"));
            payload["code"] = QString::fromUtf8(QJsonDocument(inObj.value("tool_input").toObject()).toJson(QJsonDocument::Compact));
            payload["wait"] = true;
            wait = true;
        } else if (ev == "Stop") {
            payload["state"] = QStringLiteral("done");
            payload["body"] = inObj.value("last_assistant_message").toString();
        } else {
            payload["state"] = QStringLiteral("working");
            payload["title"] = inObj.value("prompt").toString(ev);
        }
    } else if (args[1] == QStringLiteral("agent") && args[2] == QStringLiteral("report")) {
        auto opt = [&](const QString &flag, const QString &def = {}) -> QString {
            const int i = args.indexOf(flag);
            return (i >= 0 && i + 1 < args.size()) ? args[i + 1] : def;
        };
        payload["appName"] = opt("--tool", "Agent");
        payload["appId"] = opt("--tool", "agent").toLower();
        payload["session"] = opt("--session", "default");
        payload["state"] = opt("--state", "working");
        payload["context"] = opt("--project");
        payload["title"] = opt("--title");
        payload["body"] = opt("--message");
        payload["code"] = opt("--code");
        wait = (payload["state"].toString() == "approval" || payload["state"].toString() == "question");
        payload["wait"] = wait;
    } else {
        return 0;
    }

    QLocalSocket sock;
    sock.connectToServer(QStringLiteral("atoll_agent_hook_v1"));
    if (!sock.waitForConnected(400))
        return 0; // Never block agent if Atoll is not running

    sock.write(QJsonDocument(payload).toJson(QJsonDocument::Compact) + "\n");
    sock.flush();
    sock.waitForBytesWritten(500);

    if (sock.waitForReadyRead(wait ? 30 * 60 * 1000 : 1500)) {
        const auto resp = QJsonDocument::fromJson(sock.readAll().trimmed()).object();
        const QString decision = resp.value("actionKey").toString();
        if (wait && !decision.isEmpty()) {
            QJsonObject out;
            out["decision"] = (decision == "allow") ? QStringLiteral("allow") : QStringLiteral("deny");
            if (resp.contains("answer"))
                out["answer"] = resp.value("answer");
            std::cout << QJsonDocument(out).toJson(QJsonDocument::Compact).toStdString() << std::endl;
        }
    }
    return 0;
}

QIcon createTrayIcon()
{
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.setPen(QPen(QColor("#CBA6F7"), 3));
    p.setBrush(QColor("#1E1E2E"));
    p.drawRoundedRect(4, 16, 56, 32, 16, 16);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#FAB387"));
    p.drawEllipse(15, 26, 12, 12);
    p.setBrush(QColor("#A6E3A1"));
    p.drawEllipse(30, 26, 12, 12);
    p.setBrush(QColor("#89B4FA"));
    p.drawEllipse(45, 28, 8, 8);

    return QIcon(pm);
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc >= 2 && (QString::fromLocal8Bit(argv[1]) == QStringLiteral("hook")
                      || QString::fromLocal8Bit(argv[1]) == QStringLiteral("agent"))) {
        return runHookCliMode(argc, argv);
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Atoll"));
    app.setApplicationName(QStringLiteral("Atoll"));
    app.setApplicationVersion(QStringLiteral("1.1.0"));
    app.setQuitOnLastWindowClosed(false);

    // Load bundled Estedad font for crisp Persian & bilingual typography
    QFontDatabase::addApplicationFont(QStringLiteral(":/atoll/fonts/Estedad-Medium.ttf"));
    QFont::insertSubstitutions(
        QStringLiteral("JetBrains Mono"),
        {QStringLiteral("JetBrainsMono Nerd Font"),
         QStringLiteral("JetBrainsMono NFM"),
         QStringLiteral("Adwaita Mono"),
         QStringLiteral("Cascadia Mono"),
         QStringLiteral("Fira Code"),
         QStringLiteral("Monospace")});

    // Single-instance guard via QLocalServer
    const QString serverName = QStringLiteral("atoll_single_instance_v1");
    {
        QLocalSocket probe;
        probe.connectToServer(serverName);
        if (probe.waitForConnected(200)) {
            probe.write("toggle\n");
            probe.flush();
            probe.waitForBytesWritten(200);
            return 0;
        }
    }

    QLocalServer instanceServer;
    QLocalServer::removeServer(serverName);
    instanceServer.listen(serverName);

    // Core subsystems
    Atoll::SettingsManager settings;
    Atoll::LocalizationManager i18n(&settings);
    Atoll::ThemeManager theme(&settings);
    Atoll::SecurityVault vault(settings.configDir());

#ifdef Q_OS_WIN
    auto platformWindow = std::make_unique<Atoll::WinPlatformWindow>();
    auto fullscreenDetector = std::make_unique<Atoll::WinFullscreenDetector>();
    auto globalShortcuts = std::make_unique<Atoll::WinGlobalShortcuts>();
    auto statsProvider = std::make_unique<Atoll::WinSystemStatsProvider>();
    auto mediaProvider = std::make_unique<Atoll::SmtcMediaProvider>();
    auto deviceProvider = std::make_unique<Atoll::WinDeviceBatteryProvider>();
    auto notifListener = std::make_unique<Atoll::WinNotificationListener>();
#else
    auto platformWindow = std::make_unique<Atoll::LinuxPlatformWindow>();
    auto fullscreenDetector = std::make_unique<Atoll::LinuxFullscreenDetector>();
    auto globalShortcuts = std::make_unique<Atoll::LinuxGlobalShortcuts>();
    auto statsProvider = std::make_unique<Atoll::LinuxSystemStatsProvider>();
    auto mediaProvider = std::make_unique<Atoll::MprisMediaProvider>();
    auto deviceProvider = std::make_unique<Atoll::LinuxDeviceBatteryProvider>();
    auto notifListener = std::make_unique<Atoll::LinuxNotificationListener>();
#endif

    Atoll::AppController controller(&settings, platformWindow.get(),
                                    fullscreenDetector.get(), globalShortcuts.get());

    // Feature Modules
    Atoll::AiUsageModule aiUsageModule(&settings, &theme, &vault, &controller);
    Atoll::LocalMusicModule localMusicModule(&settings, &controller);
    Atoll::MediaModule mediaModule(&settings, &controller, std::move(mediaProvider), &localMusicModule);
    Atoll::SystemMonitorModule monitorModule(&settings, &controller, std::move(statsProvider));
    Atoll::DeviceBatteriesModule devicesModule(&settings, &theme, &controller, std::move(deviceProvider));
    Atoll::ClipboardShelfModule clipboardModule(&settings, &controller);
    Atoll::NoticesAgentsModule noticesModule(&settings, &vault, &controller, std::move(notifListener));
    Atoll::PlannerModule plannerModule(&settings, &controller);
    Atoll::WeatherModule weatherModule(&settings, &vault, &controller);
    Atoll::SolarExtrasModule solarExtrasModule(&settings, &controller);
    Atoll::FocusToolsModule focusToolsModule(&settings, &controller);
    Atoll::TranslateModule translateModule(&settings, &controller);
    atena::AtenaController atenaModule(&settings, &controller);
    atenaModule.initialize();

    QObject::connect(&instanceServer, &QLocalServer::newConnection, &app, [&]() {
        while (auto *client = instanceServer.nextPendingConnection()) {
            QObject::connect(client, &QLocalSocket::readyRead, client, [client, &controller]() {
                const QByteArray msg = client->readAll().trimmed();
                if (msg == "toggle")
                    controller.toggleExpand(true);
                else if (msg == "settings")
                    controller.openSettings();
                else if (msg.startsWith("page:"))
                    controller.openPage(QString::fromUtf8(msg.mid(5)), true);
                client->disconnectFromServer();
            });
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        }
    });

    // System tray icon & bilingual menu
    QSystemTrayIcon tray(createTrayIcon());
    tray.setToolTip(QStringLiteral("Atoll 1.1.0 — Dynamic Island HUD"));

    QMenu trayMenu;
    auto *actToggle = trayMenu.addAction(i18n.tr(QStringLiteral("trayExpand")));
    auto *actCycleStyle = trayMenu.addAction(i18n.tr(QStringLiteral("trayCycleStyle")));
    auto *actPassThrough = trayMenu.addAction(i18n.tr(QStringLiteral("trayPassThrough")));
    actPassThrough->setCheckable(true);
    actPassThrough->setChecked(settings.mousePassThrough());
    auto *actDnd = trayMenu.addAction(i18n.tr(QStringLiteral("trayDnd")));
    actDnd->setCheckable(true);
    actDnd->setChecked(settings.doNotDisturb());
    auto *actCaffeine = trayMenu.addAction(i18n.tr(QStringLiteral("trayKeepAwake")));
    actCaffeine->setCheckable(true);
    actCaffeine->setChecked(settings.keepAwake());
    auto *actHide = trayMenu.addAction(i18n.tr(QStringLiteral("trayHide")));
    trayMenu.addSeparator();
    auto *actLang = trayMenu.addAction(i18n.tr(QStringLiteral("trayLanguage")));
    auto *actSettings = trayMenu.addAction(i18n.tr(QStringLiteral("traySettings")));
    trayMenu.addSeparator();
    auto *actQuit = trayMenu.addAction(i18n.tr(QStringLiteral("trayQuit")));

    auto refreshTrayLabels = [&]() {
        actToggle->setText(i18n.tr(QStringLiteral("trayExpand")));
        actCycleStyle->setText(i18n.tr(QStringLiteral("trayCycleStyle")));
        actPassThrough->setText(i18n.tr(QStringLiteral("trayPassThrough")));
        actDnd->setText(i18n.tr(QStringLiteral("trayDnd")));
        actCaffeine->setText(i18n.tr(QStringLiteral("trayKeepAwake")));
        actHide->setText(i18n.tr(QStringLiteral("trayHide")));
        actLang->setText(i18n.tr(QStringLiteral("trayLanguage")));
        actSettings->setText(i18n.tr(QStringLiteral("traySettings")));
        actQuit->setText(i18n.tr(QStringLiteral("trayQuit")));
    };

    QObject::connect(actToggle, &QAction::triggered, &controller, [&]() { controller.toggleExpand(false); });
    QObject::connect(actCycleStyle, &QAction::triggered, &controller, &Atoll::AppController::cycleCollapsedStyle);
    QObject::connect(actPassThrough, &QAction::toggled, &controller, &Atoll::AppController::setMousePassThrough);
    QObject::connect(actDnd, &QAction::toggled, &settings, &Atoll::SettingsManager::setDoNotDisturb);
    QObject::connect(actCaffeine, &QAction::toggled, &settings, &Atoll::SettingsManager::setKeepAwake);
    QObject::connect(actLang, &QAction::triggered, &i18n, &Atoll::LocalizationManager::toggleLanguage);
    QObject::connect(&i18n, &Atoll::LocalizationManager::languageChanged, &app, refreshTrayLabels);
    QObject::connect(&settings, &Atoll::SettingsManager::settingsChanged, &app, [&]() {
        actPassThrough->setChecked(settings.mousePassThrough());
        actDnd->setChecked(settings.doNotDisturb());
        actCaffeine->setChecked(settings.keepAwake());
    });
    QObject::connect(actHide, &QAction::triggered, &controller, &Atoll::AppController::toggleHidden);
    QObject::connect(actSettings, &QAction::triggered, &controller, &Atoll::AppController::openSettings);
    QObject::connect(actQuit, &QAction::triggered, &app, &QCoreApplication::quit);
    QObject::connect(&tray, &QSystemTrayIcon::activated, &controller, [&](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            controller.toggleExpand(false);
        else if (reason == QSystemTrayIcon::DoubleClick)
            controller.openSettings();
    });

    tray.setContextMenu(&trayMenu);
    if (QSystemTrayIcon::isSystemTrayAvailable())
        tray.show();

    // QML Engine
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("settings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("i18n"), &i18n);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("vault"), &vault);
    engine.rootContext()->setContextProperty(QStringLiteral("appController"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("platformBackend"), platformWindow->platformBackendName());
    engine.rootContext()->setContextProperty(QStringLiteral("aiUsageModule"), &aiUsageModule);
    engine.rootContext()->setContextProperty(QStringLiteral("localMusicModule"), &localMusicModule);
    engine.rootContext()->setContextProperty(QStringLiteral("mediaModule"), &mediaModule);
    engine.rootContext()->setContextProperty(QStringLiteral("monitorModule"), &monitorModule);
    engine.rootContext()->setContextProperty(QStringLiteral("devicesModule"), &devicesModule);
    engine.rootContext()->setContextProperty(QStringLiteral("clipboardModule"), &clipboardModule);
    engine.rootContext()->setContextProperty(QStringLiteral("noticesModule"), &noticesModule);
    engine.rootContext()->setContextProperty(QStringLiteral("plannerModule"), &plannerModule);
    engine.rootContext()->setContextProperty(QStringLiteral("weatherModule"), &weatherModule);
    engine.rootContext()->setContextProperty(QStringLiteral("solarExtrasModule"), &solarExtrasModule);
    engine.rootContext()->setContextProperty(QStringLiteral("focusToolsModule"), &focusToolsModule);
    engine.rootContext()->setContextProperty(QStringLiteral("translateModule"), &translateModule);
    engine.rootContext()->setContextProperty(QStringLiteral("atenaModule"), &atenaModule);
    engine.rootContext()->setContextProperty(QStringLiteral("atenaDirHelper"), atenaModule.textDirectionHelper());

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Atoll"), QStringLiteral("Main"));

    if (!engine.rootObjects().isEmpty()) {
        if (auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
            controller.attachWindow(win);
            win->show();
            QTimer::singleShot(80, &controller, [win]() {
                QMetaObject::invokeMethod(win, "syncInputMaskToTarget");
            });
        }
    }

    return app.exec();
}
