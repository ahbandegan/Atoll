#pragma once

#include <QColor>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {

class SettingsManager;

struct ThemeDefinition {
    QString id;
    QString name;
    QString description;
    QString baseId;
    bool builtIn = true;
    QString filePath;
    QHash<QString, QColor> colors;
    QHash<QString, QColor> apps;
    double rimWidth = 1.0;
    double shadowBlur = 16.0;
    double shadowOpacity = 0.35;
    double scanlines = 0.0;
};

class ThemeManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentThemeId READ currentThemeId WRITE selectTheme NOTIFY themeChanged)
    Q_PROPERTY(QString currentThemeName READ currentThemeName NOTIFY themeChanged)
    Q_PROPERTY(QVariantList availableThemes READ availableThemes NOTIFY availableThemesChanged)
    Q_PROPERTY(bool isDark READ isDark NOTIFY themeChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY themeChanged)
    Q_PROPERTY(QString persianFontFamily READ persianFontFamily CONSTANT)
    Q_PROPERTY(double backgroundOpacity READ backgroundOpacity WRITE setBackgroundOpacity NOTIFY themeChanged)

    // Core surface & text tokens
    Q_PROPERTY(QColor surface READ surface NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceTranslucent READ surfaceTranslucent NOTIFY themeChanged)
    Q_PROPERTY(QColor textPrimary READ textPrimary NOTIFY themeChanged)
    Q_PROPERTY(QColor textSecondary READ textSecondary NOTIFY themeChanged)
    Q_PROPERTY(QColor textTertiary READ textTertiary NOTIFY themeChanged)
    Q_PROPERTY(QColor accent READ accent NOTIFY themeChanged)
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY themeChanged)
    Q_PROPERTY(QColor danger READ danger NOTIFY themeChanged)
    Q_PROPERTY(QColor success READ success NOTIFY themeChanged)
    Q_PROPERTY(QColor caution READ caution NOTIFY themeChanged)
    Q_PROPERTY(QColor working READ working NOTIFY themeChanged)
    Q_PROPERTY(QColor reminder READ reminder NOTIFY themeChanged)
    Q_PROPERTY(QColor liked READ liked NOTIFY themeChanged)
    Q_PROPERTY(QColor clockColor READ clockColor NOTIFY themeChanged)
    Q_PROPERTY(QColor equalizerColor READ equalizerColor NOTIFY themeChanged)
    Q_PROPERTY(QColor hairline READ hairline NOTIFY themeChanged)
    Q_PROPERTY(QColor track READ track NOTIFY themeChanged)
    Q_PROPERTY(QColor ringTrack READ ringTrack NOTIFY themeChanged)
    Q_PROPERTY(QColor fill READ fill NOTIFY themeChanged)
    Q_PROPERTY(QColor fillSelected READ fillSelected NOTIFY themeChanged)
    Q_PROPERTY(QColor hover READ hover NOTIFY themeChanged)
    Q_PROPERTY(QColor pressed READ pressed NOTIFY themeChanged)
    Q_PROPERTY(QColor outline READ outline NOTIFY themeChanged)
    Q_PROPERTY(QColor popup READ popup NOTIFY themeChanged)
    Q_PROPERTY(QColor popupBorder READ popupBorder NOTIFY themeChanged)
    Q_PROPERTY(QColor inputBg READ inputBg NOTIFY themeChanged)
    Q_PROPERTY(QColor rim READ rim NOTIFY themeChanged)
    Q_PROPERTY(QColor shadow READ shadow NOTIFY themeChanged)
    Q_PROPERTY(QColor indicator READ indicator NOTIFY themeChanged)
    Q_PROPERTY(QColor indicatorProgress READ indicatorProgress NOTIFY themeChanged)
    Q_PROPERTY(QColor switchFill READ switchFill NOTIFY themeChanged)
    Q_PROPERTY(QColor seekRail READ seekRail NOTIFY themeChanged)
    Q_PROPERTY(QColor warningColor READ warningColor NOTIFY themeChanged)
    Q_PROPERTY(QColor criticalColor READ criticalColor NOTIFY themeChanged)
    Q_PROPERTY(double rimWidth READ rimWidth NOTIFY themeChanged)
    Q_PROPERTY(double shadowOpacity READ shadowOpacity NOTIFY themeChanged)
    Q_PROPERTY(double scanlines READ scanlines NOTIFY themeChanged)

public:
    explicit ThemeManager(SettingsManager *settings, QObject *parent = nullptr);

    QString currentThemeId() const;
    QString currentThemeName() const;
    QVariantList availableThemes() const;
    bool isDark() const;

    QString fontFamily() const;
    QString persianFontFamily() const;
    void setFontFamily(const QString &family);
    double backgroundOpacity() const;
    void setBackgroundOpacity(double opacity);

    Q_INVOKABLE void selectTheme(const QString &themeId);
    Q_INVOKABLE void reloadCustomThemes();
    Q_INVOKABLE QColor colorToken(const QString &key) const;
    Q_INVOKABLE QColor appColor(const QString &appKey) const;
    Q_INVOKABLE bool saveCustomTheme(const QString &id, const QString &name, const QVariantMap &overrides);
    Q_INVOKABLE QString themesDirectory() const;

    // Color accessors
    QColor surface() const;
    QColor surfaceTranslucent() const;
    QColor textPrimary() const;
    QColor textSecondary() const;
    QColor textTertiary() const;
    QColor accent() const;
    QColor onAccent() const;
    QColor danger() const;
    QColor success() const;
    QColor caution() const;
    QColor working() const;
    QColor reminder() const;
    QColor liked() const;
    QColor clockColor() const;
    QColor equalizerColor() const;
    QColor hairline() const;
    QColor track() const;
    QColor ringTrack() const;
    QColor fill() const;
    QColor fillSelected() const;
    QColor hover() const;
    QColor pressed() const;
    QColor outline() const;
    QColor popup() const;
    QColor popupBorder() const;
    QColor inputBg() const;
    QColor rim() const;
    QColor shadow() const;
    QColor indicator() const;
    QColor indicatorProgress() const;
    QColor switchFill() const;
    QColor seekRail() const;
    QColor warningColor() const;
    QColor criticalColor() const;
    double rimWidth() const;
    double shadowOpacity() const;
    double scanlines() const;

    static double contrastRatio(const QColor &fg, const QColor &bg);
    static QColor ensureContrast(const QColor &fg, const QColor &bg, double minRatio);

signals:
    void themeChanged();
    void availableThemesChanged();

private:
    void registerBuiltInThemes();
    void loadCustomThemesFromDisk();
    bool parseThemeJsonFile(const QString &path, ThemeDefinition &out) const;
    ThemeDefinition resolveTheme(const QString &id) const;
    static QString stripJsonCommentsAndTrailingCommas(const QString &raw);
    static QColor parseHexColor(const QString &hex);

    SettingsManager *m_settings = nullptr;
    QHash<QString, ThemeDefinition> m_themes;
    QStringList m_themeOrder;
    ThemeDefinition m_active;
};

} // namespace Atoll
