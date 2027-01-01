#include "LocalizationManager.h"
#include "SettingsManager.h"

namespace Atoll {

LocalizationManager::LocalizationManager(SettingsManager *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    rebuildStrings();
    if (m_settings) {
        connect(m_settings, &SettingsManager::settingUpdated, this, [this](const QString &key) {
            if (key == QStringLiteral("language") || key == QStringLiteral("persianDigits")) {
                rebuildStrings();
                emit languageChanged();
            }
        });
        connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
            rebuildStrings();
            emit languageChanged();
        });
    }
}

QString LocalizationManager::language() const
{
    return m_settings ? m_settings->language() : QStringLiteral("en");
}

void LocalizationManager::setLanguage(const QString &lang)
{
    if (!m_settings)
        return;
    const QString norm = (lang == QStringLiteral("fa")) ? QStringLiteral("fa") : QStringLiteral("en");
    if (m_settings->language() != norm)
        m_settings->setLanguage(norm);
}

bool LocalizationManager::isPersian() const
{
    return language() == QStringLiteral("fa");
}

bool LocalizationManager::isRtl() const
{
    return isPersian();
}

bool LocalizationManager::persianDigits() const
{
    return m_settings ? m_settings->persianDigits() : true;
}

void LocalizationManager::setPersianDigits(bool enabled)
{
    if (m_settings)
        m_settings->setPersianDigits(enabled);
}

QVariantMap LocalizationManager::strings() const
{
    return m_strings;
}

QString LocalizationManager::tr(const QString &key) const
{
    return m_strings.value(key, key).toString();
}

QString LocalizationManager::toPersianDigits(const QString &text)
{
    static const QChar faDigits[10] = {
        QChar(0x06F0), QChar(0x06F1), QChar(0x06F2), QChar(0x06F3), QChar(0x06F4),
        QChar(0x06F5), QChar(0x06F6), QChar(0x06F7), QChar(0x06F8), QChar(0x06F9)
    };
    QString out = text;
    for (int i = 0; i < out.size(); ++i) {
        const ushort ch = out.at(i).unicode();
        if (ch >= '0' && ch <= '9')
            out[i] = faDigits[ch - '0'];
    }
    return out;
}

bool LocalizationManager::containsPersian(const QString &text)
{
    for (const QChar &c : text) {
        const ushort u = c.unicode();
        if ((u >= 0x0600 && u <= 0x06FF) || (u >= 0xFB50 && u <= 0xFDFF) || (u >= 0xFE70 && u <= 0xFEFF))
            return true;
    }
    return false;
}

QString LocalizationManager::digits(const QString &text) const
{
    if (isPersian() && persianDigits())
        return toPersianDigits(text);
    return text;
}

QString LocalizationManager::digitsAlwaysFa(const QString &text) const
{
    return toPersianDigits(text);
}

void LocalizationManager::toggleLanguage()
{
    setLanguage(isPersian() ? QStringLiteral("en") : QStringLiteral("fa"));
}

