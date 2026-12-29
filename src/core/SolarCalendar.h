#pragma once

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {

struct JalaliDate {
    int year = 1405;
    int month = 1; // 1..12
    int day = 1;   // 1..31

    bool isValid() const { return year >= 1 && month >= 1 && month <= 12 && day >= 1 && day <= 31; }
    bool operator==(const JalaliDate &o) const { return year == o.year && month == o.month && day == o.day; }
};

struct IranDayInfo {
    QString holidayFa;
    QString holidayEn;
    QString occasionFa;
    QString occasionEn;
    bool isOfficialHoliday() const { return !holidayFa.isEmpty(); }
};

struct NextHolidayInfo {
    bool valid = false;
    int days = 0;
    QString titleFa;
    QString titleEn;
    QDate date;
};

class SolarCalendar {
public:
    // Exact Jalali (Solar Hijri) <-> Gregorian conversion (33-year Birashk / Borkowski cycle)
    static JalaliDate fromGregorian(const QDate &date);
    static QDate toGregorian(int jy, int jm, int jd);
    static bool isLeapYear(int jy);
    static int daysInMonth(int jy, int jm);

    static QString monthName(int jm, bool persian);
    static QString weekdayShort(int qtDayOfWeek, bool persian); // qtDayOfWeek: 1=Mon..7=Sun
    static QString weekdayFull(int qtDayOfWeek, bool persian);

    static QString formatHeading(int jy, int jm, bool persian, bool persianDigits);
    static QString formatFullDate(const QDate &date, bool solar, bool persian, bool persianDigits);
    static QString formatDualDate(const QDate &date, bool primaryIsSolar, bool persian, bool persianDigits);
    static QString formatClockDate(const QDate &date, bool solar, bool persian, bool persianDigits);

    // Iranian Civil Calendar (ported from Orbit IranDates.cs, bilingual FA & EN)
    static IranDayInfo iranInfoFor(const QDate &date);
    static int daysUntilNowruz(const QDate &today);
    static NextHolidayInfo nextHoliday(const QDate &today);

    // Convenience helper for Quick Tools Date Converter (accepts "1405/10/02" or "2026-12-23")
    static QVariantMap convertDateString(const QString &input, bool persian, bool persianDigits);
};

} // namespace Atoll
