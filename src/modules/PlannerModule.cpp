#include "PlannerModule.h"
#include "../core/AppController.h"
#include "../core/LocalizationManager.h"
#include "../core/SettingsManager.h"
#include "../core/SolarCalendar.h"

#include <QDir>
#include <QFile>
#include <QLocale>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <algorithm>

namespace Atoll {

PlannerModule::PlannerModule(SettingsManager *settings,
                             AppController *controller,
                             QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
    , m_connectionName(QStringLiteral("atoll_planner_db"))
{
    m_selectedDate = QDate::currentDate();
    syncViewFromDate(m_selectedDate);

    initDatabase();
    loadAll();

    if (m_settings) {
        connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
            syncViewFromDate(m_selectedDate);
            emit updated();
        });
    }

    m_reminderTimer.setInterval(30000);
    connect(&m_reminderTimer, &QTimer::timeout, this, &PlannerModule::checkReminders);
    m_reminderTimer.start();
    checkReminders();
}

PlannerModule::~PlannerModule()
{
    if (m_db.isOpen())
        m_db.close();
}

bool PlannerModule::useSolar() const
{
    return !m_settings || m_settings->calendarType() != QStringLiteral("gregorian");
}

bool PlannerModule::isPersian() const
{
    return m_settings && m_settings->language() == QStringLiteral("fa");
}

bool PlannerModule::usePersianDigits() const
{
    return isPersian() && (!m_settings || m_settings->persianDigits());
}

int PlannerModule::weekStartQtDay() const
{
    const QString w = m_settings ? m_settings->weekStartDay() : QStringLiteral("saturday");
    if (w == QStringLiteral("sunday")) return 7;
    if (w == QStringLiteral("monday")) return 1;
    return 6; // Saturday
}

void PlannerModule::syncViewFromDate(const QDate &date)
{
    if (useSolar()) {
        const auto j = SolarCalendar::fromGregorian(date);
        m_viewYear = j.year;
        m_viewMonth = j.month;
    } else {
        m_viewYear = date.year();
        m_viewMonth = date.month();
    }
}

void PlannerModule::initDatabase()
{
    const QString dataDir = m_settings ? m_settings->dataDir() : QDir::tempPath();
    QDir().mkpath(dataDir);
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(dataDir + "/planner.db");
    if (!m_db.open())
        return;

    QSqlQuery q(m_db);
    q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS events ("
        "id TEXT PRIMARY KEY, title TEXT NOT NULL, notes TEXT, "
        "start_iso TEXT NOT NULL, end_iso TEXT NOT NULL, "
        "all_day INTEGER DEFAULT 0, repeat_rule TEXT DEFAULT 'none', remind_min INTEGER DEFAULT 10)"));
    q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS todos ("
        "id TEXT PRIMARY KEY, title TEXT NOT NULL, due_date TEXT, done INTEGER DEFAULT 0)"));
    q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS notes ("
        "day_iso TEXT PRIMARY KEY, body TEXT)"));
}

void PlannerModule::loadAll()
{
    m_events.clear();
    m_todos.clear();
    m_notes.clear();
    if (!m_db.isOpen()) return;

    {
        QSqlQuery q(m_db);
        q.exec(QStringLiteral("SELECT id, title, notes, start_iso, end_iso, all_day, repeat_rule, remind_min FROM events"));
        while (q.next()) {
            PlannerEvent ev;
            ev.id = q.value(0).toString();
            ev.title = q.value(1).toString();
            ev.notes = q.value(2).toString();
            ev.start = QDateTime::fromString(q.value(3).toString(), Qt::ISODate);
            ev.end = QDateTime::fromString(q.value(4).toString(), Qt::ISODate);
            ev.allDay = q.value(5).toInt() != 0;
            ev.repeatRule = q.value(6).toString();
            ev.remindMinutes = q.value(7).toInt();
            m_events.append(ev);
        }
    }
    {
        QSqlQuery q(m_db);
        q.exec(QStringLiteral("SELECT id, title, due_date, done FROM todos"));
        while (q.next()) {
            PlannerTodo td;
            td.id = q.value(0).toString();
            td.title = q.value(1).toString();
            td.dueDate = q.value(2).toString();
            td.done = q.value(3).toInt() != 0;
            m_todos.append(td);
        }
    }
    {
        QSqlQuery q(m_db);
        q.exec(QStringLiteral("SELECT day_iso, body FROM notes"));
        while (q.next()) {
            m_notes.insert(q.value(0).toString(), q.value(1).toString());
        }
    }
    emit updated();
}

