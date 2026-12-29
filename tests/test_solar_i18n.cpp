#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "core/LocalizationManager.h"
#include "core/SettingsManager.h"
#include "core/SolarCalendar.h"
#include "modules/FocusToolsModule.h"

using namespace Atoll;

class TestSolarI18n : public QObject {
    Q_OBJECT

private slots:
    void jalaliConversionRoundTrip()
    {
        // Known exact reference dates
        const QDate nowruz1405(2026, 3, 21);
        const auto j1 = SolarCalendar::fromGregorian(nowruz1405);
        QCOMPARE(j1.year, 1405);
        QCOMPARE(j1.month, 1);
        QCOMPARE(j1.day, 1);
        QCOMPARE(SolarCalendar::toGregorian(1405, 1, 1), nowruz1405);

        // Orbit gallery screenshot reference: 23 Dec 2026 == 2 Dey 1405 (Birth of Imam Ali · Father's Day)
        const QDate dey2(2026, 12, 23);
        const auto j2 = SolarCalendar::fromGregorian(dey2);
        QCOMPARE(j2.year, 1405);
        QCOMPARE(j2.month, 10);
        QCOMPARE(j2.day, 2);
        QCOMPARE(SolarCalendar::toGregorian(1405, 10, 2), dey2);

        // Round-trip 1000 consecutive days across leap/non-leap years
        QDate d(2025, 1, 1);
        for (int i = 0; i < 1000; ++i, d = d.addDays(1)) {
            const auto j = SolarCalendar::fromGregorian(d);
            QVERIFY(j.isValid());
            QCOMPARE(SolarCalendar::toGregorian(j.year, j.month, j.day), d);
        }
    }

    void iranHolidaysAndCountdowns()
    {
        const QDate dey2(2026, 12, 23); // 2 Dey 1405
        const auto info = SolarCalendar::iranInfoFor(dey2);
        QVERIFY(info.isOfficialHoliday());
        QVERIFY(info.holidayFa.contains(QStringLiteral("روز پدر")));
        QVERIFY(info.holidayEn.contains(QStringLiteral("Father's Day")));

        // Yalda Night: 30 Azar 1405 -> 2026-12-21
        const auto yalda = SolarCalendar::iranInfoFor(SolarCalendar::toGregorian(1405, 9, 30));
        QVERIFY(yalda.occasionFa.contains(QStringLiteral("یلدا")));
        QVERIFY(yalda.occasionEn.contains(QStringLiteral("Yalda")));

        // Days until Nowruz 1406 from 2 Dey 1405 == 88 days
        QCOMPARE(SolarCalendar::daysUntilNowruz(dey2), 88);

        // Next holiday from 2 Dey 1405 should be Mab'ath (16 Dey 1405) -> 14 days
        const auto nh = SolarCalendar::nextHoliday(dey2);
        QVERIFY(nh.valid);
        QCOMPARE(nh.days, 14);
        QVERIFY(nh.titleEn.contains(QStringLiteral("Mab'ath")));
    }

    void bilingualLocalizationAndDigits()
    {
        QTemporaryDir tmp;
        qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8());
        qputenv("XDG_DATA_HOME", tmp.path().toUtf8());

        SettingsManager settings;
        LocalizationManager i18n(&settings);

        i18n.setLanguage(QStringLiteral("en"));
        QVERIFY(!i18n.isPersian());
        QVERIFY(!i18n.isRtl());
        QCOMPARE(i18n.tr(QStringLiteral("pagePlanner")), QStringLiteral("Planner"));
        QCOMPARE(i18n.digits(QStringLiteral("1405")), QStringLiteral("1405"));

        i18n.setLanguage(QStringLiteral("fa"));
        QVERIFY(i18n.isPersian());
        QVERIFY(i18n.isRtl());
        QCOMPARE(i18n.tr(QStringLiteral("pagePlanner")), QStringLiteral("تقویم و برنامه‌ریزی"));
        QCOMPARE(i18n.digits(QStringLiteral("1405")), QStringLiteral("۱۴۰۵"));
    }

    void quickToolsMathUnitsDateAndKeyboardFixer()
    {
        QTemporaryDir tmp;
        qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8());
        qputenv("XDG_DATA_HOME", tmp.path().toUtf8());

        SettingsManager settings;
        settings.setLanguage(QStringLiteral("en"));
        FocusToolsModule tools(&settings, nullptr);

        QCOMPARE(tools.evaluateCalcOrUnit(QStringLiteral("(125 * 4) / 2")), QStringLiteral("250"));
        QCOMPARE(tools.evaluateCalcOrUnit(QStringLiteral("32 px to rem")), QStringLiteral("2 rem"));
        QCOMPARE(tools.evaluateCalcOrUnit(QStringLiteral("0 c to f")), QStringLiteral("32 f"));

        const auto conv = tools.convertDate(QStringLiteral("1405/10/02"));
        QVERIFY(conv.value("valid").toBool());
        QCOMPARE(conv.value("gregorian").toString(), QStringLiteral("2026-12-23"));

        QCOMPARE(tools.fixKeyboardLayout(QStringLiteral("sghl"), true), QStringLiteral("سلام"));
        QCOMPARE(tools.fixKeyboardLayout(QStringLiteral("اثممخ"), false), QStringLiteral("hello"));
    }
};

QTEST_MAIN(TestSolarI18n)
#include "test_solar_i18n.moc"
