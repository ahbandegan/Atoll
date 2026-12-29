#include "LinuxNotificationListener.h"

#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QUuid>

namespace Atoll {

LinuxNotificationListener::LinuxNotificationListener(QObject *parent)
    : INotificationListener(parent)
{
    connect(&m_monitorProc, &QProcess::readyReadStandardOutput,
            this, &LinuxNotificationListener::onMonitorOutput);
    connect(&m_monitorProc, &QProcess::errorOccurred, this, [this]() {
        m_status = QStringLiteral("D-Bus monitor unavailable (dbus-monitor not found)");
    });
}

LinuxNotificationListener::~LinuxNotificationListener()
{
    stop();
}

void LinuxNotificationListener::start()
{
    if (m_monitorProc.state() != QProcess::NotRunning)
        return;

    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    m_monitorProc.setProcessEnvironment(env);
    m_monitorProc.start(
        QStringLiteral("dbus-monitor"),
        { QStringLiteral("--session"),
          QStringLiteral("type='method_call',interface='org.freedesktop.Notifications',member='Notify'") });

    if (m_monitorProc.waitForStarted(300))
        m_status = QStringLiteral("Listening on D-Bus (org.freedesktop.Notifications)");
    else
        m_status = QStringLiteral("D-Bus monitor unavailable");
}

void LinuxNotificationListener::stop()
{
    if (m_monitorProc.state() != QProcess::NotRunning) {
        m_monitorProc.terminate();
        m_monitorProc.waitForFinished(300);
        m_monitorProc.kill();
    }
    m_status = QStringLiteral("Stopped");
}

QString LinuxNotificationListener::statusMessage() const { return m_status; }

void LinuxNotificationListener::onMonitorOutput()
{
    m_buffer.append(QString::fromUtf8(m_monitorProc.readAllStandardOutput()));
    static const QRegularExpression singleStrRe(QStringLiteral(R"re(^\s*string\s+"(.*)"\s*$)re"));
    static const QRegularExpression startStrRe(QStringLiteral(R"re(^\s*string\s+"(.*)$)re"));

    bool inMultilineStr = false;
    QString multilineAccum;

    while (true) {
        const int nl = m_buffer.indexOf('\n');
        if (nl < 0) break;
        const QString line = m_buffer.left(nl);
        m_buffer.remove(0, nl + 1);

        if (line.startsWith(QStringLiteral("method call")) && line.contains(QStringLiteral("member=Notify"))) {
            m_inNotify = true;
            inMultilineStr = false;
            multilineAccum.clear();
            m_notifyStrings.clear();
            continue;
        }
        if (!m_inNotify) continue;

        auto emitIfReady = [&]() {
            if (m_notifyStrings.size() >= 4) {
                OsNotification n;
                n.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                n.appName = m_notifyStrings[0].isEmpty() ? QStringLiteral("Desktop") : m_notifyStrings[0];
                n.appId = n.appName.toLower();
                n.title = m_notifyStrings[2];
                n.body = m_notifyStrings[3];
                n.category = QStringLiteral("message");
                n.timestamp = QDateTime::currentDateTime();

                m_inNotify = false;
                inMultilineStr = false;
                multilineAccum.clear();
                m_notifyStrings.clear();

                if (!n.title.isEmpty() || !n.body.isEmpty())
                    emit notificationReceived(n);
            }
        };

        if (inMultilineStr) {
            if (line.trimmed().endsWith('"') && !line.trimmed().endsWith(QStringLiteral("\\\""))) {
                QString tail = line;
                const int lastQ = tail.lastIndexOf('"');
                if (lastQ >= 0) tail = tail.left(lastQ);
                multilineAccum.append('\n').append(tail);
                m_notifyStrings.append(multilineAccum);
                inMultilineStr = false;
                multilineAccum.clear();
                emitIfReady();
            } else {
                multilineAccum.append('\n').append(line);
            }
            continue;
        }

        // Only capture top-level Notify string arguments (indent == 3 spaces in dbus-monitor), not dict/array children!
        if (line.startsWith(QStringLiteral("   string \""))) {
            if (auto m = singleStrRe.match(line); m.hasMatch()) {
                m_notifyStrings.append(m.captured(1));
                emitIfReady();
            } else if (auto ms = startStrRe.match(line); ms.hasMatch()) {
                inMultilineStr = true;
                multilineAccum = ms.captured(1);
            }
        } else if (line.startsWith(QStringLiteral("method return")) || line.startsWith(QStringLiteral("signal"))
                   || line.startsWith(QStringLiteral("error "))) {
            m_inNotify = false;
            inMultilineStr = false;
            multilineAccum.clear();
            m_notifyStrings.clear();
        }
    }
}

} // namespace Atoll