int PlannerModule::viewYear() const { return m_viewYear; }
int PlannerModule::viewMonth() const { return m_viewMonth; }

QString PlannerModule::monthTitle() const
{
    if (useSolar())
        return SolarCalendar::formatHeading(m_viewYear, m_viewMonth, isPersian(), usePersianDigits());
    const QString s = QLocale::c().monthName(m_viewMonth) + QStringLiteral(" ") + QString::number(m_viewYear);
    return usePersianDigits() ? LocalizationManager::toPersianDigits(s) : s;
}

QString PlannerModule::selectedDate() const { return m_selectedDate.toString(Qt::ISODate); }

QString PlannerModule::selectedDateHeading() const
{
    return SolarCalendar::formatFullDate(m_selectedDate, useSolar(), isPersian(), usePersianDigits());
}

bool PlannerModule::selectedIsToday() const
{
    return m_selectedDate == QDate::currentDate();
}

QStringList PlannerModule::weekdayHeaders() const
{
    QStringList out;
    const int start = weekStartQtDay(); // 1=Mon..7=Sun
    const bool fa = isPersian();
    for (int i = 0; i < 7; ++i) {
        const int dow = ((start - 1 + i) % 7) + 1;
        out.append(SolarCalendar::weekdayShort(dow, fa));
    }
    return out;
}

QVariantList PlannerModule::dayChips() const
{
    QVariantList chips;
    const bool fa = isPersian();
    const bool faNum = usePersianDigits();
    const bool solar = useSolar();
    const QDate today = QDate::currentDate();
    auto num = [&](const QString &s) { return faNum ? LocalizationManager::toPersianDigits(s) : s; };

    // 1. Dual Date Chip (Blue)
    if (!m_settings || m_settings->solarDualDate()) {
        QVariantMap c;
        c["kind"] = QStringLiteral("dual");
        c["text"] = SolarCalendar::formatDualDate(m_selectedDate, solar, fa, faNum);
        chips.append(c);
    }

    const auto info = SolarCalendar::iranInfoFor(m_selectedDate);

    // 2. Official Holiday Chip (Rose/Red)
    if ((!m_settings || m_settings->solarHolidays()) && info.isOfficialHoliday()) {
        QVariantMap c;
        c["kind"] = QStringLiteral("holiday");
        c["text"] = fa ? info.holidayFa : info.holidayEn;
        chips.append(c);
    }

    // 3. Cultural / Religious Occasion Chip (Lavender)
    if ((!m_settings || m_settings->solarEvents()) && !info.occasionFa.isEmpty()) {
        QVariantMap c;
        c["kind"] = QStringLiteral("occasion");
        c["text"] = fa ? info.occasionFa : info.occasionEn;
        chips.append(c);
    }

    // 4. Nowruz Countdown Chip (Green/Teal)
    if (m_settings && m_settings->solarNowruz()) {
        const int days = SolarCalendar::daysUntilNowruz(today);
        if (days > 0) {
            QVariantMap c;
            c["kind"] = QStringLiteral("nowruz");
            c["text"] = fa
                ? num(QStringLiteral("%1 روز تا نوروز").arg(days))
                : QStringLiteral("Nowruz · %1d").arg(days);
            chips.append(c);
        }
    }

    // 5. Next Holiday Countdown Chip (Amber, skips Thu/Fri)
    if (m_settings && m_settings->solarNextHoliday()) {
        const auto nh = SolarCalendar::nextHoliday(today);
        if (nh.valid) {
            QVariantMap c;
            c["kind"] = QStringLiteral("nextHoliday");
            const QString title = (fa ? nh.titleFa : nh.titleEn).section(QStringLiteral(" · "), 0, 0);
            c["text"] = fa
                ? num(QStringLiteral("%1 روز تا %2").arg(nh.days).arg(title))
                : QStringLiteral("%1 · %2d").arg(title).arg(nh.days);
            chips.append(c);
        }
    }

    return chips;
}

