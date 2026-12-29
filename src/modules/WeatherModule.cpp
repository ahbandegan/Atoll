#include "WeatherModule.h"
#include "../core/AppController.h"
#include "../core/LocalizationManager.h"
#include "../core/SecurityVault.h"
#include "../core/SettingsManager.h"
#include "../core/SolarCalendar.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <cmath>

namespace Atoll {

WeatherModule::WeatherModule(SettingsManager *settings,
                             SecurityVault *vault,
                             AppController *controller,
                             QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_vault(vault)
    , m_controller(controller)
{
    loadCities();

    connect(&m_refreshTimer, &QTimer::timeout, this, &WeatherModule::refresh);
    m_refreshTimer.start(15 * 60 * 1000); // 15 min default

    if (m_settings) {
        connect(m_settings, &SettingsManager::settingUpdated, this, [this](const QString &key) {
            if (key == "weatherUnit" || key == "language" || key == "persianDigits") emit updated();
            if (key == "weatherProvider" || key == "qweatherHost") refresh();
        });
        connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
            emit updated();
        });
    }

    if (m_cities.isEmpty())
        detectIpLocation();
    else
        refresh();
}

bool WeatherModule::hasData() const { return m_hasData; }
bool WeatherModule::loading() const { return m_loading; }
QString WeatherModule::statusText() const { return m_statusText; }
QString WeatherModule::cityName() const
{
    if (m_selectedCityIndex >= 0 && m_selectedCityIndex < m_cities.size())
        return m_cities[m_selectedCityIndex].name;
    const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
    return fa ? QStringLiteral("در حال مکان‌یابی...") : QStringLiteral("Locating...");
}
QString WeatherModule::sourceName() const { return m_sourceName; }
QString WeatherModule::lastUpdatedText() const { return m_lastUpdatedText; }

QString WeatherModule::formatTemp(double tempC) const
{
    if (m_settings && m_settings->weatherUnit() == QStringLiteral("F"))
        return QStringLiteral("%1°F").arg(qRound(tempC * 9.0 / 5.0 + 32.0));
    return QStringLiteral("%1°C").arg(qRound(tempC));
}

QString WeatherModule::temperatureText() const { return m_hasData ? formatTemp(m_tempC) : QStringLiteral("--"); }
QString WeatherModule::feelsLikeText() const { return m_hasData ? formatTemp(m_feelsLikeC) : QStringLiteral("--"); }
QString WeatherModule::todayRangeText() const
{
    if (!m_hasData) return QStringLiteral("--");
    return QStringLiteral("%1 – %2").arg(formatTemp(m_todayLowC), formatTemp(m_todayHighC));
}
QString WeatherModule::conditionText() const
{
    const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
    if (!m_hasData)
        return m_statusText;
    const QString desc = wmoDescription(m_weatherCode);
    if (!fa)
        return desc;
    if (m_weatherCode == 0) return QStringLiteral("آسمان صاف");
    if (m_weatherCode <= 2) return QStringLiteral("نیمه‌ابری");
    if (m_weatherCode == 3) return QStringLiteral("ابری");
    if (m_weatherCode == 45 || m_weatherCode == 48) return QStringLiteral("مه‌آلود");
    if (m_weatherCode >= 51 && m_weatherCode <= 57) return QStringLiteral("نم‌نم باران");
    if (m_weatherCode >= 61 && m_weatherCode <= 67) return QStringLiteral("بارانی");
    if (m_weatherCode >= 71 && m_weatherCode <= 77) return QStringLiteral("برفی");
    if (m_weatherCode >= 80 && m_weatherCode <= 82) return QStringLiteral("رگبار باران");
    if (m_weatherCode >= 85 && m_weatherCode <= 86) return QStringLiteral("رگبار برف");
    if (m_weatherCode >= 95) return QStringLiteral("رعدوبرق");
    return QStringLiteral("ابری");
}
QString WeatherModule::conditionIcon() const { return wmoIcon(m_weatherCode, m_isDay); }
int WeatherModule::weatherCode() const { return m_weatherCode; }
bool WeatherModule::isDay() const { return m_isDay; }
int WeatherModule::humidity() const { return m_humidity; }
QString WeatherModule::windText() const { return QStringLiteral("%1 km/h").arg(qRound(m_windKmh)); }
int WeatherModule::aqi() const { return m_aqi; }
QString WeatherModule::aqiCategory() const
{
    if (m_aqi < 0) return QStringLiteral("--");
    const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
    if (!fa) return aqiLabel(m_aqi);
    if (m_aqi <= 50) return QStringLiteral("پاک");
    if (m_aqi <= 100) return QStringLiteral("سالم");
    if (m_aqi <= 150) return QStringLiteral("ناسالم حساس");
    if (m_aqi <= 200) return QStringLiteral("ناسالم");
    return QStringLiteral("خطرناک");
}
double WeatherModule::uvIndex() const { return m_uvIndex; }
double WeatherModule::pressureHpa() const { return m_pressureHpa; }
double WeatherModule::visibilityKm() const { return m_visibilityKm; }
QString WeatherModule::rainSummary() const { return m_rainSummary; }

