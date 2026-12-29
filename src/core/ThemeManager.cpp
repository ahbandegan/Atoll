#include "ThemeManager.h"
#include "SettingsManager.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>

namespace Atoll {

ThemeManager::ThemeManager(SettingsManager *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    registerBuiltInThemes();
    loadCustomThemesFromDisk();

    const QString savedId = m_settings ? m_settings->themeId() : QStringLiteral("catppuccin-mocha");
    m_active = resolveTheme(m_themes.contains(savedId) ? savedId : QStringLiteral("catppuccin-mocha"));

    if (m_settings) {
        connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
            const QString id = m_settings->themeId();
            if (id != m_active.id && m_themes.contains(id))
                m_active = resolveTheme(id);
            emit themeChanged();
        });
    }
}

QColor ThemeManager::parseHexColor(const QString &hex)
{
    if (hex.isEmpty())
        return {};
    QColor c(hex);
    if (c.isValid())
        return c;
    return {};
}

static double relativeLuminance(const QColor &c)
{
    auto channel = [](double v) {
        return (v <= 0.03928) ? (v / 12.92) : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

double ThemeManager::contrastRatio(const QColor &fg, const QColor &bg)
{
    QColor blended = fg;
    if (fg.alphaF() < 1.0) {
        const double a = fg.alphaF();
        blended.setRedF(fg.redF() * a + bg.redF() * (1.0 - a));
        blended.setGreenF(fg.greenF() * a + bg.greenF() * (1.0 - a));
        blended.setBlueF(fg.blueF() * a + bg.blueF() * (1.0 - a));
        blended.setAlphaF(1.0);
    }
    const double l1 = relativeLuminance(blended);
    const double l2 = relativeLuminance(bg);
    return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}

QColor ThemeManager::ensureContrast(const QColor &fg, const QColor &bg, double minRatio)
{
    if (!fg.isValid() || !bg.isValid())
        return fg;
    if (contrastRatio(fg, bg) >= minRatio)
        return fg;

    const bool bgIsDark = relativeLuminance(bg) < 0.2;
    QColor candidate = fg;
    candidate.setAlpha(255);
    float h = 0, s = 0, l = 0, a = 1;
    candidate.getHslF(&h, &s, &l, &a);

    for (int step = 1; step <= 40; ++step) {
        const float nl = bgIsDark ? std::min(1.0f, l + step * 0.025f) : std::max(0.0f, l - step * 0.025f);
        QColor test;
        test.setHslF(h < 0 ? 0.0f : h, s, nl, 1.0f);
        if (contrastRatio(test, bg) >= minRatio)
            return test;
    }
    return bgIsDark ? QColor("#F5F5F7") : QColor("#1D1D1F");
}

void ThemeManager::registerBuiltInThemes()
{
    m_themes.clear();
    m_themeOrder.clear();

    auto addTheme = [this](ThemeDefinition def) {
        m_themeOrder.append(def.id);
        m_themes.insert(def.id, std::move(def));
    };

    // 1. Catppuccin Mocha (Atoll default dark theme)
    {
        ThemeDefinition t;
        t.id = "catppuccin-mocha";
        t.name = "Catppuccin Mocha";
        t.description = "Soothing pastel dark theme with rich Mocha surface and Mauve/Lavender accents.";
        t.colors = {
            {"surface", "#14141F"},
            {"textPrimary", "#ECEFF9"},
            {"textSecondary", "#BAC2DE"},
            {"textTertiary", "#7F849C"},
            {"accent", "#CBA6F7"},
            {"onAccent", "#11111B"},
            {"danger", "#F38BA8"},
            {"success", "#A6E3A1"},
            {"caution", "#F9E2AF"},
            {"working", "#89B4FA"},
            {"reminder", "#74C7EC"},
            {"liked", "#F38BA8"},
            {"clock", "#ECEFF9"},
            {"equalizer", "#CBA6F7"},
            {"hairline", "#18CDD6F4"},
            {"track", "#26CDD6F4"},
            {"ringTrack", "#24CDD6F4"},
            {"fill", "#10CDD6F4"},
            {"fillSelected", "#22CDD6F4"},
            {"hover", "#18CDD6F4"},
            {"pressed", "#28CDD6F4"},
            {"outline", "#22CDD6F4"},
            {"popup", "#181825"},
            {"popupBorder", "#28CDD6F4"},
            {"input", "#0D0D16"},
            {"rim", "#20CDD6F4"},
            {"shadow", "#000000"},
            {"indicator", "#6C7086"},
            {"indicatorProgress", "#CBA6F7"},
            {"switchFill", "#0ECDD6F4"},
            {"seekRail", "#26CDD6F4"},
            {"tooltip", "#181825"},
            {"tooltipBorder", "#30CDD6F4"}
        };
        t.apps = {
            {"claude", "#FAB387"}, {"codex", "#A6E3A1"}, {"antigravity", "#89B4FA"},
            {"cursor", "#B4BEFE"}, {"grokBuild", "#B4BEFE"}, {"grokBot", "#94E2D5"},
            {"kimi", "#89DCEB"}, {"opencode", "#A6ADC8"}, {"deepseek", "#74C7EC"},
            {"openrouter", "#F5C2E7"}, {"glm", "#CBA6F7"}, {"other", "#BAC2DE"},
            {"warning", "#F9E2AF"}, {"critical", "#F38BA8"}
        };
        t.rimWidth = 1.0;
        t.shadowBlur = 18.0;
        t.shadowOpacity = 0.42;
        addTheme(std::move(t));
    }

    // 2. Dark (BrimDeck pure black notch look)
    {
        ThemeDefinition t;
        t.id = "dark";
        t.name = "Dark";
        t.description = "Pure black surface that blends seamlessly into a hardware notch.";
        t.colors = {
            {"surface", "#000000"},
            {"textPrimary", "#F5F5F7"},
            {"textSecondary", "#9EEBEBF5"},
            {"textTertiary", "#8CEBEBF5"},
            {"accent", "#0A84FF"},
            {"onAccent", "#000000"},
            {"danger", "#EC7B7B"},
            {"success", "#6CC892"},
            {"caution", "#E2BD6E"},
            {"working", "#6FA0F2"},
            {"reminder", "#6FA0F2"},
            {"liked", "#EC4141"},
            {"clock", "#F5F5F7"},
            {"equalizer", "#9EEBEBF5"},
            {"hairline", "#17FFFFFF"},
            {"track", "#32FFFFFF"},
            {"ringTrack", "#32FFFFFF"},
            {"fill", "#12FFFFFF"},
            {"fillSelected", "#24FFFFFF"},
            {"hover", "#18FFFFFF"},
            {"pressed", "#24FFFFFF"},
            {"outline", "#24FFFFFF"},
            {"popup", "#1A1A1D"},
            {"popupBorder", "#24FFFFFF"},
            {"input", "#0F0F11"},
            {"rim", "#18FFFFFF"},
            {"shadow", "#000000"},
            {"indicator", "#8E8E93"},
            {"indicatorProgress", "#55555A"},
            {"switchFill", "#0FFFFFFF"},
            {"seekRail", "#2EFFFFFF"},
            {"tooltip", "#1F1F23"},
            {"tooltipBorder", "#38FFFFFF"}
        };
        t.apps = {
            {"claude", "#E5A385"}, {"codex", "#98DBB0"}, {"antigravity", "#9CB9FF"},
            {"cursor", "#D4D5DF"}, {"grokBuild", "#D4D5DF"}, {"grokBot", "#D4D5DF"},
            {"kimi", "#68CDEB"}, {"opencode", "#8E8E93"}, {"deepseek", "#6081DA"},
            {"openrouter", "#CC9EED"}, {"glm", "#7A60E3"}, {"other", "#D4D5DF"},
            {"warning", "#E5C890"}, {"critical", "#E78284"}
        };
        t.rimWidth = 1.0;
        t.shadowBlur = 14.0;
        t.shadowOpacity = 0.28;
        addTheme(std::move(t));
    }

    // 3. Light
    {
        ThemeDefinition t;
        t.id = "light";
        t.name = "Light";
        t.description = "Crisp near-white surface with dark text for light desktops.";
        t.baseId = "dark";
        t.colors = {
            {"surface", "#FAFAFC"},
            {"textPrimary", "#1D1D1F"},
            {"textSecondary", "#A6000000"},
            {"textTertiary", "#8F000000"},
            {"accent", "#0066CC"},
            {"onAccent", "#FFFFFF"},
            {"danger", "#C42B38"},
            {"success", "#187A4B"},
            {"caution", "#946300"},
            {"working", "#0066CC"},
            {"reminder", "#0066CC"},
            {"liked", "#E0283A"},
            {"clock", "#1D1D1F"},
            {"equalizer", "#8C000000"},
            {"hairline", "#14000000"},
            {"track", "#35000000"},
            {"ringTrack", "#35000000"},
            {"fill", "#0D000000"},
            {"fillSelected", "#1A000000"},
            {"hover", "#12000000"},
            {"pressed", "#1F000000"},
            {"outline", "#26000000"},
            {"popup", "#FFFFFF"},
            {"popupBorder", "#24000000"},
            {"input", "#F0F0F3"},
            {"rim", "#1F000000"},
            {"shadow", "#000000"},
            {"indicator", "#AEAEB2"},
            {"indicatorProgress", "#3A3A3C"},
            {"switchFill", "#0A000000"},
            {"seekRail", "#24000000"},
            {"tooltip", "#FFFFFF"},
            {"tooltipBorder", "#29000000"}
        };
        t.apps = {
            {"claude", "#C15F3C"}, {"codex", "#1E8A55"}, {"antigravity", "#3B6FE0"},
            {"cursor", "#6E6E78"}, {"grokBuild", "#6E6E78"}, {"grokBot", "#6E6E78"},
            {"kimi", "#0A8DAE"}, {"opencode", "#2C2C30"}, {"deepseek", "#4166C9"},
            {"openrouter", "#9B51C9"}, {"glm", "#3C1FB2"}, {"other", "#6E6E78"},
            {"warning", "#9C6A00"}, {"critical", "#D1343B"}
        };
        t.shadowOpacity = 0.20;
        addTheme(std::move(t));
    }

    // 4. One Dark Pro
    {
        ThemeDefinition t;
        t.id = "one-dark-pro";
        t.name = "One Dark Pro";
        t.description = "Classic Atom One Dark: blue-gray surface with soft orange, green, and blue.";
        t.baseId = "dark";
        t.colors = {
            {"surface", "#21252B"}, {"textPrimary", "#D7DAE0"}, {"textSecondary", "#ABB2BF"},
            {"textTertiary", "#9398A0"}, {"accent", "#61AFEF"}, {"onAccent", "#21252B"},
            {"danger", "#E2727B"}, {"success", "#98C379"}, {"caution", "#E5C07B"},
            {"working", "#61AFEF"}, {"reminder", "#61AFEF"}, {"liked", "#E06C75"},
            {"clock", "#D7DAE0"}, {"equalizer", "#61AFEF"}, {"hairline", "#3E4452"},
            {"track", "#42464F"}, {"ringTrack", "#42464F"}, {"fill", "#2C313A"},
            {"fillSelected", "#3E4452"}, {"hover", "#2C313A"}, {"pressed", "#3E4452"},
            {"outline", "#3E4452"}, {"popup", "#282C34"}, {"popupBorder", "#3E4452"},
            {"input", "#1B1E23"}, {"rim", "#3E4452"}, {"indicator", "#5C6370"},
            {"indicatorProgress", "#ABB2BF"}, {"switchFill", "#2C313A"}, {"seekRail", "#3E4452"},
            {"tooltip", "#282C34"}, {"tooltipBorder", "#3E4452"}
        };
        t.apps = {
            {"claude", "#D19A66"}, {"codex", "#98C379"}, {"antigravity", "#61AFEF"},
            {"cursor", "#ABB2BF"}, {"grokBuild", "#ABB2BF"}, {"kimi", "#9ADCEB"},
            {"warning", "#E5C07B"}, {"critical", "#E06C75"}
        };
        addTheme(std::move(t));
    }

    // 5. GitHub Dark
    {
        ThemeDefinition t;
        t.id = "github-dark";
        t.name = "GitHub Dark";
        t.description = "GitHub Dark Default: blue-black surface with Primer semantic colors.";
        t.baseId = "dark";
        t.colors = {
            {"surface", "#0D1117"}, {"textPrimary", "#E6EDF3"}, {"textSecondary", "#9298A1"},
            {"textTertiary", "#7A838E"}, {"accent", "#4493F8"}, {"onAccent", "#0D1117"},
            {"danger", "#F85149"}, {"success", "#3FB950"}, {"caution", "#D29922"},
            {"working", "#4493F8"}, {"reminder", "#4493F8"}, {"liked", "#F85149"},
            {"clock", "#E6EDF3"}, {"equalizer", "#4493F8"}, {"hairline", "#21262D"},
            {"track", "#353A40"}, {"ringTrack", "#353A40"}, {"fill", "#161B22"},
            {"fillSelected", "#2A313C"}, {"hover", "#1F242C"}, {"pressed", "#2A313C"},
            {"outline", "#30363D"}, {"popup", "#161B22"}, {"popupBorder", "#30363D"},
            {"input", "#010409"}, {"rim", "#30363D"}, {"indicator", "#6E7681"},
            {"indicatorProgress", "#E6EDF3"}, {"switchFill", "#161B22"}, {"seekRail", "#30363D"},
            {"tooltip", "#161B22"}, {"tooltipBorder", "#30363D"}
        };
        t.apps = {
            {"claude", "#DB6D28"}, {"codex", "#3FB950"}, {"antigravity", "#4493F8"},
            {"cursor", "#9198A1"}, {"grokBuild", "#9198A1"}, {"kimi", "#9BE7F5"},
            {"warning", "#D29922"}, {"critical", "#F85149"}
        };
        addTheme(std::move(t));
    }

    // 6. GitHub Light
    {
        ThemeDefinition t;
        t.id = "github-light";
        t.name = "GitHub Light";
        t.description = "GitHub Light Default: white surface with crisp grays and Primer colors.";
        t.baseId = "light";
        t.colors = {
            {"surface", "#FFFFFF"}, {"textPrimary", "#1F2328"}, {"textSecondary", "#59636E"},
            {"textTertiary", "#687180"}, {"accent", "#0969DA"}, {"onAccent", "#FFFFFF"},
            {"danger", "#D1242F"}, {"success", "#1A7F37"}, {"caution", "#9A6700"},
            {"working", "#0969DA"}, {"reminder", "#0969DA"}, {"liked", "#CF222E"},
            {"clock", "#1F2328"}, {"equalizer", "#0969DA"}, {"hairline", "#D8DEE4"},
            {"track", "#C6C9CE"}, {"ringTrack", "#C6C9CE"}, {"fill", "#F6F8FA"},
            {"fillSelected", "#E1E6EB"}, {"hover", "#EFF2F5"}, {"pressed", "#E1E6EB"},
            {"outline", "#D1D9E0"}, {"popup", "#FFFFFF"}, {"popupBorder", "#D1D9E0"},
            {"input", "#F6F8FA"}, {"rim", "#D1D9E0"}, {"indicator", "#8C959F"},
            {"indicatorProgress", "#1F2328"}, {"switchFill", "#F6F8FA"}, {"seekRail", "#D1D9E0"},
            {"tooltip", "#FFFFFF"}, {"tooltipBorder", "#D1D9E0"}
        };
        t.apps = {
            {"claude", "#BC4C00"}, {"codex", "#1A7F37"}, {"antigravity", "#0969DA"},
            {"warning", "#9A6700"}, {"critical", "#D1242F"}
        };
        addTheme(std::move(t));
    }

    // 7. Dracula
    {
        ThemeDefinition t;
        t.id = "dracula";
        t.name = "Dracula";
        t.description = "Dark purple-gray surface with vivid pink, purple, cyan, and green.";
        t.baseId = "dark";
        t.colors = {
            {"surface", "#21222C"}, {"textPrimary", "#F8F8F2"}, {"textSecondary", "#BDBFD0"},
            {"textTertiary", "#858FBB"}, {"accent", "#BD93F9"}, {"onAccent", "#21222C"},
            {"danger", "#FF5555"}, {"success", "#50FA7B"}, {"caution", "#F1FA8C"},
            {"working", "#BD93F9"}, {"reminder", "#BD93F9"}, {"liked", "#FF79C6"},
            {"clock", "#F8F8F2"}, {"equalizer", "#BD93F9"}, {"hairline", "#343746"},
            {"track", "#424553"}, {"ringTrack", "#424553"}, {"fill", "#282A36"},
            {"fillSelected", "#44475A"}, {"hover", "#343746"}, {"pressed", "#44475A"},
            {"outline", "#44475A"}, {"popup", "#282A36"}, {"popupBorder", "#44475A"},
            {"input", "#191A21"}, {"rim", "#44475A"}, {"indicator", "#6272A4"},
            {"indicatorProgress", "#F8F8F2"}, {"switchFill", "#282A36"}, {"seekRail", "#44475A"},
            {"tooltip", "#282A36"}, {"tooltipBorder", "#44475A"}
        };
        t.apps = {
            {"claude", "#FFB86C"}, {"codex", "#50FA7B"}, {"antigravity", "#8BE9FD"},
            {"cursor", "#BDBFD0"}, {"grokBuild", "#BDBFD0"}, {"kimi", "#4FC1E9"},
            {"warning", "#F1FA8C"}, {"critical", "#FF5555"}
        };
        addTheme(std::move(t));
    }

    // 8. Night Owl
    {
        ThemeDefinition t;
        t.id = "night-owl";
        t.name = "Night Owl";
        t.description = "Deep-sea blue designed for late-night coding.";
        t.baseId = "dark";
        t.colors = {
            {"surface", "#011627"}, {"textPrimary", "#D6DEEB"}, {"textSecondary", "#A1B3C8"},
            {"textTertiary", "#7291AA"}, {"accent", "#82AAFF"}, {"onAccent", "#011627"},
            {"danger", "#F25A57"}, {"success", "#ADDB67"}, {"caution", "#ECC48D"},
            {"working", "#82AAFF"}, {"reminder", "#82AAFF"}, {"liked", "#EF5350"},
            {"clock", "#D6DEEB"}, {"equalizer", "#7FDBCA"}, {"hairline", "#122D42"},
            {"track", "#253E51"}, {"ringTrack", "#253E51"}, {"fill", "#0B2942"},
            {"fillSelected", "#1D3B53"}, {"hover", "#0B2942"}, {"pressed", "#1D3B53"},
            {"outline", "#1D3B53"}, {"popup", "#0B253A"}, {"popupBorder", "#1D3B53"},
            {"input", "#01111D"}, {"rim", "#1D3B53"}, {"indicator", "#5F7E97"},
            {"indicatorProgress", "#D6DEEB"}, {"switchFill", "#0B2942"}, {"seekRail", "#1D3B53"},
            {"tooltip", "#0B253A"}, {"tooltipBorder", "#1D3B53"}
        };
        t.apps = {
            {"claude", "#F78C6C"}, {"codex", "#ADDB67"}, {"antigravity", "#82AAFF"},
            {"cursor", "#A1B3C8"}, {"grokBuild", "#A1B3C8"}, {"kimi", "#68CDEB"},
            {"warning", "#ECC48D"}, {"critical", "#EF5350"}
        };
        addTheme(std::move(t));
    }
}

QString ThemeManager::themesDirectory() const
{
    return m_settings ? (m_settings->configDir() + "/themes") : QString();
}

QString ThemeManager::stripJsonCommentsAndTrailingCommas(const QString &raw)
{
    QString out;
    out.reserve(raw.size());
    bool inString = false;
    bool escaped = false;
    for (int i = 0; i < raw.size(); ++i) {
        const QChar c = raw[i];
        if (inString) {
            out.append(c);
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inString = false;
            }
        } else {
            if (c == '"') {
                inString = true;
                out.append(c);
            } else if (c == '/' && i + 1 < raw.size() && raw[i + 1] == '/') {
                while (i < raw.size() && raw[i] != '\n')
                    ++i;
                if (i < raw.size())
                    out.append('\n');
            } else {
                out.append(c);
            }
        }
    }
    // Remove trailing commas before } or ]
    static const QRegularExpression trailingComma(QStringLiteral(",\\s*([}\\]])"));
    out.replace(trailingComma, QStringLiteral("\\1"));
    return out;
}

bool ThemeManager::parseThemeJsonFile(const QString &path, ThemeDefinition &out) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    const QString cleaned = stripJsonCommentsAndTrailingCommas(QString::fromUtf8(file.readAll()));
    QJsonParseError err{};
    const auto doc = QJsonDocument::fromJson(cleaned.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;

    const auto root = doc.object();
    out.id = root.value("id").toString().trimmed();
    out.name = root.value("nameEn").toString(root.value("name").toString()).trimmed();
    if (out.id.isEmpty() || out.name.isEmpty())
        return false;

    out.description = root.value("descriptionEn").toString(root.value("description").toString());
    out.baseId = root.value("base").toString("dark");
    out.builtIn = false;
    out.filePath = path;

    const auto colors = root.value("colors").toObject();
    for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
        const QColor c = parseHexColor(it.value().toString());
        if (c.isValid())
            out.colors.insert(it.key(), c);
    }

    const auto apps = root.value("apps").toObject();
    for (auto it = apps.constBegin(); it != apps.constEnd(); ++it) {
        const QColor c = parseHexColor(it.value().toString());
        if (c.isValid())
            out.apps.insert(it.key(), c);
    }

    const auto fx = root.value("effects").toObject();
    if (fx.contains("rimWidth")) out.rimWidth = qBound(0.0, fx.value("rimWidth").toDouble(1.0), 3.0);
    if (fx.contains("shadowBlur")) out.shadowBlur = qBound(0.0, fx.value("shadowBlur").toDouble(16.0), 40.0);
    if (fx.contains("shadowOpacity")) out.shadowOpacity = qBound(0.0, fx.value("shadowOpacity").toDouble(0.35), 1.0);
    if (fx.contains("scanlines")) out.scanlines = qBound(0.0, fx.value("scanlines").toDouble(0.0), 0.12);

    return true;
}