void LocalizationManager::rebuildStrings()
{
    const bool fa = isPersian();
    auto put = [&](const char *key, const char *en, const char *persian) {
        m_strings.insert(QString::fromLatin1(key),
                         fa ? QString::fromUtf8(persian) : QString::fromUtf8(en));
    };

    // App & Tray
    put("appName", "Atoll", "آتول");
    put("appSubtitle", "Dynamic Island & Desktop HUD", "داینامیک آیلند و داشبورد دسکتاپ");
    put("trayExpand", "Expand / Collapse", "باز / جمع کردن جزیره");
    put("trayCycleStyle", "Cycle Style (Notch / Capsule / Indicator)", "تغییر ظاهر (ناچ / کپسول / نشانگر)");
    put("trayPassThrough", "Mouse Pass-Through", "عبور موس از جزیره");
    put("trayHide", "Hide / Show Island", "پنهان / نمایش جزیره");
    put("trayDnd", "Do Not Disturb", "مزاحم نشوید");
    put("trayKeepAwake", "Keep Screen Awake (Caffeine)", "بیدار ماندن نمایشگر");
    put("traySettings", "Settings", "تنظیمات");
    put("trayLanguage", "Switch Language (EN / فا)", "تغییر زبان (فارسی / EN)");
    put("trayQuit", "Quit Atoll", "خروج از آتول");

    // Page Titles
    put("pageAi", "AI Usage", "مصرف هوش مصنوعی");
    put("pageMedia", "Music", "موسیقی");
    put("pageMonitor", "System Monitor", "پایش سیستم");
    put("pageDevices", "Device Batteries", "باتری دستگاه‌ها");
    put("pageClipboard", "Clipboard & Files", "کلیپ‌بورد و فایل");
    put("pageNotices", "Notices & Agents", "اعلان‌ها و ایجنت‌ها");
    put("pagePlanner", "Planner", "تقویم و برنامه‌ریزی");
    put("pageWeather", "Weather", "آب‌وهوا");
    put("pageFocus", "Focus & Tools", "تمرکز و ابزارها");
    put("pageTranslate", "Translate", "ترجمه");
    put("pageAtena", "Atena", "آتنا");
    put("settings", "Settings", "تنظیمات");

    // Atena (Local Ollama AI Chat)
    put("atenaNewChat", "New", "جدید");
    put("atenaNewChatTitle", "New Chat", "گفتگوی جدید");
    put("atenaSearchChats", "Search chats...", "جست‌وجوی گفتگوها...");
    put("atenaNoChats", "No conversations yet", "هنوز گفتگویی ثبت نشده");
    put("atenaNoMatchingChats", "No matching chats", "گفتگویی یافت نشد");
    put("atenaOnline", "Online", "آنلاین");
    put("atenaOffline", "Offline", "آفلاین");
    put("atenaConnecting", "Connecting...", "در حال اتصال...");
    put("atenaSelectModel", "Select model", "انتخاب مدل");
    put("atenaNoModels", "No models", "بدون مدل");
    put("atenaFilterModels", "Filter installed models...", "فیلتر مدل‌های نصب‌شده...");
    put("atenaNoMatchingModels", "No matching models found", "مدلی یافت نشد");
    put("atenaOllamaOfflineHint", "Ollama is offline — start Ollama and refresh", "Ollama آفلاین است — Ollama را اجرا و بروزرسانی کنید");
    put("atenaReadyWith", "Local AI workspace · Ready with", "فضای هوش مصنوعی محلی · آماده با");
    put("atenaComposerPh", "Message Atena... (Enter to send, Shift+Enter newline)", "پیام به آتنا... (ارسال با Enter)");
    put("atenaComposerOfflinePh", "Start Ollama or select a model to chat...", "برای گفتگو Ollama را روشن یا مدلی انتخاب کنید...");
    put("atenaAttach", "Attach", "پیوست");
    put("atenaThinking", "Thinking", "تفکر");
    put("atenaThinkingOn", "Thinking: On", "تفکر: روشن");
    put("atenaThinkingOff", "Thinking: Off", "تفکر: خاموش");
    put("atenaThinkingActive", "Thinking...", "در حال تفکر...");
    put("atenaThoughtProcess", "Thought Process", "روند تفکر");
    put("atenaRegenerate", "Regenerate", "تولید مجدد");
    put("atenaEdit", "Edit", "ویرایش");
    put("atenaSaveSend", "Save & Send", "ذخیره و ارسال");
    put("atenaLatest", "Latest", "آخرین پیام");
    put("atenaDropHint", "Drop images or code/text files to attach", "تصاویر یا فایل‌های کد/متن را اینجا رها کنید");
    put("atenaSettingsTitle", "Atena Settings", "تنظیمات آتنا");
    put("atenaSettingsSub", "Ollama server & generation parameters", "سرور Ollama و پارامترهای تولید متن");
    put("atenaOllamaUrl", "Ollama Host URL", "آدرس سرور Ollama");
    put("atenaSystemPrompt", "System Prompt", "پرامپت سیستم");
    put("atenaSystemPromptPh", "Optional instructions applied to every chat...", "دستورالعمل اختیاری برای همه گفتگوها...");
    put("atenaTemperature", "Temperature", "دما (Temperature)");
    put("atenaTopP", "Top-P", "Top-P");
    put("atenaContextSize", "Context (num_ctx)", "حافظه متن (num_ctx)");
    put("atenaKeepAlive", "Keep-Alive", "زمان نگهداری مدل");
    put("atenaThinkingDesc", "Request reasoning traces from supported models", "درخواست روند استدلال از مدل‌های پشتیبان");
    put("atenaHistory", "Chats", "گفتگوها");

    // Translate
    put("translateAutoShort", "Auto", "خودکار");
    put("translateAutoFlip", "Smart FA⇄EN", "تبدیل هوشمند");
    put("translatePaste", "Paste", "چسباندن");
    put("translatePlaceholder", "Type or paste text to translate (Ctrl+Enter)...", "متن را بنویسید یا پیست کنید (Ctrl+Enter)...");
    put("translateDidYouMean", "Did you mean:", "منظورتان این بود:");
    put("translateAction", "Translate", "ترجمه");
    put("translateOutputHint", "Google Translate result appears here", "نتیجه ترجمه گوگل اینجا نمایش داده می‌شود");
    put("translating", "Translating...", "در حال ترجمه...");
    put("translateHistory", "Recent translations", "تاریخچه ترجمه‌ها");
    put("translateNoHistory", "No recent translations yet", "هنوز ترجمه‌ای ثبت نشده است");

    // Common Actions
    put("save", "Save", "ذخیره");
    put("cancel", "Cancel", "انصراف");
    put("close", "Close", "بستن");
    put("clear", "Clear", "پاک کردن");
    put("back", "Back", "بازگشت");
    put("search", "Search", "جست‌وجو");
    put("add", "Add", "افزودن");
    put("remove", "Remove", "حذف");
    put("refresh", "Refresh", "بروزرسانی");
    put("preview", "Preview", "پیش‌نمایش");
    put("reset", "Reset", "بازنشانی");
    put("start", "Start", "شروع");
    put("pause", "Pause", "توقف");
    put("resume", "Resume", "ادامه");
    put("stop", "Stop", "توقف کامل");
    put("today", "Today", "امروز");
    put("all", "All", "همه");
    put("favorites", "Favorites", "علاقه‌مندی‌ها");
    put("active", "Active", "فعال");
    put("off", "Off", "خاموش");
    put("on", "On", "روشن");
    put("copy", "Copy", "کپی");
    put("copied", "Copied", "کپی شد");
    put("run", "Run", "اجرا");
    put("end", "End", "بستن");
    put("force", "Force", "اجباری");
    put("connect", "Connect", "اتصال");
    put("allow", "Allow", "تایید");
    put("deny", "Deny", "رد");
    put("send", "Send", "ارسال");

    // Planner & Solar Hijri
    put("events", "Events", "رویدادها");
    put("todos", "To-dos", "کارها");
    put("note", "Note", "یادداشت");
    put("addEvent", "Add event", "افزودن رویداد");
    put("eventTitlePh", "Event title...", "عنوان رویداد...");
    put("noEvents", "No events scheduled", "رویدادی ثبت نشده است");
    put("addTodoPh", "Add a to-do and press Enter...", "کار جدید را بنویسید و Enter بزنید...");
    put("anytime", "Anytime", "بدون تاریخ");
    put("notePlaceholder", "Write your note for ", "یادداشت خود را بنویسید برای ");
    put("inProgress", "In progress", "در حال اجرا");
    put("ended", "Ended", "پایان یافته");
    put("scheduled", "Scheduled", "زمان‌بندی شده");
    put("allDay", "All day", "تمام روز");
    put("nowruzLabel", "Nowruz", "نوروز");
    put("daysToNowruz", "days to Nowruz", "روز تا نوروز");
    put("daysUntil", "days to", "روز تا");
    put("dayShort", "d", " روز");
    put("exportIcs", "Export .ics", "خروجی .ics");
    put("repeatLbl", "Repeat", "تکرار");
    put("repNone", "Once", "یک‌بار");
    put("repDaily", "Daily", "روزانه");
    put("repWeekdays", "Weekdays", "روزهای کاری");
    put("repWeekly", "Weekly", "هفتگی");
    put("repMonthly", "Monthly", "ماهانه");
    put("repYearly", "Yearly", "سالانه");
    put("solarHijri", "Solar Hijri", "شمسی");
    put("gregorian", "Gregorian", "میلادی");
    put("saturday", "Saturday", "شنبه");
    put("monday", "Monday", "دوشنبه");
    put("sunday", "Sunday", "یکشنبه");

    // Media & Local Music (Orbit Parity)
    put("nothingPlaying", "Nothing is playing", "آهنگی در حال پخش نیست");
    put("nothingPlayingSub", "Add a Local Music folder or play in any media app", "پوشه موسیقی محلی اضافه کنید یا در هر پخش‌کننده‌ای آهنگ بگذارید");
    put("localMusic", "Local Music", "موسیقی محلی");
    put("nowPlaying", "Now Playing", "در حال پخش");
    put("library", "Library", "کتابخانه");
    put("queue", "Queue", "صف پخش");
    put("songs", "Songs", "آهنگ‌ها");
    put("artists", "Artists", "خواننده‌ها");
    put("albums", "Albums", "آلبوم‌ها");
    put("folders", "Folders", "پوشه‌ها");
    put("playlists", "Playlists", "لیست پخش");
    put("smartMixes", "Smart Mixes", "میکس هوشمند");
    put("solarRecap", "Solar Recap", "آمار شنیدن");
    put("addFolder", "+ Add folder", "+ افزودن پوشه");
    put("rescan", "Rescan", "اسکن مجدد");
    put("searchLibraryPh", "Search songs, artists, albums...", "جست‌وجوی آهنگ، خواننده، آلبوم...");
    put("sleepTimer", "Sleep timer", "تایمر خواب");
    put("cancelTimer", "Cancel timer", "لغو تایمر");
    put("endOfTrack", "End of track", "پایان این آهنگ");
    put("endOfAlbum", "End of album", "پایان آلبوم");
    put("endOfQueue", "End of queue", "پایان صف پخش");
    put("audioOutput", "Audio output", "خروجی صدا");
    put("noSyncedLyrics", "No synced lyrics available", "متن هماهنگ موجود نیست");
    put("lyrics", "Lyrics", "متن آهنگ");
    put("syncOffset", "Sync", "همگام‌سازی");
    put("newPlaylistPh", "New playlist name...", "نام لیست پخش جدید...");
    put("playAll", "Play all", "پخش همه");
    put("tracksCount", "tracks", "قطعه");
    put("totalPlays", "Total plays", "تعداد پخش");
    put("listeningTime", "Listening time", "زمان شنیدن");
    put("topTracks", "Top Tracks", "پربازدیدترین آهنگ‌ها");
    put("topArtists", "Top Artists", "برترین خواننده‌ها");
    put("mostPlayed", "Most Played", "پرتکرارترین‌ها");
    put("recentlyAdded", "Recently Added", "تازه‌اضافه‌شده‌ها");
    put("unplayedGems", "Unplayed Gems", "شنیده‌نشده‌ها");
    put("favoritesMix", "Favorites Mix", "میکس علاقه‌مندی‌ها");
    put("minShort", "min", "دقیقه");
    put("upNext", "Up Next", "صف پخش بعدی");
    put("volume", "Volume", "صدا");
    put("mute", "Mute", "بی‌صدا");
    put("pinSource", "Pin player", "پین کردن پخش‌کننده");
    put("importMusicDir", "Import ~/Music", "افزودن پوشه Music");
    put("playNext", "Play next", "پخش بعدی");
    put("addToQueue", "Add to queue", "افزودن به صف");
    put("addToPlaylist", "Add to playlist", "افزودن به لیست پخش");
    put("clearQueue", "Clear queue", "پاکسازی صف");
    put("emptyQueue", "Queue is empty", "صف پخش خالی است");
    put("emptyLibrary", "No tracks found yet", "هنوز آهنگی اضافه نشده است");
    put("browseTracks", "Open", "مشاهده");
    put("backdropGlow", "Ambient glow", "نور محیطی کاور");
    put("eqSpectrum", "Spectrum", "طیف موج");

    // AI Usage
    put("used", "used", "مصرف‌شده");
    put("left", "left", "باقی‌مانده");
    put("notConnected", "Not connected", "متصل نیست");
    put("localUsageSynced", "Local usage synced", "مصرف محلی همگام شد");
    put("localDaemonActive", "Local daemon active", "سرویس محلی فعال");
    put("signInLocally", "Sign in locally or add API key", "ورود محلی یا افزودن کلید API");
    put("week", "Week", "هفته");
    put("showingUsed", "Showing used %", "نمایش درصد مصرف‌شده");
    put("showingRemaining", "Showing remaining %", "نمایش درصد باقی‌مانده");
    put("apiKeys", "API Keys (DeepSeek / OpenRouter)", "کلیدهای API");
    put("hideApiKeys", "Hide API Keys", "بستن کلیدهای API");
    put("modelDetails", "Model details ›", "جزئیات مدل‌ها ‹");
    put("modelBreakdown", "Model Token & Cost Breakdown", "جزئیات توکن و هزینه مدل‌ها");
    put("days7", "7 Days", "۷ روز");
    put("noModelRecords", "No local model token records found for this period", "رکورد مصرفی برای این بازه یافت نشد");
    put("savedEncrypted", "Saved (encrypted)", "ذخیره شد (رمزنگاری‌شده)");
    put("aiToolsFilter", "Tools", "ابزارها");
    put("inTokens", "In", "ورودی");
    put("outTokens", "Out", "خروجی");

    // System Monitor
    put("openApps", "Open apps", "برنامه‌های باز");
    put("tasks", "Tasks", "پردازش‌ها");
    put("appsTab", "Apps", "برنامه‌ها");
    put("cpuTab", "CPU", "پردازنده");
    put("memTab", "Mem", "حافظه");
    put("filterTasksPh", "Filter apps/tasks, or type command + Enter...", "فیلتر برنامه‌ها یا اجرای دستور با Enter...");
    put("noWindows", "No open windows detected", "پنجره بازی شناسایی نشد");

    // Devices
    put("noDevices", "No wireless peripherals reporting battery", "دستگاه بی‌سیمی گزارش باتری نمی‌دهد");
    put("noDevicesSub", "Monitors UPower, BlueZ Bluetooth Battery1, and read-only HID devices", "پایش خودکار UPower، بلوتوث و دستگاه‌های HID");
    put("charging", "Charging", "در حال شارژ");
    put("renameDevice", "Rename", "تغییر نام");
    put("shownInBar", "Shown in bar", "نمایش در نوار");
    put("hiddenInBar", "Hidden from bar", "مخفی از نوار");

    // Clipboard & Files
    put("clipboard", "Clipboard", "کلیپ‌بورد");
    put("links", "Links", "لینک‌ها");
    put("code", "Code", "کد");
    put("colors", "Colors", "رنگ‌ها");
    put("images", "Images", "تصاویر");
    put("docs", "Docs", "اسناد");
    put("archives", "Archives", "فشرده");
    put("pinPhrasePh", "Pin a quick snippet / phrase...", "سنجاق متن یا عبارت آماده...");
    put("openFolder", "Open folder", "بازکردن پوشه");
    put("searchClipPh", "Search clipboard history and held files...", "جست‌وجو در تاریخچه کلیپ‌بورد و فایل‌ها...");
    put("copyHint", "Copy text, links, code, colors, or images", "متن، لینک، کد، رنگ یا تصویر کپی کنید");
    put("fileTransfer", "File transfer", "انتقال فایل");
    put("dragAll", "Drag all", "کشیدن همه");
    put("missingFile", "Missing file", "فایل یافت نشد");
    put("dropFilesHint", "Drop files onto notch or here", "فایل‌ها را روی ناچ یا اینجا رها کنید");
    put("dropFilesSub", "Paths only · Click to copy · Dbl-click to open", "فقط مسیر · کلیک برای کپی · دابل‌کلیک برای باز کردن");

    // Notices & Agents
    put("agentsTab", "Agents", "ایجنت‌ها");
    put("mailTab", "Mail", "ایمیل");
    put("agentHooks", "Agent Hooks", "قلاب‌های ایجنت");
    put("mailbox", "Mailbox", "صندوق ایمیل");
    put("agentSessions", "Agent Sessions", "نشست‌های ایجنت");
    put("noticeDetails", "Notice Details", "جزئیات اعلان");
    put("allCaughtUp", "All caught up", "همه اعلان‌ها خوانده شدند");
    put("noticesTitle", "Notices", "اعلان‌ها");
    put("itemsCount", "items", "مورد");
    put("noNotices", "No notifications yet", "هنوز اعلانی دریافت نشده");
    put("copyCode", "Copy code", "کپی کد");

    // Weather
    put("searchCityPh", "Search city...", "جست‌وجوی شهر...");
    put("feelsLike", "Feels like", "دمای حسی");
    put("humidity", "Humidity", "رطوبت");
    put("wind", "Wind", "باد");
    put("air", "Air", "کیفیت هوا");
    put("hourlyForecast", "Hourly forecast", "پیش‌بینی ساعتی");
    put("dailyForecast", "7-day forecast", "پیش‌بینی ۷ روزه");
    put("detailsTab", "Details", "جزئیات");
    put("hourlyTab", "Hourly", "ساعتی");
    put("dailyTab", "Daily", "روزانه");
    put("uvIndex", "UV Index", "شاخص فرابنفش");
    put("pressure", "Pressure", "فشار هوا");
    put("visibility", "Visibility", "دید افقی");
    put("airQuality", "Air Quality", "کیفیت هوا");
    put("unavailable", "Unavailable", "در دسترس نیست");
    put("updated", "Updated", "بروزرسانی");
    put("nowLbl", "Now", "اکنون");
    put("locating", "Locating...", "در حال مکان‌یابی...");

    // Focus, Timer, Stopwatch, Ambient & Quick Tools (Bonus + Orbit Clock)
    put("pomodoroTab", "Pomodoro", "پومودورو");
    put("timerTab", "Timer", "تایمر");
    put("stopwatchTab", "Stopwatch", "کرنومتر");
    put("toolsTab", "Quick Tools", "ابزارک سریع");
    put("focusMode", "Focus", "تمرکز");
    put("shortBreak", "Short Break", "استراحت کوتاه");
    put("longBreak", "Long Break", "استراحت بلند");
    put("sessionsDone", "Sessions", "جلسات امروز");
    put("ambientSounds", "Ambient Sound", "صدای محیطی");
    put("ambientOff", "Silent", "خاموش");
    put("ambientRain", "Rain", "باران");
    put("ambientBrown", "Brown Noise", "نویز قهوه‌ای");
    put("ambientWind", "Wind", "نسیم");
    put("ambientDrone", "Warm Lo-Fi", "فضای آرام");
    put("lap", "Lap", "دور");
    put("laps", "Laps", "دورها");
    put("calcTitle", "Calculator & Units", "ماشین‌حساب و تبدیل واحد");
    put("calcPh", "e.g. (125*4)/2  or  100 km to mi  or  24 c to f", "مثلاً (125*4)/2 یا 100 km to mi یا 24 c to f");
    put("dateConvTitle", "Jalali ↔ Gregorian Date", "تبدیل تاریخ شمسی ↔ میلادی");
    put("dateConvPh", "1405/10/02  or  2026-12-23", "1405/10/02 یا 2026-12-23");
    put("layoutFixTitle", "Persian ↔ English Keyboard Fixer", "تبدیل حروف کیبورد (sghl ↔ سلام)");
    put("layoutFixPh", "Type 'sghl' -> 'سلام' or 'اثممخ' -> 'hello'", "مثلاً sghl → سلام یا اثممخ → hello");
    put("toPersian", "→ فارسی", "→ فارسی");
    put("toEnglish", "→ English", "→ انگلیسی");
    put("keepAwake", "Caffeine", "بیدارماندن");
    put("dndMode", "DND", "سکوت");

    // Solar Extras Alerts
    put("alertVolume", "Volume", "صدا");
    put("alertMuted", "Muted", "بی‌صدا");
    put("alertBrightness", "Brightness", "روشنایی");
    put("alertCharging", "Charging", "در حال شارژ");
    put("alertPluggedIn", "Plugged in", "متصل به برق");
    put("alertUnplugged", "On battery", "روی باتری");
    put("alertUsbDrive", "USB drive", "حافظه USB");
    put("alertHeadset", "Headphones", "هدفون");
    put("alertCapsOn", "Caps Lock on", "کپس‌لاک روشن");
    put("alertCapsOff", "Caps Lock off", "کپس‌لاک خاموش");
    put("alertLanguage", "Language", "زبان کیبورد");
    put("alertCopy", "Copied", "کپی شد");
    put("alertMicMuted", "Mic muted", "میکروفون بی‌صدا");
    put("alertMicLive", "Mic live", "میکروفون فعال");
    put("alertCameraOn", "Camera on", "دوربین فعال شد");
    put("alertMicOn", "Mic in use", "میکروفون در حال استفاده");
    put("alertTimerDone", "Timer finished!", "تایمر به پایان رسید!");
    put("alertFocusDone", "Focus session complete!", "جلسه تمرکز کامل شد!");
    put("alertBreakDone", "Break finished — back to focus!", "استراحت تمام شد!");
    put("alertAddedFav", "Added to Favorites", "به علاقه‌مندی‌ها اضافه شد");
    put("alertPlaying", "Playing", "در حال پخش");
    put("alertPaused", "Paused", "متوقف شد");
    put("freeSpace", "free", "آزاد");
    put("connected", "Connected", "متصل شد");

    // Settings Sections
    put("secGeneral", "General", "عمومی");
    put("secAppearance", "Appearance", "ظاهر و تم");
    put("secBar", "Island Bar", "نوار جزیره");
    put("secSolar", "Solar Extras", "امکانات خورشیدی");
    put("secMusic", "Local Music", "موسیقی محلی");
    put("secLayout", "Pages & Size", "صفحات و ابعاد");
    put("secModules", "Modules", "ماژول‌ها");
    put("secSystem", "About & Backup", "درباره و پشتیبان");

    // Settings Labels
    put("languageLabel", "Language", "زبان رابط کاربری");
    put("persianDigitsLbl", "Persian numerals (۰-۹)", "اعداد فارسی (۰-۹)");
    put("collapsedStyle", "Collapsed style", "حالت جمع‌شده");
    put("notchStyle", "Notch", "ناچ");
    put("capsuleStyle", "Capsule", "کپسول");
    put("indicatorStyle", "Indicator", "نشانگر");
    put("position", "Position", "جایگاه");
    put("expandClock", "Expand & Clock", "بازشدن و ساعت");
    put("performance", "Performance", "عملکرد");
    put("hoverDelay", "Hover delay", "تاخیر هاور");
    put("closeDelay", "Close", "بسته‌شدن");
    put("launchAtStartup", "Launch at startup", "اجرای خودکار در شروع سیستم");
    put("springAnimations", "Spring animations", "انیمیشن‌های فنری");
    put("hideFullscreen", "Hide in fullscreen", "پنهان در تمام‌صفحه");
    put("indicatorMaximized", "Indicator when maximized", "خط نشانگر در پنجره بزرگ");
    put("oledShift", "OLED pixel shift (1px/2m)", "جابه‌جایی پیکسل OLED");
    put("mousePassThrough", "Mouse pass-through", "عبور موس از جزیره");
    put("showDateClock", "Show date beside clock", "نمایش تاریخ کنار ساعت");
    put("skydiveYield", "Yield to overlapping overlays (Skydive)", "کنار رفتن هنگام هم‌پوشانی (Skydive)");
    put("accentColor", "Accent color", "رنگ تاکیدی");
    put("reloadCustom", "Reload custom", "بارگذاری تم‌ها");
    put("opacity", "Opacity", "شفافیت");
    put("radius", "Radius", "گردی گوشه");
    put("border", "Border", "حاشیه");
    put("scale", "Scale", "مقیاس");
    put("font", "Font", "فونت");
    put("autoWidthLbl", "Auto-size collapsed width", "عرض خودکار جزیره");
    put("showClockLbl", "Show clock in island", "نمایش ساعت در جزیره");
    put("barHeightLbl", "Bar height", "ارتفاع نوار");
    put("fixedWidthLbl", "Fixed width", "عرض ثابت");
    put("collapsedItemsHint", "Collapsed island items (toggle & reorder)", "اجزای جزیره جمع‌شده (فعال‌سازی و ترتیب)");
    put("iranianCalendar", "Iranian Solar Calendar", "تقویم ایرانی و شمسی");
    put("liveAlerts", "Live System Alerts & Privacy", "اعلان‌های لحظه‌ای و حریم خصوصی");
    put("previewAlert", "Preview alert", "پیش‌نمایش اعلان");
    put("alertDuration", "Alert duration", "مدت نمایش اعلان");
    put("solarDualDateLbl", "Show Gregorian dual date", "نمایش تاریخ میلادی کنار شمسی");
    put("solarFridayLbl", "Highlight Fridays in red", "رنگ قرمز جمعه‌ها");
    put("solarHolidaysLbl", "Official Iranian holidays", "تعطیلات رسمی ایران");
    put("solarEventsLbl", "Cultural & religious occasions", "مناسبت‌های ملی و مذهبی");
    put("solarNowruzLbl", "Nowruz countdown", "شمارش معکوس نوروز");
    put("solarNextHolidayLbl", "Next holiday countdown", "شمارش معکوس تعطیلی بعدی");
    put("localFoldersTitle", "Music Folders", "پوشه‌های موسیقی");
    put("crossfadeLbl", "Crossfade", "هم‌پوشانی (Crossfade)");
    put("gaplessLbl", "Gapless playback", "پخش بدون وقفه");
    put("normalizeLbl", "Volume normalization", "یکسان‌سازی بلندی صدا");
    put("smartShuffleLbl", "Smart shuffle", "شافل هوشمند");
    put("pauseUnplugLbl", "Pause on headphone unplug", "توقف با قطع هدفون");
    put("pauseOtherLbl", "Pause when another app plays", "توقف هنگام پخش برنامه دیگر");
    put("skipShortLbl", "Skip clips under 30s", "رد کردن کلیپ‌های زیر ۳۰ ثانیه");
    put("recursiveLbl", "Scan subfolders", "اسکن زیرپوشه‌ها");
    put("dedupeLbl", "Deduplicate tracks", "حذف آهنگ‌های تکراری");
    put("resumeStateLbl", "Remember last track & queue", "ادامه از آخرین آهنگ و صف");
    put("presetsTitle", "Quick Island Presets", "پیش‌تنظیم‌های آماده جزیره");
    put("backupTitle", "Backup & Updates", "پشتیبان‌گیری و بروزرسانی");
    put("exportBackup", "Export settings backup", "خروجی پشتیبان تنظیمات");
    put("importBackup", "Import backup", "بازیابی پشتیبان");
    put("checkUpdates", "Check for updates", "بررسی نسخه جدید");
    put("resetAll", "Reset all settings", "بازنشانی تمام تنظیمات");
    put("panelWidth", "Panel width", "عرض پنل");
    put("panelHeight", "Panel height", "ارتفاع پنل");
    put("enabledPagesOrder", "Enabled pages & order", "صفحات فعال و ترتیب آن‌ها");
    put("snapToEdge", "Snap back to edge", "بازگشت به جایگاه لبه");
    put("posTop", "Top", "بالا");
    put("posBottom", "Bottom", "پایین");
    put("posLeft", "Left", "چپ");
    put("posRight", "Right", "راست");
    put("posTaskbar", "Taskbar", "تسک‌بار");
    put("modeHover", "Hover", "هاور موس");
    put("modeClick", "Click", "کلیک");
    put("profSaver", "Saver", "کم‌مصرف");
    put("profBalanced", "Balanced", "متعادل");
    put("profSmooth", "Smooth", "روان");
    put("presetMinimal", "Minimal", "مینیمال");
    put("presetSolar", "Iranian Solar", "تقویم خورشیدی");
    put("presetMusic", "Music Studio", "استودیو موسیقی");
    put("presetProd", "Productivity", "بهره‌وری");
    put("quotaNoticesLbl", "AI quota 70% / 90% alerts", "هشدار مصرف ۷۰٪ و ۹۰٪ هوش مصنوعی");
    put("nestedRingsLbl", "Nested concentric quota rings", "حلقه‌های تودرتوی سهمیه");
    put("hwTempsLbl", "Show hardware temperatures", "نمایش دمای سخت‌افزار");
    put("recordClipLbl", "Record clipboard history", "ثبت تاریخچه کلیپ‌بورد");
    put("batEstLbl", "Battery drain/charge time estimates", "تخمین زمان شارژ و دشارژ باتری");
    put("pomoDndLbl", "Auto DND during Pomodoro focus", "حالت سکوت خودکار در پومودورو");
    put("monitorPalLbl", "Monitor palette", "پالت رنگ پایش سیستم");
    put("cpuCoreViewLbl", "CPU core layout", "نمایش هسته‌های پردازنده");
    put("batWarnLbl", "Battery warn", "هشدار باتری");
    put("batCritLbl", "Critical", "بحرانی");
    put("clipRetentionLbl", "Clipboard retention", "ماندگاری کلیپ‌بورد");
    put("retExit", "Clear on exit", "پاکسازی با خروج");
    put("ret1d", "1 Day", "۱ روز");
    put("ret7d", "7 Days", "۷ روز");
    put("ret30d", "30 Days", "۳۰ روز");
    put("pomoDurLbl", "Pomodoro (Focus / Short / Long)", "زمان پومودورو (تمرکز / کوتاه / بلند)");
    put("hotkeysLbl", "Global Shortcuts", "میان‌برهای سراسری");
    put("backupImported", "Backup restored successfully", "پشتیبان با موفقیت بازیابی شد");
}

} // namespace Atoll