QVariantList WeatherModule::cities() const
{
    QVariantList out;
    for (int i = 0; i < m_cities.size(); ++i) {
        QVariantMap m;
        m["index"] = i;
        m["name"] = m_cities[i].name;
        m["region"] = m_cities[i].region;
        m["countryCode"] = m_cities[i].countryCode;
        m["isCurrentLocation"] = m_cities[i].isCurrentLocation;
        out.append(m);
    }
    return out;
}

int WeatherModule::selectedCityIndex() const { return m_selectedCityIndex; }
QVariantList WeatherModule::searchResults() const { return m_searchResults; }
QVariantList WeatherModule::minutelyBars() const { return m_minutelyBars; }
QVariantList WeatherModule::hourlyForecast() const { return m_hourlyForecast; }
QVariantList WeatherModule::dailyForecast() const { return m_dailyForecast; }
QVariantList WeatherModule::warnings() const { return m_warnings; }

QString WeatherModule::wmoDescription(int code)
{
    if (code == 0) return QStringLiteral("Clear sky");
    if (code <= 2) return QStringLiteral("Partly cloudy");
    if (code == 3) return QStringLiteral("Overcast");
    if (code == 45 || code == 48) return QStringLiteral("Fog");
    if (code >= 51 && code <= 57) return QStringLiteral("Drizzle");
    if (code >= 61 && code <= 67) return QStringLiteral("Rain");
    if (code >= 71 && code <= 77) return QStringLiteral("Snow");
    if (code >= 80 && code <= 82) return QStringLiteral("Rain showers");
    if (code >= 85 && code <= 86) return QStringLiteral("Snow showers");
    if (code >= 95) return QStringLiteral("Thunderstorm");
    return QStringLiteral("Cloudy");
}

QString WeatherModule::wmoIcon(int code, bool isDay)
{
    if (code == 0) return isDay ? QStringLiteral("weather-sun") : QStringLiteral("weather-moon");
    if (code <= 2) return isDay ? QStringLiteral("weather-partly") : QStringLiteral("weather-cloud");
    if (code == 3) return QStringLiteral("weather-cloud");
    if (code == 45 || code == 48) return QStringLiteral("weather-fog");
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return QStringLiteral("weather-rain");
    if ((code >= 71 && code <= 77) || (code >= 85 && code <= 86)) return QStringLiteral("weather-snow");
    if (code >= 95) return QStringLiteral("weather-storm");
    return QStringLiteral("weather-cloud");
}

QString WeatherModule::aqiLabel(int aqi)
{
    if (aqi <= 50) return QStringLiteral("Good");
    if (aqi <= 100) return QStringLiteral("Moderate");
    if (aqi <= 150) return QStringLiteral("Sensitive");
    if (aqi <= 200) return QStringLiteral("Unhealthy");
    return QStringLiteral("Hazardous");
}