void ThemeManager::loadCustomThemesFromDisk()
{
    const QString dirPath = themesDirectory();
    if (dirPath.isEmpty())
        return;

    QDir dir(dirPath);
    if (!dir.exists())
        return;

    const auto jsonFiles = dir.entryInfoList({"*.json"}, QDir::Files | QDir::Readable);
    for (const auto &fi : jsonFiles) {
        ThemeDefinition def;
        if (parseThemeJsonFile(fi.absoluteFilePath(), def) && !m_themes.contains(def.id)) {
            m_themeOrder.append(def.id);
            m_themes.insert(def.id, std::move(def));
        }
    }
    const auto subdirs = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &sd : subdirs) {
        const QString themeJson = sd.absoluteFilePath() + "/theme.json";
        if (QFile::exists(themeJson)) {
            ThemeDefinition def;
            if (parseThemeJsonFile(themeJson, def) && !m_themes.contains(def.id)) {
                m_themeOrder.append(def.id);
                m_themes.insert(def.id, std::move(def));
            }
        }
    }
    emit availableThemesChanged();
}

ThemeDefinition ThemeManager::resolveTheme(const QString &id) const
{
    const ThemeDefinition raw = m_themes.value(id, m_themes.value("catppuccin-mocha"));
    ThemeDefinition base = m_themes.value(raw.baseId.isEmpty() ? QStringLiteral("dark") : raw.baseId,
                                          m_themes.value("dark"));
    if (!raw.baseId.isEmpty() && raw.baseId != raw.id) {
        ThemeDefinition merged = base;
        merged.id = raw.id;
        merged.name = raw.name;
        merged.description = raw.description;
        merged.builtIn = raw.builtIn;
        merged.filePath = raw.filePath;
        for (auto it = raw.colors.constBegin(); it != raw.colors.constEnd(); ++it)
            merged.colors.insert(it.key(), it.value());
        for (auto it = raw.apps.constBegin(); it != raw.apps.constEnd(); ++it)
            merged.apps.insert(it.key(), it.value());
        merged.rimWidth = raw.rimWidth;
        merged.shadowBlur = raw.shadowBlur;
        merged.shadowOpacity = raw.shadowOpacity;
        merged.scanlines = raw.scanlines;
        return merged;
    }
    return raw;
}

