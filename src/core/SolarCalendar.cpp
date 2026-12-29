#include "SolarCalendar.h"
#include "LocalizationManager.h"

#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <array>

namespace Atoll {

namespace {

// Verified Kazimierz M. Borkowski / Jalaali-JS algorithm (exact for Iranian calendar 1178..1633 SH)
struct JalaliBreakResult {
    int leap = 0;
    int gy = 0;
    int march = 0;
};

JalaliBreakResult jalCal(int jy)
{
    static constexpr int breaks[] = {
        -61, 9, 38, 199, 426, 686, 756, 818, 1111, 1181,
        1210, 1635, 2060, 2097, 2192, 2262, 2324, 2394, 2456, 3178
    };
    const int bl = static_cast<int>(sizeof(breaks) / sizeof(breaks[0]));
    const int gy = jy + 621;
    int leapJ = -14;
    int jp = breaks[0];
    int jump = 0;

    for (int i = 1; i < bl; ++i) {
        const int jm = breaks[i];
        jump = jm - jp;
        if (jy < jm)
            break;
        leapJ += (jump / 33) * 8 + ((jump % 33) / 4);
        jp = jm;
    }

    int n = jy - jp;
    leapJ += (n / 33) * 8 + (((n % 33) + 3) / 4);
    if ((jump % 33) == 4 && (jump - n) == 4)
        ++leapJ;

    const int leapG = (gy / 4) - (((gy / 100) + 1) * 3 / 4) - 150;
    const int march = 20 + leapJ - leapG;

    if (jump - n < 6)
        n = n - jump + ((jump + 4) / 33) * 33;
    int leap = ((((n + 1) % 33) - 1) % 4);
    if (leap == -1)
        leap = 4;

    return { leap, gy, march };
}

qint64 g2d(int gy, int gm, int gd)
{
    qint64 d = ((gy + (gm - 8) / 6 + 100100) * 1461) / 4
        + (153 * ((gm + 9) % 12) + 2) / 5
        + gd - 34840408;
    d = d - (((gy + 100100 + (gm - 8) / 6) / 100) * 3) / 4 + 752;
    return d;
}

void d2g(qint64 jdn, int &gy, int &gm, int &gd)
{
    qint64 j = 4 * jdn + 139361631;
    j = j + ((((4 * jdn + 183187720) / 146097) * 3) / 4) * 4 - 3908;
    const qint64 i = ((j % 1461) / 4) * 5 + 308;
    gd = static_cast<int>((i % 153) / 5 + 1);
    gm = static_cast<int>(((i / 153) % 12) + 1);
    gy = static_cast<int>(j / 1461 - 100100 + (8 - gm) / 6);
}

qint64 j2d(int jy, int jm, int jd)
{
    const auto r = jalCal(jy);
    return g2d(r.gy, 3, r.march) + (jm - 1) * 31 - (jm / 7) * (jm - 7) + jd - 1;
}

JalaliDate d2j(qint64 jdn)
{
    int gy = 0, gm = 0, gd = 0;
    d2g(jdn, gy, gm, gd);
    int jy = gy - 621;
    const auto r = jalCal(jy);
    const qint64 jdn1f = g2d(gy, 3, r.march);
    qint64 k = jdn - jdn1f;
    if (k >= 0) {
        if (k <= 185) {
            const int jm = static_cast<int>(1 + k / 31);
            const int jd = static_cast<int>((k % 31) + 1);
            return { jy, jm, jd };
        }
        k -= 186;
    } else {
        --jy;
        k += 179;
        if (r.leap == 1)
            ++k;
    }
    const int jm = static_cast<int>(7 + k / 30);
    const int jd = static_cast<int>((k % 30) + 1);
    return { jy, jm, jd };
}

struct BilingualEvent {
    QString fa;
    QString en;
};

struct IranDb {
    QHash<int, BilingualEvent> fixedHolidays;
    QHash<int, BilingualEvent> fixedEvents;
    QHash<int, BilingualEvent> lunarHolidays;
    QHash<int, BilingualEvent> lunarEvents;