void WeatherModule::detectIpLocation()
{
    m_loading = true;
    m_statusText = QStringLiteral("Detecting location...");
    emit updated();

    QNetworkRequest req(QUrl(QStringLiteral("https://ipwho.is/")));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Atoll/0.1"));
    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
            if (obj.value("success").toBool(true) && obj.contains("latitude")) {
                WeatherCity c;
                c.name = obj.value("city").toString(QStringLiteral("Current Location"));
                c.region = obj.value("region").toString();
                c.countryCode = obj.value("country_code").toString();
                c.latitude = obj.value("latitude").toDouble();
                c.longitude = obj.value("longitude").toDouble();
                c.isCurrentLocation = true;
                m_cities.prepend(c);
                m_selectedCityIndex = 0;
                saveCities();
                fetchForCurrentCity();
                return;
            }
        }
        m_loading = false;
        m_statusText = QStringLiteral("Search to add a city");
        emit updated();
    });
}

void WeatherModule::refresh()
{
    if (m_cities.isEmpty()) {
        detectIpLocation();
        return;
    }
    fetchForCurrentCity();
}

void WeatherModule::selectCity(int idx)
{
    if (idx < 0 || idx >= m_cities.size()) return;
    m_selectedCityIndex = idx;
    fetchForCurrentCity();
}

void WeatherModule::searchCity(const QString &query)
{
    const QString q = query.trimmed();
    if (q.size() < 2) {
        m_searchResults.clear();
        emit searchResultsChanged();
        return;
    }
    QUrl url(QStringLiteral("https://geocoding-api.open-meteo.com/v1/search"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("name"), q);
    uq.addQueryItem(QStringLiteral("count"), QStringLiteral("6"));
    uq.addQueryItem(QStringLiteral("language"), QStringLiteral("en"));
    uq.addQueryItem(QStringLiteral("format"), QStringLiteral("json"));
    url.setQuery(uq);

    auto *reply = m_nam.get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_searchResults.clear();
        if (reply->error() == QNetworkReply::NoError) {
            const auto arr = QJsonDocument::fromJson(reply->readAll()).object().value("results").toArray();
            for (const auto &v : arr) {
                const auto o = v.toObject();
                QVariantMap m;
                m["name"] = o.value("name").toString();
                m["region"] = o.value("admin1").toString();
                m["countryCode"] = o.value("country_code").toString();
                m["latitude"] = o.value("latitude").toDouble();
                m["longitude"] = o.value("longitude").toDouble();
                m["label"] = QStringLiteral("%1, %2 (%3)")
                    .arg(m["name"].toString(), m["region"].toString(), m["countryCode"].toString());
                m_searchResults.append(m);
            }
        }
        emit searchResultsChanged();
    });
}

void WeatherModule::addCityFromSearch(int searchIdx)
{
    if (searchIdx < 0 || searchIdx >= m_searchResults.size()) return;
    const auto m = m_searchResults[searchIdx].toMap();
    WeatherCity c;
    c.name = m["name"].toString();
    c.region = m["region"].toString();
    c.countryCode = m["countryCode"].toString();
    c.latitude = m["latitude"].toDouble();
    c.longitude = m["longitude"].toDouble();
    m_cities.append(c);
    m_selectedCityIndex = m_cities.size() - 1;
    m_searchResults.clear();
    saveCities();
    emit searchResultsChanged();
    fetchForCurrentCity();
}

void WeatherModule::removeCity(int idx)
{
    if (idx < 0 || idx >= m_cities.size() || m_cities.size() <= 1) return;
    m_cities.removeAt(idx);
    if (m_selectedCityIndex >= m_cities.size())
        m_selectedCityIndex = m_cities.size() - 1;
    saveCities();
    fetchForCurrentCity();
}

void WeatherModule::setQWeatherApiKey(const QString &apiKey)
{
    if (m_vault) {
        if (apiKey.trimmed().isEmpty())
            m_vault->removeSecret(QStringLiteral("weather.qweather.key"));
        else
            m_vault->storeSecret(QStringLiteral("weather.qweather.key"), apiKey.trimmed());
    }
    refresh();
}

void WeatherModule::fetchForCurrentCity()
{
    if (m_selectedCityIndex < 0 || m_selectedCityIndex >= m_cities.size())
        return;
    const auto city = m_cities[m_selectedCityIndex];
    m_loading = true;
    m_warnings.clear();
    emit updated();

    const QString qKey = m_vault ? m_vault->loadSecret(QStringLiteral("weather.qweather.key")) : QString();
    if (m_settings && m_settings->weatherProvider() == QStringLiteral("QWeather") && !qKey.isEmpty()) {
        fetchQWeather(city, qKey);
    } else {
        fetchOpenMeteo(city);
        fetchOpenMeteoAqi(city);
        fetchOpenMeteoMinutely(city);
    }

    if (city.countryCode == QStringLiteral("US"))
        fetchNwsAlerts(city);
}