int PlannerModule::pendingTodoCount() const
{
    const QString iso = m_selectedDate.toString(Qt::ISODate);
    int n = 0;
    for (const auto &td : m_todos) {
        if (!td.done && (td.dueDate == iso || td.dueDate.isEmpty()))
            ++n;
    }
    return n;
}

void PlannerModule::setSelectedDate(const QString &isoDate)
{
    const QDate d = QDate::fromString(isoDate, Qt::ISODate);
    if (!d.isValid() || d == m_selectedDate) return;
    m_selectedDate = d;
    syncViewFromDate(d);
    emit updated();
}

void PlannerModule::prevMonth()
{
    if (useSolar()) {
        --m_viewMonth;
        if (m_viewMonth < 1) { m_viewMonth = 12; --m_viewYear; }
    } else {
        const QDate d = QDate(m_viewYear, m_viewMonth, 1).addMonths(-1);
        m_viewYear = d.year();
        m_viewMonth = d.month();
    }
    emit updated();
}

void PlannerModule::nextMonth()
{
    if (useSolar()) {
        ++m_viewMonth;
        if (m_viewMonth > 12) { m_viewMonth = 1; ++m_viewYear; }
    } else {
        const QDate d = QDate(m_viewYear, m_viewMonth, 1).addMonths(1);
        m_viewYear = d.year();
        m_viewMonth = d.month();
    }
    emit updated();
}

void PlannerModule::goToday()
{
    m_selectedDate = QDate::currentDate();
    syncViewFromDate(m_selectedDate);
    emit updated();
}

bool PlannerModule::eventOccursOn(const PlannerEvent &ev, const QDate &day) const
{
    const QDate startDay = ev.start.date();
    const QDate endDay = ev.end.date();
    if (day < startDay) return false;
    if (day >= startDay && day <= endDay) return true;

    if (ev.repeatRule == "daily") return true;
    if (ev.repeatRule == "weekdays") return day.dayOfWeek() >= 1 && day.dayOfWeek() <= 5;
    if (ev.repeatRule == "weekly") return day.dayOfWeek() == startDay.dayOfWeek();
    if (ev.repeatRule == "monthly") return day.day() == std::min(startDay.day(), day.daysInMonth());
    if (ev.repeatRule == "yearly") return day.month() == startDay.month() && day.day() == std::min(startDay.day(), day.daysInMonth());
    return false;
}

QVariantList PlannerModule::monthGrid() const
{
    QVariantList grid;
    const bool solar = useSolar();
    const bool faNum = usePersianDigits();
    const bool fridayRed = !m_settings || m_settings->solarFridayRed();
    const bool showHolidays = !m_settings || m_settings->solarHolidays();

    const QDate firstOfMonth = solar
        ? SolarCalendar::toGregorian(m_viewYear, m_viewMonth, 1)
        : QDate(m_viewYear, m_viewMonth, 1);

    const int startDow = weekStartQtDay(); // 1..7
    const int offset = (firstOfMonth.dayOfWeek() - startDow + 7) % 7;
    const QDate gridStart = firstOfMonth.addDays(-offset);
    const QDate today = QDate::currentDate();

    for (int i = 0; i < 42; ++i) {
        const QDate d = gridStart.addDays(i);
        const QString iso = d.toString(Qt::ISODate);
        bool hasEvent = false;
        for (const auto &ev : m_events) {
            if (eventOccursOn(ev, d)) { hasEvent = true; break; }
        }
        bool hasUnfinishedTodo = false;
        for (const auto &td : m_todos) {
            if (!td.done && td.dueDate == iso) { hasUnfinishedTodo = true; break; }
        }

        int displayDay = d.day();
        bool inMonth = (d.month() == m_viewMonth);
        if (solar) {
            const auto j = SolarCalendar::fromGregorian(d);
            displayDay = j.day;
            inMonth = (j.month == m_viewMonth && j.year == m_viewYear);
        }

        const auto iran = SolarCalendar::iranInfoFor(d);
        const bool isFriday = (d.dayOfWeek() == 5);
        const bool isRedDay = (fridayRed && isFriday) || (showHolidays && iran.isOfficialHoliday());

        QVariantMap cell;
        cell["iso"] = iso;
        cell["day"] = displayDay;
        cell["dayText"] = faNum ? LocalizationManager::toPersianDigits(QString::number(displayDay))
                                : QString::number(displayDay);
        cell["inMonth"] = inMonth;
        cell["isToday"] = (d == today);
        cell["isSelected"] = (d == m_selectedDate);
        cell["isFriday"] = isFriday;
        cell["isHoliday"] = iran.isOfficialHoliday();
        cell["isRedDay"] = isRedDay;
        cell["hasEvent"] = hasEvent;
        cell["hasUnfinishedTodo"] = hasUnfinishedTodo;
        cell["hasNote"] = !m_notes.value(iso).trimmed().isEmpty();
        grid.append(cell);
    }
    return grid;
}

