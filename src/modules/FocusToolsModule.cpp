#include "FocusToolsModule.h"
#include "../core/AppController.h"
#include "../core/LocalizationManager.h"
#include "../core/SettingsManager.h"
#include "../core/SolarCalendar.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QHash>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

#ifdef ATOLL_HAS_MULTIMEDIA
#include <QAudioFormat>
#include <QMediaDevices>
#endif

namespace Atoll {

namespace {

// Safe recursive-descent math parser (+, -, *, /, %, ^, unary +/-, parentheses, sqrt/sin/cos/abs/pi)
class MathParser {
public:
    explicit MathParser(const QString &s) : m_s(s) {}

    bool parse(double &out)
    {
        skipWs();
        out = parseExpr();
        skipWs();
        return m_ok && m_pos == m_s.size() && std::isfinite(out);
    }

private:
    void skipWs()
    {
        while (m_pos < m_s.size() && m_s[m_pos].isSpace()) ++m_pos;
    }

    double parseExpr()
    {
        double v = parseTerm();
        while (m_ok) {
            skipWs();
            if (m_pos < m_s.size() && m_s[m_pos] == '+') { ++m_pos; v += parseTerm(); }
            else if (m_pos < m_s.size() && m_s[m_pos] == '-') { ++m_pos; v -= parseTerm(); }
            else break;
        }
        return v;
    }

    double parseTerm()
    {
        double v = parsePower();
        while (m_ok) {
            skipWs();
            if (m_pos < m_s.size() && (m_s[m_pos] == '*' || m_s[m_pos] == QChar(0x00D7))) { ++m_pos; v *= parsePower(); }
            else if (m_pos < m_s.size() && (m_s[m_pos] == '/' || m_s[m_pos] == QChar(0x00F7))) {
                ++m_pos;
                const double d = parsePower();
                if (std::abs(d) < 1e-12) { m_ok = false; return 0.0; }
                v /= d;
            } else if (m_pos < m_s.size() && m_s[m_pos] == '%') {
                ++m_pos;
                const double d = parsePower();
                if (std::abs(d) < 1e-12) { m_ok = false; return 0.0; }
                v = std::fmod(v, d);
            } else break;
        }
        return v;
    }

    double parsePower()
    {
        double base = parseUnary();
        skipWs();
        if (m_pos < m_s.size() && m_s[m_pos] == '^') {
            ++m_pos;
            return std::pow(base, parsePower());
        }
        return base;
    }

    double parseUnary()
    {
        skipWs();
        if (m_pos < m_s.size() && m_s[m_pos] == '+') { ++m_pos; return parseUnary(); }
        if (m_pos < m_s.size() && m_s[m_pos] == '-') { ++m_pos; return -parseUnary(); }
        return parsePrimary();
    }

    double parsePrimary()
    {
        skipWs();
        if (m_pos >= m_s.size()) { m_ok = false; return 0.0; }
        if (m_s[m_pos] == '(') {
            ++m_pos;
            const double v = parseExpr();
            skipWs();
            if (m_pos >= m_s.size() || m_s[m_pos] != ')') { m_ok = false; return 0.0; }
            ++m_pos;
            return v;
        }
        if (m_s[m_pos].isLetter()) {
            const int start = m_pos;
            while (m_pos < m_s.size() && m_s[m_pos].isLetter()) ++m_pos;
            const QString id = m_s.mid(start, m_pos - start).toLower();
            if (id == QStringLiteral("pi")) return 3.14159265358979323846;
            if (id == QStringLiteral("e")) return 2.71828182845904523536;
            skipWs();
            if (m_pos < m_s.size() && m_s[m_pos] == '(') {
                ++m_pos;
                const double arg = parseExpr();
                skipWs();
                if (m_pos >= m_s.size() || m_s[m_pos] != ')') { m_ok = false; return 0.0; }
                ++m_pos;
                if (id == QStringLiteral("sqrt")) return arg >= 0 ? std::sqrt(arg) : (m_ok = false, 0.0);
                if (id == QStringLiteral("abs")) return std::abs(arg);
                if (id == QStringLiteral("sin")) return std::sin(arg);
                if (id == QStringLiteral("cos")) return std::cos(arg);
                if (id == QStringLiteral("tan")) return std::tan(arg);
                if (id == QStringLiteral("log")) return arg > 0 ? std::log10(arg) : (m_ok = false, 0.0);
                if (id == QStringLiteral("ln")) return arg > 0 ? std::log(arg) : (m_ok = false, 0.0);
            }
            m_ok = false;
            return 0.0;
        }

        const int start = m_pos;
        bool hasDot = false;
        while (m_pos < m_s.size() && (m_s[m_pos].isDigit() || (m_s[m_pos] == '.' && !hasDot))) {
            if (m_s[m_pos] == '.') hasDot = true;
            ++m_pos;
        }
        if (m_pos == start) { m_ok = false; return 0.0; }
        bool okNum = false;
        const double v = m_s.mid(start, m_pos - start).toDouble(&okNum);
        if (!okNum) m_ok = false;
        return v;
    }