void WeatherModule::fetchOpenMeteo(const WeatherCity &city)
{
    m_sourceName = QStringLiteral("Open-Meteo");
    const QString urlStr = QStringLiteral(
        "https://api.open-meteo.com/v1/forecast?latitude=%1&longitude=%2&timezone=auto"
        "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,"
        "pressure_msl,wind_speed_10m,visibility,is_day"
        "&hourly=temperature_2m,precipitation_probability,precipitation,weather_code,uv_index"
        "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
        "&past_days=1&forecast_days=7")
        .arg(city.latitude, 0, 'f', 4)
        .arg(city.longitude, 0, 'f', 4);

    auto *reply = m_nam.get(QNetworkRequest(QUrl(urlStr)));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_loading = false;
        if (reply->error() != QNetworkReply::NoError) {
            m_statusText = QStringLiteral("Update failed");
            emit updated();
            return;
        }
        const auto root = QJsonDocument::fromJson(reply->readAll()).object();
        const auto cur = root.value("current").toObject();
        if (!cur.isEmpty()) {
            m_tempC = cur.value("temperature_2m").toDouble();
            m_feelsLikeC = cur.value("apparent_temperature").toDouble();
            m_humidity = cur.value("relative_humidity_2m").toInt();
            m_weatherCode = cur.value("weather_code").toInt();
            m_pressureHpa = cur.value("pressure_msl").toDouble();
            m_windKmh = cur.value("wind_speed_10m").toDouble();
            m_visibilityKm = cur.value("visibility").toDouble() / 1000.0;
            m_isDay = cur.value("is_day").toInt(1) != 0;
            m_hasData = true;
            m_lastUpdatedText = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"));
        }

        // Use Open-Meteo's own current observation timestamp as "now" so timezone/clock skew never drops hourly/daily data
        const QString curTimeStr = cur.value("time").toString();
        const QDateTime apiNow = QDateTime::fromString(curTimeStr, Qt::ISODate).isValid()
            ? QDateTime::fromString(curTimeStr, Qt::ISODate)
            : QDateTime::currentDateTime();
        const QString todayIso = apiNow.date().toString(Qt::ISODate);

        // Parse hourly (past today + up to 72h ahead relative to apiNow)
        m_hourlyForecast.clear();
        const auto h = root.value("hourly").toObject();
        const auto hTimes = h.value("time").toArray();
        const auto hTemps = h.value("temperature_2m").toArray();
        const auto hProbs = h.value("precipitation_probability").toArray();
        const auto hCodes = h.value("weather_code").toArray();
        const auto hUv = h.value("uv_index").toArray();

        for (int i = 0; i < hTimes.size(); ++i) {
            const QDateTime dt = QDateTime::fromString(hTimes[i].toString(), Qt::ISODate);
            if (!dt.isValid()) continue;
            const qint64 diffSec = apiNow.secsTo(dt);
            const bool isCurrentHour = (dt.date() == apiNow.date() && dt.time().hour() == apiNow.time().hour());
            if (diffSec < -9000 || diffSec > 48 * 3600) continue;
            if (isCurrentHour && i < hUv.size())
                m_uvIndex = hUv[i].toDouble();

            QVariantMap hm;
            hm["time"] = dt.toString(QStringLiteral("HH:00"));
            hm["tempC"] = hTemps[i].toDouble();
            hm["tempText"] = formatTemp(hTemps[i].toDouble());
            hm["precipProb"] = hProbs[i].toInt();
            hm["icon"] = wmoIcon(hCodes[i].toInt(), dt.time().hour() >= 6 && dt.time().hour() < 19);
            hm["isPast"] = (!isCurrentHour && diffSec < 0);
            hm["isNow"] = isCurrentHour;
            m_hourlyForecast.append(hm);
        }

        // Parse daily
        m_dailyForecast.clear();
        const auto d = root.value("daily").toObject();
        const auto dTimes = d.value("time").toArray();
        const auto dCodes = d.value("weather_code").toArray();
        const auto dMax = d.value("temperature_2m_max").toArray();
        const auto dMin = d.value("temperature_2m_min").toArray();
        const auto dProb = d.value("precipitation_probability_max").toArray();

        double globalMin = 100.0, globalMax = -100.0;
        for (int i = 0; i < dTimes.size(); ++i) {
            const QString iso = dTimes[i].toString();
            if (iso < todayIso) continue;
            globalMin = std::min(globalMin, dMin[i].toDouble());
            globalMax = std::max(globalMax, dMax[i].toDouble());
            if (iso == todayIso) {
                m_todayLowC = dMin[i].toDouble();
                m_todayHighC = dMax[i].toDouble();
            }
        }
        const double span = std::max(1.0, globalMax - globalMin);

        for (int i = 0; i < dTimes.size(); ++i) {
            const QString iso = dTimes[i].toString();
            if (iso < todayIso) continue;
            const QDate date = QDate::fromString(iso, Qt::ISODate);
            QVariantMap dm;
            dm["iso"] = iso;
            dm["isToday"] = (iso == todayIso);
            dm["dayOfWeek"] = date.dayOfWeek();
            dm["dayLabel"] = (iso == todayIso) ? QStringLiteral("Today") : date.toString(QStringLiteral("ddd"));
            dm["icon"] = wmoIcon(dCodes[i].toInt(), true);
            dm["lowText"] = formatTemp(dMin[i].toDouble());
            dm["highText"] = formatTemp(dMax[i].toDouble());
            dm["precipProb"] = dProb[i].toInt();
            dm["barStart"] = (dMin[i].toDouble() - globalMin) / span;
            dm["barWidth"] = std::max(0.08, (dMax[i].toDouble() - dMin[i].toDouble()) / span);
            m_dailyForecast.append(dm);
        }

        m_statusText = wmoDescription(m_weatherCode);
        emit updated();
    });
}