QVariantList PlannerModule::selectedEvents() const
{
    QVector<PlannerEvent> list;
    for (const auto &ev : m_events) {
        if (eventOccursOn(ev, m_selectedDate))
            list.append(ev);
    }
    std::sort(list.begin(), list.end(), [](const PlannerEvent &a, const PlannerEvent &b) {
        if (a.allDay != b.allDay) return a.allDay;
        return a.start.time() < b.start.time();
    });

    const QDateTime now = QDateTime::currentDateTime();
    const bool fa = isPersian();
    const bool faNum = usePersianDigits();
    QVariantList out;
    for (const auto &ev : list) {
        QDateTime occStart(m_selectedDate, ev.start.time());
        QDateTime occEnd(m_selectedDate, ev.end.time());
        if (occEnd <= occStart) occEnd = occStart.addSecs(3600);
        QString range = ev.allDay
            ? (fa ? QStringLiteral("تمام روز") : QStringLiteral("All day"))
            : QStringLiteral("%1 – %2").arg(ev.start.toString("HH:mm"), ev.end.toString("HH:mm"));
        if (faNum) range = LocalizationManager::toPersianDigits(range);

        QVariantMap m;
        m["id"] = ev.id;
        m["title"] = ev.title;
        m["notes"] = ev.notes;
        m["allDay"] = ev.allDay;
        m["timeRange"] = range;
        m["repeatRule"] = ev.repeatRule;
        m["remindMinutes"] = ev.remindMinutes;
        m["ended"] = !ev.allDay && occEnd < now;
        m["ongoing"] = !ev.allDay && occStart <= now && now <= occEnd;
        m["isRtlText"] = LocalizationManager::containsPersian(ev.title);
        out.append(m);
    }
    return out;
}

QVariantList PlannerModule::selectedTodos() const
{
    const QString iso = m_selectedDate.toString(Qt::ISODate);
    QVariantList out;
    for (const auto &td : m_todos) {
        if (td.dueDate == iso || td.dueDate.isEmpty()) {
            QVariantMap m;
            m["id"] = td.id;
            m["title"] = td.title;
            m["anytime"] = td.dueDate.isEmpty();
            m["done"] = td.done;
            m["isRtlText"] = LocalizationManager::containsPersian(td.title);
            out.append(m);
        }
    }
    return out;
}

QString PlannerModule::selectedNote() const
{
    return m_notes.value(m_selectedDate.toString(Qt::ISODate));
}

void PlannerModule::setSelectedNote(const QString &noteText)
{
    const QString iso = m_selectedDate.toString(Qt::ISODate);
    if (m_notes.value(iso) == noteText) return;
    m_notes.insert(iso, noteText);
    if (m_db.isOpen()) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO notes (day_iso, body) VALUES (?, ?)"));
        q.addBindValue(iso);
        q.addBindValue(noteText);
        q.exec();
    }
    emit updated();
}

