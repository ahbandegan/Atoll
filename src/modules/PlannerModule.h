#pragma once

#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QSqlDatabase>
#include <QTimer>
#include <QVariantList>

namespace Atoll {

class AppController;
class SettingsManager;

struct PlannerEvent {
    QString id;
    QString title;
    QString notes;
    QDateTime start;
    QDateTime end;
    bool allDay = false;
    QString repeatRule = QStringLiteral("none"); // none | daily | weekdays | weekly | monthly | yearly
    int remindMinutes = 10; // -1 = none
};

struct PlannerTodo {
    QString id;
    QString title;
    QString dueDate; // yyyy-MM-dd or "" for Anytime
    bool done = false;
};

class PlannerModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(int viewYear READ viewYear NOTIFY updated)
    Q_PROPERTY(int viewMonth READ viewMonth NOTIFY updated)
    Q_PROPERTY(QString monthTitle READ monthTitle NOTIFY updated)
    Q_PROPERTY(QString selectedDate READ selectedDate WRITE setSelectedDate NOTIFY updated)
    Q_PROPERTY(QString selectedDateHeading READ selectedDateHeading NOTIFY updated)
    Q_PROPERTY(bool selectedIsToday READ selectedIsToday NOTIFY updated)
    Q_PROPERTY(QStringList weekdayHeaders READ weekdayHeaders NOTIFY updated)
    Q_PROPERTY(QVariantList dayChips READ dayChips NOTIFY updated)
    Q_PROPERTY(int pendingTodoCount READ pendingTodoCount NOTIFY updated)
    Q_PROPERTY(QVariantList monthGrid READ monthGrid NOTIFY updated)
    Q_PROPERTY(QVariantList selectedEvents READ selectedEvents NOTIFY updated)
    Q_PROPERTY(QVariantList selectedTodos READ selectedTodos NOTIFY updated)
    Q_PROPERTY(QString selectedNote READ selectedNote WRITE setSelectedNote NOTIFY updated)
    Q_PROPERTY(QString collapsedSummary READ collapsedSummary NOTIFY updated)

public:
    explicit PlannerModule(SettingsManager *settings,
                           AppController *controller,
                           QObject *parent = nullptr);
    ~PlannerModule() override;

    int viewYear() const;
    int viewMonth() const;
    QString monthTitle() const;
    QString selectedDate() const;
    void setSelectedDate(const QString &isoDate);
    QString selectedDateHeading() const;
    bool selectedIsToday() const;
    QStringList weekdayHeaders() const;
    QVariantList dayChips() const;
    int pendingTodoCount() const;

    QVariantList monthGrid() const;
    QVariantList selectedEvents() const;
    QVariantList selectedTodos() const;
    QString selectedNote() const;
    void setSelectedNote(const QString &noteText);
    QString collapsedSummary() const;

    Q_INVOKABLE void prevMonth();
    Q_INVOKABLE void nextMonth();
    Q_INVOKABLE void goToday();

    Q_INVOKABLE void addEvent(const QString &title,
                              const QString &startTimeHHmm,
                              const QString &endTimeHHmm,
                              bool allDay,
                              const QString &repeatRule,
                              int remindMinutes,
                              const QString &notes = {});
    Q_INVOKABLE void deleteEvent(const QString &id);

    Q_INVOKABLE void addTodo(const QString &title, bool anytime = false);
    Q_INVOKABLE void toggleTodo(const QString &id);
    Q_INVOKABLE void deleteTodo(const QString &id);

    Q_INVOKABLE QString exportIcsPath() const;

signals:
    void updated();

private:
    void initDatabase();
    void loadAll();
    void checkReminders();
    bool eventOccursOn(const PlannerEvent &ev, const QDate &day) const;
    bool useSolar() const;
    bool isPersian() const;
    bool usePersianDigits() const;
    int weekStartQtDay() const;
    void syncViewFromDate(const QDate &date);

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;

    QSqlDatabase m_db;
    QString m_connectionName;
    int m_viewYear = 2026;
    int m_viewMonth = 1;
    QDate m_selectedDate;

    QVector<PlannerEvent> m_events;
    QVector<PlannerTodo> m_todos;
    QHash<QString, QString> m_notes; // yyyy-MM-dd -> text
    QSet<QString> m_firedReminders;

    QTimer m_reminderTimer;
};

} // namespace Atoll