void WeatherModule::fetchOpenMeteoAqi(const WeatherCity &city)
{
    const QString urlStr = QStringLiteral(
        "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%1&longitude=%2&current=us_aqi,pm2_5")
        .arg(city.latitude, 0, 'f', 4)
        .arg(city.longitude, 0, 'f', 4);
    auto *reply = m_nam.get(QNetworkRequest(QUrl(urlStr)));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const auto cur = QJsonDocument::fromJson(reply->readAll()).object().value("current").toObject();
            if (cur.contains("us_aqi")) {
                m_aqi = cur.value("us_aqi").toInt(-1);
                emit updated();
            }
        }
    });
}

void WeatherModule::fetchOpenMeteoMinutely(const WeatherCity &city)
{
    const QString urlStr = QStringLiteral(
        "https://api.open-meteo.com/v1/forecast?latitude=%1&longitude=%2&timezone=auto"
        "&minutely_15=precipitation&forecast_minutely_15=8")
        .arg(city.latitude, 0, 'f', 4)
        .arg(city.longitude, 0, 'f', 4);

    auto *reply = m_nam.get(QNetworkRequest(QUrl(urlStr)));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_minutelyBars.clear();
        m_rainSummary.clear();
        if (reply->error() == QNetworkReply::NoError) {
            const auto minObj = QJsonDocument::fromJson(reply->readAll()).object().value("minutely_15").toObject();
            const auto times = minObj.value("time").toArray();
            const auto vals = minObj.value("precipitation").toArray();
            bool anyRain = false;
            int firstRainMin = -1;
            for (int i = 0; i < std::min<int>(8, vals.size()); ++i) {
                const double mm = vals[i].toDouble();
                if (mm > 0.05) {
                    anyRain = true;
                    if (firstRainMin < 0) firstRainMin = i * 15;
                }
                QVariantMap b;
                b["label"] = times[i].toString().mid(11, 5);
                b["mm"] = mm;
                b["heightNorm"] = std::min(1.0, mm / 4.0);
                m_minutelyBars.append(b);
            }
            if (anyRain) {
                m_rainSummary = firstRainMin == 0
                    ? QStringLiteral("Precipitation currently occurring")
                    : QStringLiteral("Rain expected in ~%1 min").arg(firstRainMin);
                if (m_controller && firstRainMin > 0) {
                    m_controller->showAlert(QStringLiteral("Rain Alert"), m_rainSummary,
                                            QStringLiteral("info"), 5000, QStringLiteral("weather"));
                }
            }
            emit updated();
        }
    });
}