void ThemeManager::reloadCustomThemes()
{
    registerBuiltInThemes();
    loadCustomThemesFromDisk();
    m_active = resolveTheme(m_themes.contains(m_active.id) ? m_active.id : QStringLiteral("catppuccin-mocha"));
    emit themeChanged();
}

void ThemeManager::selectTheme(const QString &themeId)
{
    if (!m_themes.contains(themeId) || m_active.id == themeId)
        return;
    m_active = resolveTheme(themeId);
    if (m_settings)
        m_settings->setThemeId(themeId);
    emit themeChanged();
}

bool ThemeManager::saveCustomTheme(const QString &id, const QString &name, const QVariantMap &overrides)
{
    const QString dirPath = themesDirectory();
    if (dirPath.isEmpty() || id.trimmed().isEmpty())
        return false;
    QDir().mkpath(dirPath);

    QJsonObject root;
    root["formatVersion"] = 1;
    root["id"] = id.trimmed();
    root["name"] = name.trimmed().isEmpty() ? id.trimmed() : name.trimmed();
    root["base"] = m_active.id;

    QJsonObject colors;
    for (auto it = overrides.constBegin(); it != overrides.constEnd(); ++it) {
        colors.insert(it.key(), it.value().toString());
    }
    root["colors"] = colors;

    const QString path = dirPath + "/" + id.trimmed() + ".json";
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();

    reloadCustomThemes();
    selectTheme(id.trimmed());
    return true;
}