    QString m_s;
    int m_pos = 0;
    bool m_ok = true;
};

} // namespace

// --- Procedural Ambient Noise Generator (100% pure C++ PCM 22050Hz 16-bit mono) ---
AmbientNoiseDevice::AmbientNoiseDevice(QObject *parent)
    : QIODevice(parent)
{
    open(QIODevice::ReadOnly);
}

void AmbientNoiseDevice::setMode(const QString &mode)
{
    m_mode = mode;
}

qint64 AmbientNoiseDevice::readData(char *data, qint64 maxlen)
{
    const int samples = static_cast<int>(maxlen / 2);
    auto *out = reinterpret_cast<qint16 *>(data);
    constexpr double sr = 22050.0;

    for (int i = 0; i < samples; ++i) {
        // Fast xorshift32 white noise in [-1, 1]
        m_rng ^= m_rng << 13;
        m_rng ^= m_rng >> 17;
        m_rng ^= m_rng << 5;
        const double white = (static_cast<double>(m_rng) / 2147483648.0) - 1.0;

        double sample = 0.0;
        if (m_mode == QStringLiteral("brown")) {
            m_brown = (m_brown + 0.028 * white) / 1.028;
            sample = m_brown * 3.2;
        } else if (m_mode == QStringLiteral("rain")) {
            // Soft pink noise + gentle random rain patters
            m_b0 = 0.997 * m_b0 + white * 0.029;
            m_b1 = 0.985 * m_b1 + white * 0.032;
            m_b2 = 0.950 * m_b2 + white * 0.048;
            const double pink = (m_b0 + m_b1 + m_b2 + white * 0.045) * 0.95;
            sample = pink;
        } else if (m_mode == QStringLiteral("wind")) {
            m_b0 = 0.996 * m_b0 + white * 0.025;
            m_b1 = 0.975 * m_b1 + white * 0.035;
            m_lfo += 0.14 / sr;
            const double swell = 0.55 + 0.45 * std::sin(m_lfo * 6.2831853);
            sample = (m_b0 + m_b1) * 1.45 * swell;
        } else if (m_mode == QStringLiteral("drone")) {
            // Warm Lo-Fi fifths pad (110Hz + 164.81Hz + 220Hz + subtle shimmer)
            m_phase += 1.0 / sr;
            const double lfo = 0.85 + 0.15 * std::sin(m_phase * 0.5 * 6.2831853);
            const double s1 = std::sin(m_phase * 110.0 * 6.2831853);
            const double s2 = std::sin(m_phase * 164.81 * 6.2831853) * 0.55;
            const double s3 = std::sin(m_phase * 220.0 * 6.2831853) * 0.30;
            const double s4 = std::sin(m_phase * 329.63 * 6.2831853) * 0.12 * lfo;
            m_brown = (m_brown + 0.015 * white) / 1.015;
            sample = (s1 + s2 + s3 + s4) * 0.22 + m_brown * 0.35;
        }

        const double clamped = std::clamp(sample, -0.95, 0.95);
        out[i] = static_cast<qint16>(clamped * 32767.0);
    }
    return samples * 2;
}

// --- FocusToolsModule ---
FocusToolsModule::FocusToolsModule(SettingsManager *settings,
                                   AppController *controller,
                                   QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
{
    if (m_settings) {
        m_pomoTotalSec = m_settings->pomodoroFocusMin() * 60;
        m_pomoRemainingSec = m_pomoTotalSec;
    }

    m_tick.setInterval(200);
    connect(&m_tick, &QTimer::timeout, this, &FocusToolsModule::tickClocks);
    m_tick.start();
}

FocusToolsModule::~FocusToolsModule()
{
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_audioSink) {
        m_audioSink->stop();
        delete m_audioSink;
    }
#endif
}

bool FocusToolsModule::isPersian() const
{
    return m_settings && m_settings->language() == QStringLiteral("fa");
}

QString FocusToolsModule::fmtDigits(const QString &s) const
{
    if (isPersian() && (!m_settings || m_settings->persianDigits()))
        return LocalizationManager::toPersianDigits(s);
    return s;
}

QString FocusToolsModule::formatMinSec(int totalSec)
{
    const int s = std::max(0, totalSec);
    if (s >= 3600)
        return QStringLiteral("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(s / 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString FocusToolsModule::formatStopwatchMs(qint64 ms)
{
    const qint64 clamped = std::max<qint64>(0, ms);
    const qint64 mins = (clamped / 60000) % 60;
    const qint64 secs = (clamped / 1000) % 60;
    const qint64 tenths = (clamped / 100) % 10;
    const qint64 hrs = clamped / 3600000;
    if (hrs > 0)
        return QStringLiteral("%1:%2:%3").arg(hrs).arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2.%3").arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0')).arg(tenths);
}

void FocusToolsModule::tickClocks()
{
    static int subTick = 0;
    const bool oneSecTick = (++subTick % 5 == 0);
    bool changed = false;

    if (m_pomoRunning && oneSecTick) {
        --m_pomoRemainingSec;
        changed = true;
        if (m_pomoRemainingSec <= 0) {
            m_pomoRunning = false;
            const bool fa = isPersian();
            if (m_pomoPhase == QStringLiteral("focus")) {
                ++m_sessionsCompleted;
                if (m_controller) {
                    m_controller->showAlert(
                        fa ? QStringLiteral("جلسه تمرکز کامل شد!") : QStringLiteral("Focus session complete!"),
                        fa ? QStringLiteral("زمان استراحت است") : QStringLiteral("Time for a break"),
                        QStringLiteral("info"), 6000, QStringLiteral("focus"), {}, {}, QStringLiteral("timer"));
                }
                setPomodoroPhase((m_sessionsCompleted % 4 == 0) ? QStringLiteral("long") : QStringLiteral("short"));
            } else {
                if (m_controller) {
                    m_controller->showAlert(
                        fa ? QStringLiteral("استراحت تمام شد!") : QStringLiteral("Break finished!"),
                        fa ? QStringLiteral("آماده جلسه بعدی تمرکز") : QStringLiteral("Ready for next focus session"),
                        QStringLiteral("info"), 6000, QStringLiteral("focus"), {}, {}, QStringLiteral("timer"));
                }
                setPomodoroPhase(QStringLiteral("focus"));
            }
        }
    }

    if (m_timerRunning && oneSecTick) {
        --m_timerRemainingSec;
        changed = true;
        if (m_timerRemainingSec <= 0) {
            m_timerRunning = false;
            m_timerRemainingSec = 0;
            if (m_controller) {
                const bool fa = isPersian();
                m_controller->showAlert(
                    fa ? QStringLiteral("تایمر به پایان رسید!") : QStringLiteral("Timer finished!"),
                    {}, QStringLiteral("warning"), 7000, QStringLiteral("focus"), {}, {}, QStringLiteral("timer"));
            }
        }
    }

    if (m_stopwatchRunning)
        changed = true;

    if (changed)
        emit clockChanged();
}

// --- Pomodoro ---
void FocusToolsModule::togglePomodoro()
{
    m_pomoRunning = !m_pomoRunning;
    if (m_settings && m_settings->pomodoroDnd())
        m_settings->setDoNotDisturb(m_pomoRunning && m_pomoPhase == QStringLiteral("focus"));
    emit clockChanged();
}

void FocusToolsModule::resetPomodoro()
{
    m_pomoRunning = false;
    setPomodoroPhase(m_pomoPhase);
}

void FocusToolsModule::setPomodoroPhase(const QString &phase)
{
    m_pomoPhase = phase;
    m_pomoRunning = false;
    int mins = 25;
    if (phase == QStringLiteral("short"))
        mins = m_settings ? m_settings->pomodoroShortMin() : 5;
    else if (phase == QStringLiteral("long"))
        mins = m_settings ? m_settings->pomodoroLongMin() : 15;
    else
        mins = m_settings ? m_settings->pomodoroFocusMin() : 25;
    m_pomoTotalSec = mins * 60;
    m_pomoRemainingSec = m_pomoTotalSec;
    emit clockChanged();
}

// --- Timer ---
void FocusToolsModule::setTimerMinutes(int minutes)
{
    setTimerSeconds(qBound(1, minutes, 360) * 60);
}

void FocusToolsModule::setTimerSeconds(int seconds)
{
    m_timerRunning = false;
    m_timerTotalSec = qBound(5, seconds, 21600);
    m_timerRemainingSec = m_timerTotalSec;
    emit clockChanged();
}

void FocusToolsModule::toggleTimer()
{
    if (m_timerRemainingSec <= 0)
        m_timerRemainingSec = m_timerTotalSec;
    m_timerRunning = !m_timerRunning;
    emit clockChanged();
}

void FocusToolsModule::resetTimer()
{
    m_timerRunning = false;
    m_timerRemainingSec = m_timerTotalSec;
    emit clockChanged();
}

// --- Stopwatch ---
void FocusToolsModule::toggleStopwatch()
{
    if (m_stopwatchRunning) {
        m_stopwatchAccumMs += m_stopwatchClock.elapsed();
        m_stopwatchRunning = false;
    } else {
        m_stopwatchClock.start();
        m_stopwatchRunning = true;
    }
    emit clockChanged();
}

void FocusToolsModule::lapStopwatch()
{
    const qint64 cur = m_stopwatchAccumMs + (m_stopwatchRunning ? m_stopwatchClock.elapsed() : 0);
    if (cur <= 0) return;
    const QString entry = fmtDigits(QStringLiteral("#%1  %2").arg(m_stopwatchLaps.size() + 1).arg(formatStopwatchMs(cur)));
    m_stopwatchLaps.prepend(entry);
    if (m_stopwatchLaps.size() > 20)
        m_stopwatchLaps.removeLast();
    emit clockChanged();
}

void FocusToolsModule::resetStopwatch()
{
    m_stopwatchRunning = false;
    m_stopwatchAccumMs = 0;
    m_stopwatchLaps.clear();
    emit clockChanged();
}

// --- Ambient Soundscape ---
void FocusToolsModule::setAmbientMode(const QString &mode)
{
    if (m_ambientMode == mode) return;
    m_ambientMode = mode;
    updateAmbientAudio();
    emit ambientChanged();
}

void FocusToolsModule::setAmbientVolume(double vol)
{
    m_ambientVolume = std::clamp(vol, 0.0, 1.0);
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_audioSink)
        m_audioSink->setVolume(static_cast<qreal>(m_ambientVolume));
#endif
    emit ambientChanged();
}

void FocusToolsModule::updateAmbientAudio()
{
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_ambientMode == QStringLiteral("off") || m_ambientMode.isEmpty()) {
        if (m_audioSink) {
            m_audioSink->stop();
            delete m_audioSink;
            m_audioSink = nullptr;
        }
        return;
    }
    m_noiseDevice.setMode(m_ambientMode);
    if (!m_audioSink) {
        QAudioFormat fmt;
        fmt.setSampleRate(22050);
        fmt.setChannelCount(1);
        fmt.setSampleFormat(QAudioFormat::Int16);
        m_audioSink = new QAudioSink(QMediaDevices::defaultAudioOutput(), fmt, this);
        m_audioSink->setVolume(static_cast<qreal>(m_ambientVolume));
        m_audioSink->start(&m_noiseDevice);
    }
#endif
}

// --- Quick Tools ---
QString FocusToolsModule::evaluateCalcOrUnit(const QString &expression) const
{
    QString s = expression.trimmed();
    if (s.isEmpty()) return {};

    // Normalize Persian/Arabic digits to ASCII
    for (int i = 0; i < s.size(); ++i) {
        const ushort u = s.at(i).unicode();
        if (u >= 0x06F0 && u <= 0x06F9) s[i] = QChar('0' + (u - 0x06F0));
        else if (u >= 0x0660 && u <= 0x0669) s[i] = QChar('0' + (u - 0x0660));
    }

    // 1. Unit converter: "<value> <from> to <to>"
    static const QRegularExpression unitRe(
        QStringLiteral(R"(^([+-]?\d+(?:\.\d+)?)\s*([a-zA-Z]+)\s+(?:to|in|->)\s+([a-zA-Z]+)$)"),
        QRegularExpression::CaseInsensitiveOption);
    if (const auto m = unitRe.match(s); m.hasMatch()) {
        const double v = m.captured(1).toDouble();
        const QString from = m.captured(2).toLower();
        const QString to = m.captured(3).toLower();
        double res = 0.0;
        bool ok = true;

        if (from == "c" && to == "f") res = v * 9.0 / 5.0 + 32.0;
        else if (from == "f" && to == "c") res = (v - 32.0) * 5.0 / 9.0;
        else if (from == "c" && to == "k") res = v + 273.15;
        else if (from == "k" && to == "c") res = v - 273.15;
        else if (from == "km" && to == "mi") res = v * 0.621371;
        else if (from == "mi" && to == "km") res = v * 1.609344;
        else if (from == "m" && to == "ft") res = v * 3.28084;
        else if (from == "ft" && to == "m") res = v / 3.28084;
        else if (from == "cm" && to == "in") res = v / 2.54;
        else if (from == "in" && to == "cm") res = v * 2.54;
        else if (from == "kg" && to == "lb") res = v * 2.20462;
        else if (from == "lb" && to == "kg") res = v / 2.20462;
        else if (from == "px" && to == "rem") res = v / 16.0;
        else if (from == "rem" && to == "px") res = v * 16.0;
        else if (from == "gb" && to == "mb") res = v * 1024.0;
        else if (from == "mb" && to == "gb") res = v / 1024.0;
        else if (from == "tb" && to == "gb") res = v * 1024.0;
        else if (from == "gb" && to == "tb") res = v / 1024.0;
        else ok = false;

        if (ok)
            return fmtDigits(QString::number(res, 'g', 6) + QStringLiteral(" ") + to);
    }

    // 2. Math expression
    MathParser parser(s);
    double val = 0.0;
    if (parser.parse(val)) {
        const QString formatted = (std::abs(val - std::round(val)) < 1e-9 && std::abs(val) < 1e12)
            ? QString::number(static_cast<qint64>(std::llround(val)))
            : QString::number(val, 'g', 10);
        return fmtDigits(formatted);
    }
    return {};
}

QVariantMap FocusToolsModule::convertDate(const QString &input) const
{
    const bool fa = isPersian();
    const bool faNum = fa && (!m_settings || m_settings->persianDigits());
    return SolarCalendar::convertDateString(input, fa, faNum);
}

QString FocusToolsModule::fixKeyboardLayout(const QString &input, bool toPersian) const
{
    // Standard Persian (ISIRI 2901 / Windows Persian) <-> US QWERTY mapping
    static const QList<QPair<QChar, QChar>> pairs = {
        {'q', QChar(0x0636)}, {'w', QChar(0x0635)}, {'e', QChar(0x062B)}, {'r', QChar(0x0642)},
        {'t', QChar(0x0641)}, {'y', QChar(0x063A)}, {'u', QChar(0x0639)}, {'i', QChar(0x0647)},
        {'o', QChar(0x062E)}, {'p', QChar(0x062D)}, {'[', QChar(0x062C)}, {']', QChar(0x0686)},
        {'a', QChar(0x0634)}, {'s', QChar(0x0633)}, {'d', QChar(0x06CC)}, {'f', QChar(0x0628)},
        {'g', QChar(0x0644)}, {'h', QChar(0x0627)}, {'j', QChar(0x062A)}, {'k', QChar(0x0646)},
        {'l', QChar(0x0645)}, {';', QChar(0x06A9)}, {'\'', QChar(0x06AF)}, {'\\', QChar(0x067E)},
        {'z', QChar(0x0638)}, {'x', QChar(0x0637)}, {'c', QChar(0x0632)}, {'v', QChar(0x0631)},
        {'b', QChar(0x0630)}, {'n', QChar(0x062F)}, {'m', QChar(0x0626)}, {',', QChar(0x0648)},
        {'H', QChar(0x0622)}, {'C', QChar(0x0698)}, {'M', QChar(0x0621)}, {'?', QChar(0x061F)}
    };
    QHash<QChar, QChar> map;
    for (const auto &p : pairs) {
        if (toPersian) {
            map.insert(p.first, p.second);
            if (!map.contains(p.first.toUpper()))
                map.insert(p.first.toUpper(), p.second);
        } else {
            map.insert(p.second, p.first);
        }
    }
    if (!toPersian) {
        map.insert(QChar(0x064A), 'd'); // Arabic yeh -> d
        map.insert(QChar(0x0643), ';'); // Arabic kaf -> ;
    }

    QString out;
    out.reserve(input.size());
    for (const QChar &ch : input)
        out.append(map.value(ch, ch));
    return out;
}

void FocusToolsModule::copyToClipboard(const QString &text) const
{
    if (auto *cb = QGuiApplication::clipboard())
        cb->setText(text);
}

// --- Property Getters ---
bool FocusToolsModule::hasActiveClock() const
{
    return m_pomoRunning || m_timerRunning || m_stopwatchRunning;
}

QString FocusToolsModule::collapsedClockKind() const
{
    if (m_pomoRunning) return QStringLiteral("pomodoro");
    if (m_timerRunning) return QStringLiteral("timer");
    if (m_stopwatchRunning) return QStringLiteral("stopwatch");
    return {};
}

QString FocusToolsModule::collapsedClockText() const
{
    if (m_pomoRunning) return fmtDigits(formatMinSec(m_pomoRemainingSec));
    if (m_timerRunning) return fmtDigits(formatMinSec(m_timerRemainingSec));
    if (m_stopwatchRunning) {
        const qint64 cur = m_stopwatchAccumMs + m_stopwatchClock.elapsed();
        return fmtDigits(formatStopwatchMs(cur));
    }
    return {};
}

QString FocusToolsModule::pomoPhase() const { return m_pomoPhase; }
bool FocusToolsModule::pomoRunning() const { return m_pomoRunning; }
QString FocusToolsModule::pomoTimeText() const { return fmtDigits(formatMinSec(m_pomoRemainingSec)); }
double FocusToolsModule::pomoProgress() const
{
    return m_pomoTotalSec > 0 ? std::clamp(1.0 - static_cast<double>(m_pomoRemainingSec) / m_pomoTotalSec, 0.0, 1.0) : 0.0;
}
int FocusToolsModule::sessionsCompleted() const { return m_sessionsCompleted; }

bool FocusToolsModule::timerRunning() const { return m_timerRunning; }
int FocusToolsModule::timerRemainingSec() const { return m_timerRemainingSec; }
int FocusToolsModule::timerTotalSec() const { return m_timerTotalSec; }
QString FocusToolsModule::timerText() const { return fmtDigits(formatMinSec(m_timerRemainingSec)); }
double FocusToolsModule::timerProgress() const
{
    return m_timerTotalSec > 0 ? std::clamp(1.0 - static_cast<double>(m_timerRemainingSec) / m_timerTotalSec, 0.0, 1.0) : 0.0;
}

bool FocusToolsModule::stopwatchRunning() const { return m_stopwatchRunning; }
QString FocusToolsModule::stopwatchText() const
{
    const qint64 cur = m_stopwatchAccumMs + (m_stopwatchRunning ? m_stopwatchClock.elapsed() : 0);
    return fmtDigits(formatStopwatchMs(cur));
}
QStringList FocusToolsModule::stopwatchLaps() const { return m_stopwatchLaps; }

QString FocusToolsModule::ambientMode() const { return m_ambientMode; }
double FocusToolsModule::ambientVolume() const { return m_ambientVolume; }

} // namespace Atoll