void WeatherModule::fetchNwsAlerts(const WeatherCity &city)
{
    const QString urlStr = QStringLiteral("https://api.weather.gov/alerts/active?point=%1,%2")
        .arg(city.latitude, 0, 'f', 4)
        .arg(city.longitude, 0, 'f', 4);
    QNetworkRequest req{ QUrl(urlStr) };
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("AtollHUD/0.1 (weather-alerts)"));
    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;
        const auto features = QJsonDocument::fromJson(reply->readAll()).object().value("features").toArray();
        for (const auto &f : features) {
            const auto props = f.toObject().value("properties").toObject();
            QVariantMap w;
            w["event"] = props.value("event").toString();
            w["severity"] = props.value("severity").toString();
            w["headline"] = props.value("headline").toString();
            m_warnings.append(w);
        }
        if (!m_warnings.isEmpty() && m_controller) {
            const auto first = m_warnings.first().toMap();
            m_controller->showAlert(first["event"].toString(), first["headline"].toString(),
                                    QStringLiteral("warning"), 6000, QStringLiteral("weather"));
        }
        emit updated();
    });
}

void WeatherModule::fetchQWeather(const WeatherCity &city, const QString &apiKey)
{
    m_sourceName = QStringLiteral("QWeather");
    QString host = m_settings ? m_settings->qweatherHost().trimmed() : QStringLiteral("devapi.qweather.com");
    if (!host.startsWith("https://"))
        host = QStringLiteral("https://") + host.remove(QStringLiteral("http://"));

    const QString loc = QStringLiteral("%1,%2").arg(city.longitude, 0, 'f', 2).arg(city.latitude, 0, 'f', 2);
    QNetworkRequest req(QUrl(QStringLiteral("%1/v7/weather/now?location=%2&lang=en").arg(host, loc)));
    req.setRawHeader("X-QW-Api-Key", apiKey.toUtf8());

    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, city]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const auto root = QJsonDocument::fromJson(reply->readAll()).object();
            if (root.value("code").toString() == "200") {
                const auto now = root.value("now").toObject();
                m_tempC = now.value("temp").toString().toDouble();
                m_feelsLikeC = now.value("feelsLike").toString().toDouble();
                m_humidity = now.value("humidity").toString().toInt();
                m_windKmh = now.value("windSpeed").toString().toDouble();
                m_pressureHpa = now.value("pressure").toString().toDouble();
                m_visibilityKm = now.value("vis").toString().toDouble();
                m_hasData = true;
                m_loading = false;
                m_statusText = now.value("text").toString();
                m_lastUpdatedText = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"));
                emit updated();
                return;
            }
        }
        // Automatic fallback to Open-Meteo if QWeather fails
        fetchOpenMeteo(city);
    });
}

void WeatherModule::loadCities()
{
    const QString path = (m_settings ? m_settings->dataDir() : QString()) + "/weather-cities.json";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto arr = QJsonDocument::fromJson(f.readAll()).array();
    for (const auto &v : arr) {
        const auto o = v.toObject();
        WeatherCity c;
        c.name = o.value("name").toString();
        c.region = o.value("region").toString();
        c.countryCode = o.value("countryCode").toString();
        c.latitude = o.value("latitude").toDouble();
        c.longitude = o.value("longitude").toDouble();
        c.isCurrentLocation = o.value("isCurrentLocation").toBool();
        if (!c.name.isEmpty()) m_cities.append(c);
    }
}

void WeatherModule::saveCities() const
{
    const QString path = (m_settings ? m_settings->dataDir() : QString()) + "/weather-cities.json";
    QJsonArray arr;
    for (const auto &c : m_cities) {
        QJsonObject o;
        o["name"] = c.name;
        o["region"] = c.region;
        o["countryCode"] = c.countryCode;
        o["latitude"] = c.latitude;
        o["longitude"] = c.longitude;
        o["isCurrentLocation"] = c.isCurrentLocation;
        arr.append(o);
    }
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

} // namespace Atoll