QString ThemeManager::currentThemeId() const { return m_active.id; }
QString ThemeManager::currentThemeName() const { return m_active.name; }

QVariantList ThemeManager::availableThemes() const
{
    QVariantList list;
    for (const auto &id : m_themeOrder) {
        const auto &t = m_themes[id];
        QVariantMap m;
        m["id"] = t.id;
        m["name"] = t.name;
        m["description"] = t.description;
        m["builtIn"] = t.builtIn;
        const auto resolved = resolveTheme(id);
        m["surface"] = resolved.colors.value("surface").name(QColor::HexRgb);
        m["accent"] = resolved.colors.value("accent").name(QColor::HexRgb);
        m["textPrimary"] = resolved.colors.value("textPrimary").name(QColor::HexRgb);
        list.append(m);
    }
    return list;
}

bool ThemeManager::isDark() const
{
    return relativeLuminance(surface()) < 0.25;
}

QString ThemeManager::fontFamily() const
{
    if (!m_settings)
        return {};
    const QString custom = m_settings->fontFamily();
    if (!custom.isEmpty())
        return custom;
    if (m_settings->language() == QStringLiteral("fa"))
        return persianFontFamily();
    return {};
}

QString ThemeManager::persianFontFamily() const
{
    return QStringLiteral("Estedad");
}