QString PlannerModule::collapsedSummary() const
{
    const QDate today = QDate::currentDate();
    const QDateTime now = QDateTime::currentDateTime();
    const bool fa = isPersian();
    const bool faNum = usePersianDigits();
    auto num = [&](const QString &s) { return faNum ? LocalizationManager::toPersianDigits(s) : s; };

    // 1. Event ongoing or starting within 60 minutes
    for (const auto &ev : m_events) {
        if (!eventOccursOn(ev, today) || ev.allDay) continue;
        QDateTime st(today, ev.start.time());
        QDateTime en(today, ev.end.time());
        if (st <= now && now <= en) {
            const int minsLeft = std::max<int>(1, static_cast<int>(now.secsTo(en) / 60));
            return num(fa
                ? QStringLiteral("%1 · %2 دقیقه").arg(ev.title.left(16)).arg(minsLeft)
                : QStringLiteral("%1 · %2m left").arg(ev.title.left(18)).arg(minsLeft));
        }
        const qint64 untilMin = now.secsTo(st) / 60;
        if (untilMin >= 0 && untilMin <= 60) {
            return num(fa
                ? QStringLiteral("%1 در %2 دقیقه").arg(ev.title.left(16)).arg(untilMin)
                : QStringLiteral("%1 in %2m").arg(ev.title.left(18)).arg(untilMin));
        }
    }

    // 2. Unfinished todos today
    const QString todayIso = today.toString(Qt::ISODate);
    int pendingTodos = 0;
    for (const auto &td : m_todos) {
        if (!td.done && (td.dueDate == todayIso || td.dueDate.isEmpty()))
            ++pendingTodos;
    }
    if (pendingTodos > 0) {
        return num(fa
            ? QStringLiteral("%1 کار").arg(pendingTodos)
            : QStringLiteral("%1 to-do%2").arg(pendingTodos).arg(pendingTodos == 1 ? "" : "s"));
    }

    // 3. Today's Iranian holiday if enabled
    if (useSolar() && (!m_settings || m_settings->solarHolidays())) {
        const auto iran = SolarCalendar::iranInfoFor(today);
        if (iran.isOfficialHoliday())
            return (fa ? iran.holidayFa : iran.holidayEn).left(18);
    }

    return {};
}

void PlannerModule::addEvent(const QString &title,
                             const QString &startTimeHHmm,
                             const QString &endTimeHHmm,
                             bool allDay,
                             const QString &repeatRule,
                             int remindMinutes,
                             const QString &notes)
{
    if (title.trimmed().isEmpty()) return;
    const QTime st = QTime::fromString(startTimeHHmm, QStringLiteral("HH:mm"));
    const QTime en = QTime::fromString(endTimeHHmm, QStringLiteral("HH:mm"));

    PlannerEvent ev;
    ev.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.title = title.trimmed();
    ev.notes = notes.trimmed();
    ev.allDay = allDay;
    ev.start = QDateTime(m_selectedDate, allDay ? QTime(0, 0) : (st.isValid() ? st : QTime(9, 0)));
    ev.end = QDateTime(m_selectedDate, allDay ? QTime(23, 59) : (en.isValid() ? en : ev.start.time().addSecs(3600)));
    ev.repeatRule = repeatRule.isEmpty() ? QStringLiteral("none") : repeatRule;
    ev.remindMinutes = remindMinutes;

    m_events.append(ev);
    if (m_db.isOpen()) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "INSERT INTO events (id, title, notes, start_iso, end_iso, all_day, repeat_rule, remind_min) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
        q.addBindValue(ev.id);
        q.addBindValue(ev.title);
        q.addBindValue(ev.notes);
        q.addBindValue(ev.start.toString(Qt::ISODate));
        q.addBindValue(ev.end.toString(Qt::ISODate));
        q.addBindValue(ev.allDay ? 1 : 0);
        q.addBindValue(ev.repeatRule);
        q.addBindValue(ev.remindMinutes);
        q.exec();
    }
    emit updated();
}

