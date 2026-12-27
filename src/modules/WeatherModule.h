#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {

class AppController;
class SecurityVault;
class SettingsManager;

struct WeatherCity {
    QString name;
    QString region;
    QString countryCode;
    double latitude = 0.0;
    double longitude = 0.0;
    bool isCurrentLocation = false;
};

class WeatherModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasData READ hasData NOTIFY updated)
    Q_PROPERTY(bool loading READ loading NOTIFY updated)
    Q_PROPERTY(QString statusText READ statusText NOTIFY updated)
    Q_PROPERTY(QString cityName READ cityName NOTIFY updated)
    Q_PROPERTY(QString sourceName READ sourceName NOTIFY updated)
    Q_PROPERTY(QString lastUpdatedText READ lastUpdatedText NOTIFY updated)

    Q_PROPERTY(QString temperatureText READ temperatureText NOTIFY updated)
    Q_PROPERTY(QString feelsLikeText READ feelsLikeText NOTIFY updated)
    Q_PROPERTY(QString todayRangeText READ todayRangeText NOTIFY updated)
    Q_PROPERTY(QString conditionText READ conditionText NOTIFY updated)
    Q_PROPERTY(QString conditionIcon READ conditionIcon NOTIFY updated)
    Q_PROPERTY(int weatherCode READ weatherCode NOTIFY updated)
    Q_PROPERTY(bool isDay READ isDay NOTIFY updated)

    Q_PROPERTY(int humidity READ humidity NOTIFY updated)
    Q_PROPERTY(QString windText READ windText NOTIFY updated)
    Q_PROPERTY(int aqi READ aqi NOTIFY updated)
    Q_PROPERTY(QString aqiCategory READ aqiCategory NOTIFY updated)
    Q_PROPERTY(double uvIndex READ uvIndex NOTIFY updated)
    Q_PROPERTY(double pressureHpa READ pressureHpa NOTIFY updated)
    Q_PROPERTY(double visibilityKm READ visibilityKm NOTIFY updated)
    Q_PROPERTY(QString rainSummary READ rainSummary NOTIFY updated)

    Q_PROPERTY(QVariantList cities READ cities NOTIFY updated)
    Q_PROPERTY(int selectedCityIndex READ selectedCityIndex WRITE selectCity NOTIFY updated)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchResultsChanged)
    Q_PROPERTY(QVariantList minutelyBars READ minutelyBars NOTIFY updated)
    Q_PROPERTY(QVariantList hourlyForecast READ hourlyForecast NOTIFY updated)
    Q_PROPERTY(QVariantList dailyForecast READ dailyForecast NOTIFY updated)
    Q_PROPERTY(QVariantList warnings READ warnings NOTIFY updated)

public:
    explicit WeatherModule(SettingsManager *settings,
                           SecurityVault *vault,
                           AppController *controller,
                           QObject *parent = nullptr);

    bool hasData() const;
    bool loading() const;
    QString statusText() const;
    QString cityName() const;
    QString sourceName() const;
    QString lastUpdatedText() const;

    QString temperatureText() const;
    QString feelsLikeText() const;
    QString todayRangeText() const;
    QString conditionText() const;
    QString conditionIcon() const;
    int weatherCode() const;
    bool isDay() const;

    int humidity() const;
    QString windText() const;
    int aqi() const;
    QString aqiCategory() const;
    double uvIndex() const;
    double pressureHpa() const;
    double visibilityKm() const;
    QString rainSummary() const;

    QVariantList cities() const;
    int selectedCityIndex() const;
    QVariantList searchResults() const;
    QVariantList minutelyBars() const;
    QVariantList hourlyForecast() const;
    QVariantList dailyForecast() const;
    QVariantList warnings() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void selectCity(int idx);
    Q_INVOKABLE void searchCity(const QString &query);
    Q_INVOKABLE void addCityFromSearch(int searchIdx);
    Q_INVOKABLE void removeCity(int idx);
    Q_INVOKABLE void setQWeatherApiKey(const QString &apiKey);

signals:
    void updated();
    void searchResultsChanged();

private:
    void loadCities();
    void saveCities() const;
    void detectIpLocation();
    void fetchForCurrentCity();
    void fetchOpenMeteo(const WeatherCity &city);
    void fetchOpenMeteoAqi(const WeatherCity &city);
    void fetchOpenMeteoMinutely(const WeatherCity &city);
    void fetchNwsAlerts(const WeatherCity &city);
    void fetchQWeather(const WeatherCity &city, const QString &apiKey);
    QString formatTemp(double tempC) const;
    static QString wmoDescription(int code);
    static QString wmoIcon(int code, bool isDay);
    static QString aqiLabel(int aqi);

    SettingsManager *m_settings = nullptr;
    SecurityVault *m_vault = nullptr;
    AppController *m_controller = nullptr;
    QNetworkAccessManager m_nam;
    QTimer m_refreshTimer;

    QVector<WeatherCity> m_cities;
    int m_selectedCityIndex = 0;
    QVariantList m_searchResults;

    bool m_hasData = false;
    bool m_loading = false;
    QString m_statusText = QStringLiteral("Waiting for update");
    QString m_sourceName = QStringLiteral("Open-Meteo");
    QString m_lastUpdatedText;

    double m_tempC = 0.0;
    double m_feelsLikeC = 0.0;
    double m_todayLowC = 0.0;
    double m_todayHighC = 0.0;
    int m_weatherCode = 0;
    bool m_isDay = true;
    int m_humidity = 0;
    double m_windKmh = 0.0;
    int m_aqi = -1;
    double m_uvIndex = 0.0;
    double m_pressureHpa = 0.0;
    double m_visibilityKm = 0.0;
    QString m_rainSummary;

    QVariantList m_minutelyBars;
    QVariantList m_hourlyForecast;
    QVariantList m_dailyForecast;
    QVariantList m_warnings;
};

} // namespace Atoll