void ThemeManager::setFontFamily(const QString &family)
{
    if (m_settings)
        m_settings->setFontFamily(family);
    emit themeChanged();
}

double ThemeManager::backgroundOpacity() const
{
    return m_settings ? m_settings->backgroundOpacity() : 0.96;
}

void ThemeManager::setBackgroundOpacity(double opacity)
{
    if (m_settings)
        m_settings->setBackgroundOpacity(opacity);
    emit themeChanged();
}

QColor ThemeManager::colorToken(const QString &key) const
{
    return m_active.colors.value(key, QColor("#CDD6F4"));
}

QColor ThemeManager::appColor(const QString &appKey) const
{
    QColor c = m_active.apps.value(appKey.toLower());
    if (!c.isValid())
        c = m_active.apps.value(appKey);
    if (!c.isValid())
        c = m_active.apps.value("other", accent());
    return ensureContrast(c, surface(), 3.0);
}

QColor ThemeManager::surface() const { return colorToken("surface"); }

QColor ThemeManager::surfaceTranslucent() const
{
    QColor c = surface();
    c.setAlphaF(static_cast<float>(backgroundOpacity()));
    return c;
}

QColor ThemeManager::textPrimary() const { return colorToken("textPrimary"); }
QColor ThemeManager::textSecondary() const { return colorToken("textSecondary"); }
QColor ThemeManager::textTertiary() const { return colorToken("textTertiary"); }
QColor ThemeManager::accent() const
{
    if (m_settings && !m_settings->customAccent().isEmpty()) {
        const QColor c = parseHexColor(m_settings->customAccent());
        if (c.isValid())
            return c;
    }
    return colorToken("accent");
}
QColor ThemeManager::onAccent() const
{
    if (m_settings && !m_settings->customAccent().isEmpty()) {
        const QColor c = parseHexColor(m_settings->customAccent());
        if (c.isValid())
            return relativeLuminance(c) > 0.42 ? QColor("#11111B") : QColor("#F5F5F7");
    }
    return colorToken("onAccent");
}
QColor ThemeManager::danger() const { return colorToken("danger"); }
QColor ThemeManager::success() const { return colorToken("success"); }
QColor ThemeManager::caution() const { return colorToken("caution"); }
QColor ThemeManager::working() const { return colorToken("working"); }
QColor ThemeManager::reminder() const { return colorToken("reminder"); }
QColor ThemeManager::liked() const { return colorToken("liked"); }
QColor ThemeManager::clockColor() const { return colorToken("clock"); }
QColor ThemeManager::equalizerColor() const
{
    if (m_settings && !m_settings->customAccent().isEmpty())
        return accent();
    return colorToken("equalizer");
}
QColor ThemeManager::hairline() const { return colorToken("hairline"); }
QColor ThemeManager::track() const { return colorToken("track"); }
QColor ThemeManager::ringTrack() const { return colorToken("ringTrack"); }
QColor ThemeManager::fill() const { return colorToken("fill"); }
QColor ThemeManager::fillSelected() const { return colorToken("fillSelected"); }
QColor ThemeManager::hover() const { return colorToken("hover"); }
QColor ThemeManager::pressed() const { return colorToken("pressed"); }
QColor ThemeManager::outline() const { return colorToken("outline"); }
QColor ThemeManager::popup() const { return colorToken("popup"); }
QColor ThemeManager::popupBorder() const { return colorToken("popupBorder"); }
QColor ThemeManager::inputBg() const { return colorToken("input"); }
QColor ThemeManager::rim() const { return colorToken("rim"); }
QColor ThemeManager::shadow() const { return colorToken("shadow"); }
QColor ThemeManager::indicator() const { return colorToken("indicator"); }
QColor ThemeManager::indicatorProgress() const
{
    if (m_settings && !m_settings->customAccent().isEmpty())
        return accent();
    return colorToken("indicatorProgress");
}
QColor ThemeManager::switchFill() const { return colorToken("switchFill"); }
QColor ThemeManager::seekRail() const { return colorToken("seekRail"); }
QColor ThemeManager::warningColor() const { return m_active.apps.value("warning", caution()); }
QColor ThemeManager::criticalColor() const { return m_active.apps.value("critical", danger()); }
double ThemeManager::rimWidth() const
{
    return m_settings ? m_settings->borderWidth() : m_active.rimWidth;
}
double ThemeManager::shadowOpacity() const { return m_active.shadowOpacity; }
double ThemeManager::scanlines() const { return m_active.scanlines; }

} // namespace Atoll