void PlannerModule::deleteEvent(const QString &id)
{
    for (int i = 0; i < m_events.size(); ++i) {
        if (m_events[i].id == id) {
            m_events.removeAt(i);
            break;
        }
    }
    if (m_db.isOpen()) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("DELETE FROM events WHERE id = ?"));
        q.addBindValue(id);
        q.exec();
    }
    emit updated();
}

void PlannerModule::addTodo(const QString &title, bool anytime)
{
    if (title.trimmed().isEmpty()) return;
    PlannerTodo td;
    td.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    td.title = title.trimmed();
    td.dueDate = anytime ? QString() : m_selectedDate.toString(Qt::ISODate);
    td.done = false;
    m_todos.append(td);
    if (m_db.isOpen()) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("INSERT INTO todos (id, title, due_date, done) VALUES (?, ?, ?, 0)"));
        q.addBindValue(td.id);
        q.addBindValue(td.title);
        q.addBindValue(td.dueDate);
        q.exec();
    }
    emit updated();
}

void PlannerModule::toggleTodo(const QString &id)
{
    for (auto &td : m_todos) {
        if (td.id == id) {
            td.done = !td.done;
            if (m_db.isOpen()) {
                QSqlQuery q(m_db);
                q.prepare(QStringLiteral("UPDATE todos SET done = ? WHERE id = ?"));
                q.addBindValue(td.done ? 1 : 0);
                q.addBindValue(id);
                q.exec();
            }
            emit updated();
            return;
        }
    }
}

void PlannerModule::deleteTodo(const QString &id)
{
    for (int i = 0; i < m_todos.size(); ++i) {
        if (m_todos[i].id == id) {
            m_todos.removeAt(i);
            break;
        }
    }
    if (m_db.isOpen()) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("DELETE FROM todos WHERE id = ?"));
        q.addBindValue(id);
        q.exec();
    }
    emit updated();
}

void PlannerModule::checkReminders()
{
    if (!m_controller) return;
    const QDate today = QDate::currentDate();
    const QDateTime now = QDateTime::currentDateTime();
    const bool fa = isPersian();

    for (const auto &ev : m_events) {
        if (ev.remindMinutes < 0 || ev.allDay || !eventOccursOn(ev, today))
            continue;
        const QDateTime startDt(today, ev.start.time());
        const QDateTime remindDt = startDt.addSecs(-ev.remindMinutes * 60);
        const QString fireKey = ev.id + "|" + today.toString(Qt::ISODate);

        if (!m_firedReminders.contains(fireKey) && now >= remindDt && now <= startDt.addSecs(120)) {
            m_firedReminders.insert(fireKey);
            m_controller->showAlert(
                fa ? QStringLiteral("رویداد پیش‌رو: %1").arg(ev.title)
                   : QStringLiteral("Upcoming: %1").arg(ev.title),
                fa ? QStringLiteral("شروع در ساعت %1").arg(LocalizationManager::toPersianDigits(ev.start.toString("HH:mm")))
                   : QStringLiteral("Starts at %1").arg(ev.start.toString("HH:mm")),
                QStringLiteral("warning"), 8000, QStringLiteral("planner"));
        }
    }
}

QString PlannerModule::exportIcsPath() const
{
    const QString outPath = (m_settings ? m_settings->dataDir() : QDir::tempPath()) + "/atoll-planner-export.ics";
    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return {};

    QString ics = QStringLiteral("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Atoll//Planner//EN\r\n");
    for (const auto &ev : m_events) {
        ics += QStringLiteral("BEGIN:VEVENT\r\nUID:%1\r\nSUMMARY:%2\r\nDTSTART:%3\r\nDTEND:%4\r\nEND:VEVENT\r\n")
            .arg(ev.id, ev.title,
                 ev.start.toString(QStringLiteral("yyyyMMdd'T'HHmmss")),
                 ev.end.toString(QStringLiteral("yyyyMMdd'T'HHmmss")));
    }
    ics += QStringLiteral("END:VCALENDAR\r\n");
    f.write(ics.toUtf8());
    return outPath;
}

} // namespace Atoll