    IranDb()
    {
        // Fixed Solar Holidays (MMDD)
        fixedHolidays.insert(101, { QStringLiteral("نوروز"), QStringLiteral("Nowruz") });
        fixedHolidays.insert(102, { QStringLiteral("نوروز"), QStringLiteral("Nowruz") });
        fixedHolidays.insert(103, { QStringLiteral("نوروز"), QStringLiteral("Nowruz") });
        fixedHolidays.insert(104, { QStringLiteral("نوروز"), QStringLiteral("Nowruz") });
        fixedHolidays.insert(112, { QStringLiteral("روز جمهوری اسلامی ایران"), QStringLiteral("Islamic Republic Day") });
        fixedHolidays.insert(113, { QStringLiteral("روز طبیعت · سیزده‌به‌در"), QStringLiteral("Nature Day · Sizdah Be-dar") });
        fixedHolidays.insert(314, { QStringLiteral("رحلت امام خمینی"), QStringLiteral("Demise of Imam Khomeini") });
        fixedHolidays.insert(315, { QStringLiteral("قیام ۱۵ خرداد"), QStringLiteral("15 Khordad Uprising") });
        fixedHolidays.insert(1122, { QStringLiteral("پیروزی انقلاب اسلامی"), QStringLiteral("Islamic Revolution Day") });
        fixedHolidays.insert(1229, { QStringLiteral("ملی شدن صنعت نفت"), QStringLiteral("Oil Nationalization Day") });

        // Fixed Cultural & National Occasions (MMDD)
        fixedEvents.insert(106, { QStringLiteral("زادروز زرتشت"), QStringLiteral("Birthday of Zoroaster") });
        fixedEvents.insert(107, { QStringLiteral("روز هنرهای نمایشی"), QStringLiteral("Performing Arts Day") });
        fixedEvents.insert(118, { QStringLiteral("روز سلامتی"), QStringLiteral("World Health Day") });
        fixedEvents.insert(120, { QStringLiteral("روز ملی فناوری هسته‌ای"), QStringLiteral("National Nuclear Technology Day") });
        fixedEvents.insert(125, { QStringLiteral("بزرگداشت عطار"), QStringLiteral("Attar Commemoration Day") });
        fixedEvents.insert(129, { QStringLiteral("روز ارتش"), QStringLiteral("Army Day") });
        fixedEvents.insert(201, { QStringLiteral("بزرگداشت سعدی"), QStringLiteral("Saadi Commemoration Day") });
        fixedEvents.insert(203, { QStringLiteral("بزرگداشت شیخ بهایی"), QStringLiteral("Sheikh Bahai Day") });
        fixedEvents.insert(209, { QStringLiteral("روز شوراها"), QStringLiteral("Councils Day") });
        fixedEvents.insert(210, { QStringLiteral("روز ملی خلیج فارس"), QStringLiteral("Persian Gulf National Day") });
        fixedEvents.insert(211, { QStringLiteral("روز کارگر"), QStringLiteral("Labor Day") });
        fixedEvents.insert(212, { QStringLiteral("روز معلم"), QStringLiteral("Teachers' Day") });
        fixedEvents.insert(215, { QStringLiteral("روز شیراز"), QStringLiteral("Shiraz Day") });
        fixedEvents.insert(225, { QStringLiteral("بزرگداشت فردوسی"), QStringLiteral("Ferdowsi Commemoration Day") });
        fixedEvents.insert(228, { QStringLiteral("بزرگداشت خیام"), QStringLiteral("Khayyam Commemoration Day") });
        fixedEvents.insert(301, { QStringLiteral("بزرگداشت ملاصدرا"), QStringLiteral("Mulla Sadra Day") });
        fixedEvents.insert(303, { QStringLiteral("آزادسازی خرمشهر"), QStringLiteral("Liberation of Khorramshahr") });
        fixedEvents.insert(304, { QStringLiteral("روز مقاومت و پایداری"), QStringLiteral("Resistance Day") });
        fixedEvents.insert(320, { QStringLiteral("روز صنایع دستی"), QStringLiteral("Handicrafts Day") });
        fixedEvents.insert(325, { QStringLiteral("روز گل و گیاه"), QStringLiteral("Flowers & Plants Day") });
        fixedEvents.insert(401, { QStringLiteral("روز اصناف"), QStringLiteral("Guilds Day") });
        fixedEvents.insert(407, { QStringLiteral("روز قوهٔ قضاییه"), QStringLiteral("Judiciary Day") });
        fixedEvents.insert(410, { QStringLiteral("روز صنعت و معدن"), QStringLiteral("Industry & Mining Day") });
        fixedEvents.insert(413, { QStringLiteral("جشن تیرگان"), QStringLiteral("Tirgan Festival") });
        fixedEvents.insert(414, { QStringLiteral("روز قلم"), QStringLiteral("Pen Day") });
        fixedEvents.insert(422, { QStringLiteral("روز فناوری اطلاعات"), QStringLiteral("IT Day") });
        fixedEvents.insert(509, { QStringLiteral("روز اهدای خون"), QStringLiteral("Blood Donation Day") });
        fixedEvents.insert(514, { QStringLiteral("صدور فرمان مشروطیت"), QStringLiteral("Constitutional Revolution Day") });
        fixedEvents.insert(517, { QStringLiteral("روز خبرنگار"), QStringLiteral("Journalists' Day") });
        fixedEvents.insert(601, { QStringLiteral("روز پزشک"), QStringLiteral("Doctors' Day") });
        fixedEvents.insert(605, { QStringLiteral("روز داروساز"), QStringLiteral("Pharmacists' Day") });
        fixedEvents.insert(613, { QStringLiteral("بزرگداشت ابوریحان بیرونی"), QStringLiteral("Al-Biruni Commemoration Day") });
        fixedEvents.insert(621, { QStringLiteral("روز ملی سینما"), QStringLiteral("National Cinema Day") });
        fixedEvents.insert(627, { QStringLiteral("روز شعر و ادب فارسی"), QStringLiteral("Persian Poetry & Literature Day") });
        fixedEvents.insert(631, { QStringLiteral("آغاز هفتهٔ دفاع مقدس"), QStringLiteral("Sacred Defense Week") });
        fixedEvents.insert(701, { QStringLiteral("آغاز سال تحصیلی"), QStringLiteral("Start of Academic Year") });
        fixedEvents.insert(707, { QStringLiteral("روز آتش‌نشانی و ایمنی"), QStringLiteral("Firefighters' Day") });
        fixedEvents.insert(708, { QStringLiteral("بزرگداشت مولانا"), QStringLiteral("Rumi Commemoration Day") });
        fixedEvents.insert(716, { QStringLiteral("جشن مهرگان"), QStringLiteral("Mehregan Festival") });
        fixedEvents.insert(720, { QStringLiteral("بزرگداشت حافظ"), QStringLiteral("Hafez Commemoration Day") });
        fixedEvents.insert(726, { QStringLiteral("روز تربیت بدنی و ورزش"), QStringLiteral("Sports & Physical Education Day") });
        fixedEvents.insert(801, { QStringLiteral("روز آمار و برنامه‌ریزی"), QStringLiteral("Statistics & Planning Day") });
        fixedEvents.insert(813, { QStringLiteral("روز دانش‌آموز"), QStringLiteral("Students' Day") });
        fixedEvents.insert(814, { QStringLiteral("روز فرهنگ عمومی"), QStringLiteral("Public Culture Day") });
        fixedEvents.insert(824, { QStringLiteral("روز کتاب و کتاب‌خوانی"), QStringLiteral("Book & Reading Day") });
        fixedEvents.insert(916, { QStringLiteral("روز دانشجو"), QStringLiteral("University Students' Day") });
        fixedEvents.insert(925, { QStringLiteral("روز پژوهش"), QStringLiteral("Research Day") });
        fixedEvents.insert(930, { QStringLiteral("شب یلدا"), QStringLiteral("Yalda Night") });
        fixedEvents.insert(1004, { QStringLiteral("میلاد حضرت مسیح"), QStringLiteral("Christmas Day") });
        fixedEvents.insert(1005, { QStringLiteral("روز ایمنی در برابر زلزله"), QStringLiteral("Earthquake Safety Day") });
        fixedEvents.insert(1029, { QStringLiteral("روز هوای پاک"), QStringLiteral("Clean Air Day") });
        fixedEvents.insert(1112, { QStringLiteral("آغاز دههٔ فجر"), QStringLiteral("Fajr Decade Begins") });
        fixedEvents.insert(1119, { QStringLiteral("روز نیروی هوایی"), QStringLiteral("Air Force Day") });
        fixedEvents.insert(1205, { QStringLiteral("روز مهندس"), QStringLiteral("Engineers' Day") });
        fixedEvents.insert(1215, { QStringLiteral("روز درختکاری"), QStringLiteral("Arbor Day") });

        // Year-specific Lunar Holidays & Observed Occasions (1405 & 1406 SH, Institute of Geophysics, Univ. of Tehran)
        auto pair = [&](int d1405, int d1406, const char *fa, const char *en, bool holiday = true) {
            auto &map = holiday ? lunarHolidays : lunarEvents;
            BilingualEvent ev { QString::fromUtf8(fa), QString::fromUtf8(en) };
            if (d1405 > 0) map.insert(14050000 + d1405, ev);
            if (d1406 > 0) map.insert(14060000 + d1406, ev);
        };

        pair(101, 0,   "تعطیل عید فطر", "Eid al-Fitr Holiday");
        pair(125, 114, "شهادت امام صادق", "Martyrdom of Imam Sadiq");
        pair(306, 227, "عید قربان", "Eid al-Adha");
        pair(314, 304, "عید غدیر خم", "Eid al-Ghadir");
        pair(403, 324, "تاسوعای حسینی", "Tasu'a");
        pair(404, 325, "عاشورای حسینی", "Ashura");
        pair(513, 503, "اربعین حسینی", "Arba'een");
        pair(521, 511, "رحلت پیامبر اکرم و شهادت امام حسن مجتبی", "Demise of Prophet Muhammad");
        pair(522, 512, "شهادت امام رضا", "Martyrdom of Imam Reza");
        pair(530, 520, "شهادت امام حسن عسکری", "Martyrdom of Imam Hasan al-Askari");
        pair(608, 529, "میلاد پیامبر اکرم و امام صادق", "Birth of Prophet Muhammad");
        pair(822, 811, "شهادت حضرت فاطمه زهرا", "Martyrdom of Fatimah al-Zahra");
        pair(1002, 921, "میلاد امام علی · روز پدر", "Birth of Imam Ali · Father's Day");
        pair(1016, 1005, "مبعث پیامبر اکرم", "Mab'ath");
        pair(1104, 1023, "نیمهٔ شعبان", "Mid-Sha'ban");
        pair(1209, 1128, "شهادت امام علی", "Martyrdom of Imam Ali");
        pair(1219, 1208, "عید فطر", "Eid al-Fitr");
        pair(1220, 1209, "تعطیل عید فطر", "Eid al-Fitr Holiday");

        pair(130, 119, "میلاد حضرت معصومه", "Birth of Fatimah Masumeh", false);
        pair(209, 130, "میلاد امام رضا", "Birth of Imam Reza", false);
        pair(305, 226, "روز عرفه", "Day of Arafah", false);
        pair(326, 316, "آغاز سال هجری قمری", "Islamic New Year", false);
        pair(909, 828, "روز مادر", "Mother's Day", false);
        pair(1022, 1011, "میلاد امام حسین", "Birth of Imam Husayn", false);
        pair(1023, 1012, "میلاد حضرت عباس", "Birth of Abbas ibn Ali", false);
        pair(1024, 1013, "میلاد امام سجاد", "Birth of Imam Sajjad", false);
        pair(1119, 1108, "آغاز ماه رمضان", "Start of Ramadan", false);
        pair(1206, 1125, "شب قدر", "Laylat al-Qadr", false);
        pair(1208, 1127, "شب قدر", "Laylat al-Qadr", false);
        pair(1210, 1129, "شب قدر", "Laylat al-Qadr", false);
    }
};

const IranDb &iranDb()
{
    static const IranDb db;
    return db;
}

QString fmtNum(const QString &s, bool persianDigits)
{
    return persianDigits ? LocalizationManager::toPersianDigits(s) : s;
}

} // namespace

JalaliDate SolarCalendar::fromGregorian(const QDate &date)
{
    if (!date.isValid())
        return {};
    return d2j(g2d(date.year(), date.month(), date.day()));
}

QDate SolarCalendar::toGregorian(int jy, int jm, int jd)
{
    int gy = 0, gm = 0, gd = 0;
    d2g(j2d(jy, jm, jd), gy, gm, gd);
    return QDate(gy, gm, gd);
}

bool SolarCalendar::isLeapYear(int jy)
{
    return jalCal(jy).leap == 0;
}

int SolarCalendar::daysInMonth(int jy, int jm)
{
    if (jm <= 6) return 31;
    if (jm <= 11) return 30;
    return isLeapYear(jy) ? 30 : 29;
}

QString SolarCalendar::monthName(int jm, bool persian)
{
    static const std::array<const char *, 12> enNames = {
        "Farvardin", "Ordibehesht", "Khordad", "Tir", "Mordad", "Shahrivar",
        "Mehr", "Aban", "Azar", "Dey", "Bahman", "Esfand"
    };
    static const std::array<const char *, 12> faNames = {
        "فروردین", "اردیبهشت", "خرداد", "تیر", "مرداد", "شهریور",
        "مهر", "آبان", "آذر", "دی", "بهمن", "اسفند"
    };
    const int idx = qBound(1, jm, 12) - 1;
    return QString::fromUtf8(persian ? faNames[idx] : enNames[idx]);
}

QString SolarCalendar::weekdayShort(int qtDayOfWeek, bool persian)
{
    // Qt: 1=Mon, 2=Tue, 3=Wed, 4=Thu, 5=Fri, 6=Sat, 7=Sun
    static const std::array<const char *, 7> en = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    static const std::array<const char *, 7> fa = { "د", "س", "چ", "پ", "ج", "ش", "ی" };
    const int idx = qBound(1, qtDayOfWeek, 7) - 1;
    return QString::fromUtf8(persian ? fa[idx] : en[idx]);
}

QString SolarCalendar::weekdayFull(int qtDayOfWeek, bool persian)
{
    static const std::array<const char *, 7> en = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    static const std::array<const char *, 7> fa = { "دوشنبه", "سه‌شنبه", "چهارشنبه", "پنج‌شنبه", "جمعه", "شنبه", "یک‌شنبه" };
    const int idx = qBound(1, qtDayOfWeek, 7) - 1;
    return QString::fromUtf8(persian ? fa[idx] : en[idx]);
}

QString SolarCalendar::formatHeading(int jy, int jm, bool persian, bool persianDigits)
{
    const QString out = monthName(jm, persian) + QStringLiteral(" ") + QString::number(jy);
    return fmtNum(out, persian && persianDigits);
}

QString SolarCalendar::formatFullDate(const QDate &date, bool solar, bool persian, bool persianDigits)
{
    if (!date.isValid())
        return {};
    const QString wd = weekdayFull(date.dayOfWeek(), persian);
    if (solar) {
        const auto j = fromGregorian(date);
        const QString s = persian
            ? QStringLiteral("%1، %2 %3").arg(wd).arg(j.day).arg(monthName(j.month, true))
            : QStringLiteral("%1, %2 %3").arg(wd).arg(j.day).arg(monthName(j.month, false));
        return fmtNum(s, persian && persianDigits);
    }
    const QString s = QStringLiteral("%1, %2 %3")
        .arg(wd)
        .arg(date.day())
        .arg(QLocale::c().monthName(date.month(), QLocale::ShortFormat));
    return fmtNum(s, persian && persianDigits);
}

QString SolarCalendar::formatDualDate(const QDate &date, bool primaryIsSolar, bool persian, bool persianDigits)
{
    if (!date.isValid())
        return {};
    if (primaryIsSolar) {
        // Show Gregorian counterpart
        return QStringLiteral("%1 %2 %3")
            .arg(date.day())
            .arg(QLocale::c().monthName(date.month(), QLocale::ShortFormat))
            .arg(date.year());
    }
    // Show Solar Hijri counterpart
    const auto j = fromGregorian(date);
    const QString s = QStringLiteral("%1 %2 %3").arg(j.day).arg(monthName(j.month, persian)).arg(j.year);
    return fmtNum(s, persian && persianDigits);
}

QString SolarCalendar::formatClockDate(const QDate &date, bool solar, bool persian, bool persianDigits)
{
    if (!date.isValid())
        return {};
    if (solar) {
        const auto j = fromGregorian(date);
        const QString s = QStringLiteral("%1 %2").arg(j.day).arg(monthName(j.month, persian));
        return fmtNum(s, persian && persianDigits);
    }
    const QString s = date.toString(QStringLiteral("ddd, MMM d"));
    return fmtNum(s, persian && persianDigits);
}

IranDayInfo SolarCalendar::iranInfoFor(const QDate &date)
{
    IranDayInfo info;
    if (!date.isValid())
        return info;
    const auto j = fromGregorian(date);
    const int k = j.month * 100 + j.day;
    const int full = j.year * 10000 + k;
    const auto &db = iranDb();

    auto joinBoth = [](const QString &a, const QString &b) {
        if (a.isEmpty()) return b;
        if (b.isEmpty()) return a;
        return a + QStringLiteral(" · ") + b;
    };

    const auto fh = db.fixedHolidays.value(k);
    const auto lh = db.lunarHolidays.value(full);
    info.holidayFa = joinBoth(fh.fa, lh.fa);
    info.holidayEn = joinBoth(fh.en, lh.en);

    const auto fe = db.fixedEvents.value(k);
    const auto le = db.lunarEvents.value(full);
    info.occasionFa = joinBoth(fe.fa, le.fa);
    info.occasionEn = joinBoth(fe.en, le.en);
    return info;
}

int SolarCalendar::daysUntilNowruz(const QDate &today)
{
    if (!today.isValid())
        return 0;
    const auto j = fromGregorian(today);
    const QDate nextNowruz = toGregorian(j.year + 1, 1, 1);
    return static_cast<int>(today.daysTo(nextNowruz));
}

NextHolidayInfo SolarCalendar::nextHoliday(const QDate &today)
{
    NextHolidayInfo out;
    if (!today.isValid())
        return out;
    for (int i = 1; i <= 366; ++i) {
        const QDate d = today.addDays(i);
        // Skip Thursday (4) and Friday (5), matching Orbit's exact behavior
        if (d.dayOfWeek() == 4 || d.dayOfWeek() == 5)
            continue;
        const auto info = iranInfoFor(d);
        if (info.isOfficialHoliday()) {
            out.valid = true;
            out.days = i;
            out.titleFa = info.holidayFa;
            out.titleEn = info.holidayEn;
            out.date = d;
            return out;
        }
    }
    return out;
}

QVariantMap SolarCalendar::convertDateString(const QString &input, bool persian, bool persianDigits)
{
    QVariantMap res;
    res["valid"] = false;

    // Normalize Persian/Arabic digits to ASCII
    QString norm = input.trimmed();
    for (int i = 0; i < norm.size(); ++i) {
        const ushort u = norm.at(i).unicode();
        if (u >= 0x06F0 && u <= 0x06F9) norm[i] = QChar('0' + (u - 0x06F0));
        else if (u >= 0x0660 && u <= 0x0669) norm[i] = QChar('0' + (u - 0x0660));
    }

    static const QRegularExpression re(QStringLiteral(R"(^(\d{4})[\/\-\.\s](\d{1,2})[\/\-\.\s](\d{1,2})$)"));
    const auto m = re.match(norm);
    if (!m.hasMatch())
        return res;

    const int y = m.captured(1).toInt();
    const int mo = m.captured(2).toInt();
    const int d = m.captured(3).toInt();

    QDate greg;
    JalaliDate jal;

    if (y >= 1200 && y <= 1600) {
        // Input is Solar Hijri (Jalali)
        if (mo < 1 || mo > 12 || d < 1 || d > daysInMonth(y, mo))
            return res;
        jal = { y, mo, d };
        greg = toGregorian(y, mo, d);
        res["direction"] = QStringLiteral("j2g");
    } else if (y >= 1800 && y <= 2300) {
        // Input is Gregorian
        greg = QDate(y, mo, d);
        if (!greg.isValid())
            return res;
        jal = fromGregorian(greg);
        res["direction"] = QStringLiteral("g2j");
    } else {
        return res;
    }

    const auto info = iranInfoFor(greg);
    res["valid"] = true;
    res["gregorian"] = greg.toString(QStringLiteral("yyyy-MM-dd"));
    res["gregorianPretty"] = QStringLiteral("%1, %2 %3 %4")
        .arg(weekdayFull(greg.dayOfWeek(), false))
        .arg(greg.day())
        .arg(QLocale::c().monthName(greg.month(), QLocale::ShortFormat))
        .arg(greg.year());
    res["jalali"] = fmtNum(QStringLiteral("%1/%2/%3")
        .arg(jal.year)
        .arg(jal.month, 2, 10, QLatin1Char('0'))
        .arg(jal.day, 2, 10, QLatin1Char('0')), persian && persianDigits);
    res["jalaliPretty"] = fmtNum(QStringLiteral("%1، %2 %3 %4")
        .arg(weekdayFull(greg.dayOfWeek(), persian))
        .arg(jal.day)
        .arg(monthName(jal.month, persian))
        .arg(jal.year), persian && persianDigits);
    res["holiday"] = persian ? info.holidayFa : info.holidayEn;
    res["occasion"] = persian ? info.occasionFa : info.occasionEn;
    return res;
}

} // namespace Atoll
