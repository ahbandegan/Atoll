#include "MarkdownParser.h"

#include "TextDirectionHelper.h"

#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

namespace atena {

namespace {

// Catppuccin Mocha syntax colors
constexpr QLatin1StringView kColorComment("#6c7086");
constexpr QLatin1StringView kColorString("#a6e3a1");
constexpr QLatin1StringView kColorKeyword("#cba6f7");
constexpr QLatin1StringView kColorType("#f9e2af");
constexpr QLatin1StringView kColorNumber("#fab387");
constexpr QLatin1StringView kColorFunction("#89b4fa");
constexpr QLatin1StringView kColorPreproc("#f5c2e7");

QString escapeHtml(QStringView text) {
    QString out;
    out.reserve(text.size() + 16);
    for (const QChar ch : text) {
        switch (ch.unicode()) {
        case '&':
            out.append(QStringLiteral("&amp;"));
            break;
        case '<':
            out.append(QStringLiteral("&lt;"));
            break;
        case '>':
            out.append(QStringLiteral("&gt;"));
            break;
        case '"':
            out.append(QStringLiteral("&quot;"));
            break;
        default:
            out.append(ch);
            break;
        }
    }
    return out;
}

QString spanColor(QStringView escapedText, QLatin1StringView color, bool italic = false) {
    if (italic) {
        return QStringLiteral("<span style=\"color:%1;font-style:italic;\">%2</span>")
            .arg(color, escapedText);
    }
    return QStringLiteral("<span style=\"color:%1;\">%2</span>").arg(color, escapedText);
}

const QSet<QString> &keywordsForLang(const QString &lang) {
    static const QSet<QString> cppKeywords = {
        QStringLiteral("alignas"),      QStringLiteral("alignof"),     QStringLiteral("auto"),
        QStringLiteral("break"),        QStringLiteral("case"),        QStringLiteral("catch"),
        QStringLiteral("class"),        QStringLiteral("co_await"),    QStringLiteral("co_return"),
        QStringLiteral("co_yield"),     QStringLiteral("concept"),     QStringLiteral("const"),
        QStringLiteral("consteval"),    QStringLiteral("constexpr"),   QStringLiteral("constinit"),
        QStringLiteral("continue"),     QStringLiteral("default"),     QStringLiteral("delete"),
        QStringLiteral("do"),           QStringLiteral("else"),        QStringLiteral("enum"),
        QStringLiteral("explicit"),     QStringLiteral("export"),      QStringLiteral("extern"),
        QStringLiteral("false"),        QStringLiteral("final"),       QStringLiteral("for"),
        QStringLiteral("friend"),       QStringLiteral("goto"),        QStringLiteral("if"),
        QStringLiteral("inline"),       QStringLiteral("mutable"),     QStringLiteral("namespace"),
        QStringLiteral("new"),          QStringLiteral("noexcept"),    QStringLiteral("nullptr"),
        QStringLiteral("operator"),     QStringLiteral("override"),    QStringLiteral("private"),
        QStringLiteral("protected"),    QStringLiteral("public"),      QStringLiteral("requires"),
        QStringLiteral("return"),       QStringLiteral("sizeof"),      QStringLiteral("static"),
        QStringLiteral("static_assert"),QStringLiteral("static_cast"), QStringLiteral("struct"),
        QStringLiteral("switch"),       QStringLiteral("template"),    QStringLiteral("this"),
        QStringLiteral("throw"),        QStringLiteral("true"),        QStringLiteral("try"),
        QStringLiteral("typedef"),      QStringLiteral("typename"),    QStringLiteral("union"),
        QStringLiteral("using"),        QStringLiteral("virtual"),     QStringLiteral("volatile"),
        QStringLiteral("while")};

    static const QSet<QString> pyKeywords = {
        QStringLiteral("False"),   QStringLiteral("None"),     QStringLiteral("True"),
        QStringLiteral("and"),     QStringLiteral("as"),       QStringLiteral("assert"),
        QStringLiteral("async"),   QStringLiteral("await"),    QStringLiteral("break"),
        QStringLiteral("class"),   QStringLiteral("continue"), QStringLiteral("def"),
        QStringLiteral("del"),     QStringLiteral("elif"),     QStringLiteral("else"),
        QStringLiteral("except"),  QStringLiteral("finally"),  QStringLiteral("for"),
        QStringLiteral("from"),    QStringLiteral("global"),   QStringLiteral("if"),
        QStringLiteral("import"),  QStringLiteral("in"),       QStringLiteral("is"),
        QStringLiteral("lambda"),  QStringLiteral("match"),    QStringLiteral("nonlocal"),
        QStringLiteral("not"),     QStringLiteral("or"),       QStringLiteral("pass"),
        QStringLiteral("raise"),   QStringLiteral("return"),   QStringLiteral("try"),
        QStringLiteral("while"),   QStringLiteral("with"),     QStringLiteral("yield")};

    static const QSet<QString> jsKeywords = {
        QStringLiteral("as"),       QStringLiteral("async"),     QStringLiteral("await"),
        QStringLiteral("break"),    QStringLiteral("case"),      QStringLiteral("catch"),
        QStringLiteral("class"),    QStringLiteral("const"),     QStringLiteral("continue"),
        QStringLiteral("default"),  QStringLiteral("delete"),    QStringLiteral("do"),
        QStringLiteral("else"),     QStringLiteral("enum"),      QStringLiteral("export"),
        QStringLiteral("extends"),  QStringLiteral("false"),     QStringLiteral("finally"),
        QStringLiteral("for"),      QStringLiteral("from"),      QStringLiteral("function"),
        QStringLiteral("if"),       QStringLiteral("implements"),QStringLiteral("import"),
        QStringLiteral("in"),       QStringLiteral("instanceof"),QStringLiteral("interface"),
        QStringLiteral("let"),      QStringLiteral("new"),       QStringLiteral("null"),
        QStringLiteral("of"),       QStringLiteral("property"),  QStringLiteral("readonly"),
        QStringLiteral("return"),   QStringLiteral("signal"),    QStringLiteral("static"),
        QStringLiteral("super"),    QStringLiteral("switch"),    QStringLiteral("this"),
        QStringLiteral("throw"),    QStringLiteral("true"),      QStringLiteral("try"),
        QStringLiteral("type"),     QStringLiteral("typeof"),    QStringLiteral("undefined"),
        QStringLiteral("var"),      QStringLiteral("void"),      QStringLiteral("while"),
        QStringLiteral("yield")};

    static const QSet<QString> genericKeywords = {
        QStringLiteral("SELECT"), QStringLiteral("FROM"),     QStringLiteral("WHERE"),
        QStringLiteral("INSERT"), QStringLiteral("UPDATE"),   QStringLiteral("DELETE"),
        QStringLiteral("CREATE"), QStringLiteral("TABLE"),    QStringLiteral("JOIN"),
        QStringLiteral("ORDER"),  QStringLiteral("GROUP"),    QStringLiteral("BY"),
        QStringLiteral("LIMIT"),  QStringLiteral("AND"),      QStringLiteral("OR"),
        QStringLiteral("NOT"),    QStringLiteral("NULL"),     QStringLiteral("fn"),
        QStringLiteral("pub"),    QStringLiteral("mut"),      QStringLiteral("impl"),
        QStringLiteral("trait"),  QStringLiteral("match"),    QStringLiteral("func"),
        QStringLiteral("package"),QStringLiteral("defer"),    QStringLiteral("go"),
        QStringLiteral("chan"),   QStringLiteral("val"),      QStringLiteral("fun"),
        QStringLiteral("object"), QStringLiteral("when"),     QStringLiteral("if"),
        QStringLiteral("else"),   QStringLiteral("for"),      QStringLiteral("while"),
        QStringLiteral("return"), QStringLiteral("import"),   QStringLiteral("export"),
        QStringLiteral("class"),  QStringLiteral("struct"),   QStringLiteral("const"),
        QStringLiteral("let"),    QStringLiteral("var"),      QStringLiteral("true"),
        QStringLiteral("false"),  QStringLiteral("null"),     QStringLiteral("fi"),
        QStringLiteral("then"),   QStringLiteral("do"),       QStringLiteral("done"),
        QStringLiteral("echo"),   QStringLiteral("local"),    QStringLiteral("function"),
        QStringLiteral("set"),    QStringLiteral("endif"),    QStringLiteral("endforeach")};

    if (lang == QLatin1StringView("cpp") || lang == QLatin1StringView("c++") ||
        lang == QLatin1StringView("c") || lang == QLatin1StringView("h") ||
        lang == QLatin1StringView("hpp") || lang == QLatin1StringView("cxx")) {
        return cppKeywords;
    }
    if (lang == QLatin1StringView("py") || lang == QLatin1StringView("python")) {
        return pyKeywords;
    }
    if (lang == QLatin1StringView("js") || lang == QLatin1StringView("javascript") ||
        lang == QLatin1StringView("ts") || lang == QLatin1StringView("typescript") ||
        lang == QLatin1StringView("qml") || lang == QLatin1StringView("jsx") ||
        lang == QLatin1StringView("tsx")) {
        return jsKeywords;
    }
    return genericKeywords;
}

const QSet<QString> &builtinTypes() {
    static const QSet<QString> types = {
        QStringLiteral("void"),       QStringLiteral("bool"),       QStringLiteral("char"),
        QStringLiteral("short"),      QStringLiteral("int"),        QStringLiteral("long"),
        QStringLiteral("float"),      QStringLiteral("double"),     QStringLiteral("unsigned"),
        QStringLiteral("signed"),     QStringLiteral("size_t"),     QStringLiteral("int8_t"),
        QStringLiteral("int16_t"),    QStringLiteral("int32_t"),    QStringLiteral("int64_t"),
        QStringLiteral("uint8_t"),    QStringLiteral("uint16_t"),   QStringLiteral("uint32_t"),
        QStringLiteral("uint64_t"),   QStringLiteral("qint64"),     QStringLiteral("qsizetype"),
        QStringLiteral("std"),        QStringLiteral("string"),     QStringLiteral("vector"),
        QStringLiteral("map"),        QStringLiteral("optional"),   QStringLiteral("unique_ptr"),
        QStringLiteral("shared_ptr"), QStringLiteral("QString"),    QStringLiteral("QObject"),
        QStringLiteral("QVariant"),   QStringLiteral("QVariantList"),QStringLiteral("QVariantMap"),
        QStringLiteral("QVector"),    QStringLiteral("QList"),      QStringLiteral("QByteArray"),
        QStringLiteral("QJsonObject"),QStringLiteral("str"),        QStringLiteral("dict"),
        QStringLiteral("list"),       QStringLiteral("tuple"),      QStringLiteral("set"),
        QStringLiteral("bytes"),      QStringLiteral("number"),     QStringLiteral("boolean"),
        QStringLiteral("any"),        QStringLiteral("unknown"),    QStringLiteral("Promise"),
        QStringLiteral("Item"),       QStringLiteral("Rectangle"),  QStringLiteral("Text"),
        QStringLiteral("Column"),     QStringLiteral("Row"),        QStringLiteral("ListView"),
        QStringLiteral("Button"),     QStringLiteral("TextArea"),   QStringLiteral("i32"),
        QStringLiteral("i64"),        QStringLiteral("u32"),        QStringLiteral("u64"),
        QStringLiteral("f64"),        QStringLiteral("usize"),      QStringLiteral("String"),
        QStringLiteral("Vec"),        QStringLiteral("Option"),     QStringLiteral("Result")};
    return types;
}

bool usesHashComment(const QString &lang) {
    return lang == QLatin1StringView("py") || lang == QLatin1StringView("python") ||
           lang == QLatin1StringView("sh") || lang == QLatin1StringView("bash") ||
           lang == QLatin1StringView("zsh") || lang == QLatin1StringView("shell") ||
           lang == QLatin1StringView("yaml") || lang == QLatin1StringView("yml") ||
           lang == QLatin1StringView("toml") || lang == QLatin1StringView("cmake") ||
           lang == QLatin1StringView("rb") || lang == QLatin1StringView("ruby") ||
           lang == QLatin1StringView("ini") || lang == QLatin1StringView("conf") ||
           lang == QLatin1StringView("dockerfile");
}

bool usesSqlComment(const QString &lang) {
    return lang == QLatin1StringView("sql") || lang == QLatin1StringView("lua") ||
           lang == QLatin1StringView("haskell");
}

bool usesCppPreproc(const QString &lang) {
    return lang == QLatin1StringView("cpp") || lang == QLatin1StringView("c++") ||
           lang == QLatin1StringView("c") || lang == QLatin1StringView("h") ||
           lang == QLatin1StringView("hpp") || lang == QLatin1StringView("cxx");
}

bool isIdentStart(QChar c) {
    return c.isLetter() || c == QLatin1Char('_');
}

bool isIdentChar(QChar c) {
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

bool isHorizontalRule(const QString &trimmed) {
    if (trimmed.size() < 3) {
        return false;
    }
    const QChar marker = trimmed[0];
    if (marker != QLatin1Char('-') && marker != QLatin1Char('*') && marker != QLatin1Char('_')) {
        return false;
    }
    int count = 0;
    for (const QChar c : trimmed) {
        if (c == marker) {
            ++count;
        } else if (!c.isSpace()) {
            return false;
        }
    }
    return count >= 3;
}

bool isUnorderedListItem(const QString &line, QString &contentOut) {
    const QString trimmed = line.trimmed();
    if (trimmed.size() >= 2 &&
        (trimmed[0] == QLatin1Char('-') || trimmed[0] == QLatin1Char('*') || trimmed[0] == QLatin1Char('+')) &&
        trimmed[1] == QLatin1Char(' ')) {
        contentOut = trimmed.mid(2).trimmed();
        return true;
    }
    return false;
}

bool isOrderedListItem(const QString &line, QString &markerOut, QString &contentOut) {
    static const QRegularExpression re(QStringLiteral(R"(^\s*(\d+)[.)]\s+(.*)$)"));
    const auto m = re.match(line);
    if (m.hasMatch()) {
        markerOut = m.captured(1) + QLatin1Char('.');
        contentOut = m.captured(2).trimmed();
        return true;
    }
    return false;
}

QString formatPlainSegment(const QString &segment) {
    QString html = escapeHtml(segment);

    // Links: [label](url) - allow safe http/https/mailto schemes only
    static const QRegularExpression linkRe(
        QStringLiteral(R"(\[([^\]]+)\]\(((?:https?|mailto):[^\s)]+)\))"));
    html.replace(linkRe,
                 QStringLiteral(R"(<a href="\2" style="color:#89b4fa;text-decoration:none;">\1</a>)"));

    // Bold + Italic: ***text***
    static const QRegularExpression boldItalicRe(QStringLiteral(R"(\*\*\*([^\*]+?)\*\*\*)"));
    html.replace(boldItalicRe, QStringLiteral("<b><i>\\1</i></b>"));

    // Bold: **text**
    static const QRegularExpression boldRe(QStringLiteral(R"(\*\*([^\*]+?)\*\*)"));
    html.replace(boldRe, QStringLiteral("<b>\\1</b>"));

    // Bold: __text__ (word boundary aware)
    static const QRegularExpression boldUnderRe(QStringLiteral(R"((?<!\w)__([^_]+?)__(?!\w))"));
    html.replace(boldUnderRe, QStringLiteral("<b>\\1</b>"));

    // Italic: *text*
    static const QRegularExpression italicRe(QStringLiteral(R"((?<!\*)\*([^\*\n]+?)\*(?!\*))"));
    html.replace(italicRe, QStringLiteral("<i>\\1</i>"));

    // Strikethrough: ~~text~~
    static const QRegularExpression strikeRe(QStringLiteral(R"(~~([^~]+?)~~)"));
    html.replace(strikeRe, QStringLiteral("<s>\\1</s>"));

    return html;
}

} // namespace

QString MarkdownParser::formatInlineHtml(const QString &text) {
    QString result;
    result.reserve(text.size() + 32);

    qsizetype i = 0;
    const qsizetype n = text.size();
    qsizetype plainStart = 0;

    while (i < n) {
        if (text[i] == QLatin1Char('`')) {
            const qsizetype closeIdx = text.indexOf(QLatin1Char('`'), i + 1);
            if (closeIdx != -1) {
                if (i > plainStart) {
                    result.append(formatPlainSegment(text.mid(plainStart, i - plainStart)));
                }
                const QString codeSnippet = escapeHtml(QStringView(text).mid(i + 1, closeIdx - i - 1));
                // Wrap inline code with Unicode LRI (U+2066) and PDI (U+2069) isolates so
                // code snippets stay strictly LTR even inside RTL Persian paragraphs.
                result.append(QChar(0x2066));
                result.append(QStringLiteral(
                    "<span dir=\"ltr\" style=\"font-family:'JetBrains Mono',monospace;"
                    "background-color:#313244;color:#f5c2e7;font-size:13px;\">&nbsp;%1&nbsp;</span>")
                                  .arg(codeSnippet));
                result.append(QChar(0x2069));

                i = closeIdx + 1;
                plainStart = i;
                continue;
            }
        }
        ++i;
    }

    if (plainStart < n) {
        result.append(formatPlainSegment(text.mid(plainStart)));
    }

    return result;
}

QString MarkdownParser::highlightCode(const QString &code, const QString &language) {
    const QString lang = language.trimmed().toLower();

    // Cache highlighted HTML so completed code blocks are never re-highlighted during streaming
    static QMutex s_cacheMutex;
    static QHash<QString, QString> s_highlightCache;
    const QString cacheKey = lang + QLatin1Char('\x1f') + code;
    {
        QMutexLocker lock(&s_cacheMutex);
        const auto it = s_highlightCache.constFind(cacheKey);
        if (it != s_highlightCache.constEnd()) {
            return it.value();
        }
    }

    const auto &keywords = keywordsForLang(lang);
    const auto &types = builtinTypes();
    const bool hashComments = usesHashComment(lang);
    const bool sqlComments = usesSqlComment(lang);
    const bool cppPreproc = usesCppPreproc(lang);
    const bool isJson = (lang == QLatin1StringView("json"));

    QString out;
    out.reserve(code.size() * 2 + 64);

    const qsizetype n = code.size();
    qsizetype i = 0;

    while (i < n) {
        const QChar c = code[i];

        // Block comment /* ... */
        if (!hashComments && !isJson && c == QLatin1Char('/') && i + 1 < n && code[i + 1] == QLatin1Char('*')) {
            qsizetype end = code.indexOf(QStringLiteral("*/"), i + 2);
            end = (end == -1) ? n : end + 2;
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorComment, true));
            i = end;
            continue;
        }

        // Line comment //
        if (!hashComments && !isJson && c == QLatin1Char('/') && i + 1 < n && code[i + 1] == QLatin1Char('/')) {
            qsizetype end = code.indexOf(QLatin1Char('\n'), i);
            end = (end == -1) ? n : end;
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorComment, true));
            i = end;
            continue;
        }

        // SQL -- line comment
        if (sqlComments && c == QLatin1Char('-') && i + 1 < n && code[i + 1] == QLatin1Char('-')) {
            qsizetype end = code.indexOf(QLatin1Char('\n'), i);
            end = (end == -1) ? n : end;
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorComment, true));
            i = end;
            continue;
        }

        // Hash comment (#) or C/C++ preprocessor (#include, #define, etc.)
        if (c == QLatin1Char('#')) {
            qsizetype end = code.indexOf(QLatin1Char('\n'), i);
            end = (end == -1) ? n : end;
            if (hashComments) {
                out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorComment, true));
                i = end;
                continue;
            }
            if (cppPreproc) {
                // Highlight the directive word (#include, #define, ...)
                qsizetype wordEnd = i + 1;
                while (wordEnd < end && code[wordEnd].isSpace()) {
                    ++wordEnd;
                }
                while (wordEnd < end && isIdentChar(code[wordEnd])) {
                    ++wordEnd;
                }
                out.append(spanColor(escapeHtml(QStringView(code).mid(i, wordEnd - i)), kColorPreproc));
                i = wordEnd;
                continue;
            }
        }

        // Decorators / attributes (@decorator)
        if (c == QLatin1Char('@') && i + 1 < n && isIdentStart(code[i + 1])) {
            qsizetype end = i + 2;
            while (end < n && (isIdentChar(code[end]) || code[end] == QLatin1Char('.'))) {
                ++end;
            }
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorPreproc));
            i = end;
            continue;
        }

        // Triple-quoted strings (Python)
        if ((c == QLatin1Char('"') || c == QLatin1Char('\'')) && i + 2 < n &&
            code[i + 1] == c && code[i + 2] == c) {
            const QString delim(3, c);
            qsizetype end = code.indexOf(delim, i + 3);
            end = (end == -1) ? n : end + 3;
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorString));
            i = end;
            continue;
        }

        // Single/double/backtick strings
        if (c == QLatin1Char('"') || c == QLatin1Char('\'') || c == QLatin1Char('`')) {
            qsizetype end = i + 1;
            while (end < n) {
                if (code[end] == QLatin1Char('\\') && end + 1 < n) {
                    end += 2;
                    continue;
                }
                if (code[end] == c) {
                    ++end;
                    break;
                }
                if (code[end] == QLatin1Char('\n') && c != QLatin1Char('`')) {
                    break;
                }
                ++end;
            }
            // In JSON, highlight object keys differently from string values
            QLatin1StringView strColor = kColorString;
            if (isJson && c == QLatin1Char('"')) {
                qsizetype look = end;
                while (look < n && (code[look] == QLatin1Char(' ') || code[look] == QLatin1Char('\t'))) {
                    ++look;
                }
                if (look < n && code[look] == QLatin1Char(':')) {
                    strColor = kColorFunction;
                }
            }
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), strColor));
            i = end;
            continue;
        }

        // Numbers (hex, float, int)
        if (c.isDigit() && (i == 0 || !isIdentChar(code[i - 1]))) {
            qsizetype end = i + 1;
            if (c == QLatin1Char('0') && end < n &&
                (code[end] == QLatin1Char('x') || code[end] == QLatin1Char('X') ||
                 code[end] == QLatin1Char('b') || code[end] == QLatin1Char('B'))) {
                ++end;
                while (end < n && (code[end].isLetterOrNumber() || code[end] == QLatin1Char('_'))) {
                    ++end;
                }
            } else {
                bool seenDot = false;
                while (end < n) {
                    if (code[end].isDigit() || code[end] == QLatin1Char('_')) {
                        ++end;
                    } else if (code[end] == QLatin1Char('.') && !seenDot && end + 1 < n && code[end + 1].isDigit()) {
                        seenDot = true;
                        ++end;
                    } else {
                        break;
                    }
                }
                if (end < n && (code[end] == QLatin1Char('f') || code[end] == QLatin1Char('u') ||
                                code[end] == QLatin1Char('U') || code[end] == QLatin1Char('L'))) {
                    ++end;
                }
            }
            out.append(spanColor(escapeHtml(QStringView(code).mid(i, end - i)), kColorNumber));
            i = end;
            continue;
        }

        // Identifiers, keywords, types, functions
        if (isIdentStart(c)) {
            qsizetype end = i + 1;
            while (end < n && isIdentChar(code[end])) {
                ++end;
            }
            const QString word = code.mid(i, end - i);
            const QString escaped = escapeHtml(word);
            if (keywords.contains(word) || (sqlComments && keywords.contains(word.toUpper()))) {
                out.append(spanColor(escaped, kColorKeyword));
            } else if (types.contains(word)) {
                out.append(spanColor(escaped, kColorType));
            } else if (end < n && code[end] == QLatin1Char('(')) {
                out.append(spanColor(escaped, kColorFunction));
            } else {
                out.append(escaped);
            }
            i = end;
            continue;
        }

        // Plain character
        out.append(escapeHtml(QStringView(code).mid(i, 1)));
        ++i;
    }

    const QString result =
        QStringLiteral(
            "<pre style=\"margin:0;white-space:pre;font-family:'JetBrains Mono',monospace;"
            "color:#cdd6f4;\">%1</pre>")
            .arg(out);

    {
        QMutexLocker lock(&s_cacheMutex);
        if (s_highlightCache.size() >= 256) {
            s_highlightCache.clear();
        }
        s_highlightCache.insert(cacheKey, result);
    }
    return result;
}

QVariantList MarkdownParser::parseBlocks(const QString &markdown) {
    QVariantList blocks;
    if (markdown.isEmpty()) {
        return blocks;
    }

    // Normalize line endings
    QString normalized = markdown;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    const QStringList lines = normalized.split(QLatin1Char('\n'));
    const qsizetype total = lines.size();
    qsizetype idx = 0;

    auto wrapDirParagraph = [](const QString &inlineHtml, bool rtl) {
        return QStringLiteral("<div dir=\"%1\">%2</div>")
            .arg(rtl ? QStringLiteral("rtl") : QStringLiteral("ltr"), inlineHtml);
    };

    while (idx < total) {
        const QString &line = lines[idx];
        const QString trimmed = line.trimmed();

        // Skip blank lines
        if (trimmed.isEmpty()) {
            ++idx;
            continue;
        }

        // 1. Fenced code block (``` or ~~~)
        if (trimmed.startsWith(QStringLiteral("```")) || trimmed.startsWith(QStringLiteral("~~~"))) {
            const QString fence = trimmed.startsWith(QStringLiteral("```")) ? QStringLiteral("```")
                                                                            : QStringLiteral("~~~");
            const QString lang = trimmed.mid(3).trimmed().section(QLatin1Char(' '), 0, 0);
            ++idx;
            QStringList codeLines;
            while (idx < total) {
                const QString &codeLine = lines[idx];
                if (codeLine.trimmed().startsWith(fence)) {
                    ++idx;
                    break;
                }
                codeLines.append(codeLine);
                ++idx;
            }
            const QString rawCode = codeLines.join(QLatin1Char('\n'));
            QVariantMap block;
            block.insert(QStringLiteral("type"), QStringLiteral("code"));
            block.insert(QStringLiteral("language"), lang.isEmpty() ? QStringLiteral("text") : lang);
            block.insert(QStringLiteral("rawCode"), rawCode);
            block.insert(QStringLiteral("highlightedHtml"), highlightCode(rawCode, lang));
            block.insert(QStringLiteral("isRtl"), false); // Code is ALWAYS strictly LTR
            blocks.append(block);
            continue;
        }

        // 2. Horizontal rule
        if (isHorizontalRule(trimmed)) {
            QVariantMap block;
            block.insert(QStringLiteral("type"), QStringLiteral("hr"));
            block.insert(QStringLiteral("isRtl"), false);
            blocks.append(block);
            ++idx;
            continue;
        }

        // 3. Heading (# .. ####)
        if (trimmed.startsWith(QLatin1Char('#'))) {
            int level = 0;
            while (level < trimmed.size() && level < 6 && trimmed[level] == QLatin1Char('#')) {
                ++level;
            }
            if (level > 0 && level < trimmed.size() && trimmed[level] == QLatin1Char(' ')) {
                const QString headingText = trimmed.mid(level + 1).trimmed();
                const bool rtl = TextDirectionHelper::detectRtl(headingText);
                QVariantMap block;
                block.insert(QStringLiteral("type"), QStringLiteral("heading"));
                block.insert(QStringLiteral("level"), std::min(level, 4));
                block.insert(QStringLiteral("rawText"), headingText);
                block.insert(QStringLiteral("html"), wrapDirParagraph(formatInlineHtml(headingText), rtl));
                block.insert(QStringLiteral("isRtl"), rtl);
                blocks.append(block);
                ++idx;
                continue;
            }
        }

        // 4. Blockquote (> ...)
        if (trimmed.startsWith(QLatin1Char('>'))) {
            QStringList quoteLines;
            while (idx < total && lines[idx].trimmed().startsWith(QLatin1Char('>'))) {
                QString qLine = lines[idx].trimmed().mid(1);
                if (qLine.startsWith(QLatin1Char(' '))) {
                    qLine.remove(0, 1);
                }
                quoteLines.append(qLine);
                ++idx;
            }
            const QString rawQuote = quoteLines.join(QLatin1Char('\n'));
            const bool rtl = TextDirectionHelper::detectRtl(rawQuote);
            QStringList htmlLines;
            for (const QString &ql : quoteLines) {
                htmlLines.append(formatInlineHtml(ql));
            }
            QVariantMap block;
            block.insert(QStringLiteral("type"), QStringLiteral("blockquote"));
            block.insert(QStringLiteral("rawText"), rawQuote);
            block.insert(QStringLiteral("html"), wrapDirParagraph(htmlLines.join(QStringLiteral("<br/>")), rtl));
            block.insert(QStringLiteral("isRtl"), rtl);
            blocks.append(block);
            continue;
        }

        // 5. Unordered or ordered list
        QString itemContent;
        QString itemMarker;
        if (isUnorderedListItem(line, itemContent) || isOrderedListItem(line, itemMarker, itemContent)) {
            QVariantList items;
            bool firstRtl = false;
            bool firstSet = false;
            while (idx < total) {
                QString cText;
                QString marker;
                bool isOrdered = false;
                if (isUnorderedListItem(lines[idx], cText)) {
                    marker = QStringLiteral("•");
                    isOrdered = false;
                } else if (isOrderedListItem(lines[idx], marker, cText)) {
                    isOrdered = true;
                } else {
                    break;
                }
                const bool itemRtl = TextDirectionHelper::detectRtl(cText);
                if (!firstSet) {
                    firstRtl = itemRtl;
                    firstSet = true;
                }
                QVariantMap itemMap;
                itemMap.insert(QStringLiteral("marker"), marker);
                itemMap.insert(QStringLiteral("ordered"), isOrdered);
                itemMap.insert(QStringLiteral("rawText"), cText);
                itemMap.insert(QStringLiteral("html"), wrapDirParagraph(formatInlineHtml(cText), itemRtl));
                itemMap.insert(QStringLiteral("isRtl"), itemRtl);
                items.append(itemMap);
                ++idx;
            }
            QVariantMap block;
            block.insert(QStringLiteral("type"), QStringLiteral("list"));
            block.insert(QStringLiteral("items"), items);
            block.insert(QStringLiteral("isRtl"), firstRtl);
            blocks.append(block);
            continue;
        }

        // 6. Standard paragraph (accumulates consecutive non-special lines)
        // If paragraph switches language direction between lines (e.g., an English line followed
        // by a Persian line without a blank line), split them so each gets proper BiDi direction!
        const bool paraRtl = TextDirectionHelper::detectRtl(trimmed);
        QStringList paraLines;
        while (idx < total) {
            const QString &pLine = lines[idx];
            const QString pTrim = pLine.trimmed();
            if (pTrim.isEmpty()) {
                break;
            }
            if (pTrim.startsWith(QStringLiteral("```")) || pTrim.startsWith(QStringLiteral("~~~")) ||
                pTrim.startsWith(QLatin1Char('>')) || isHorizontalRule(pTrim)) {
                break;
            }
            // Heading check
            if (pTrim.startsWith(QLatin1Char('#'))) {
                int lvl = 0;
                while (lvl < pTrim.size() && lvl < 6 && pTrim[lvl] == QLatin1Char('#')) {
                    ++lvl;
                }
                if (lvl > 0 && lvl < pTrim.size() && pTrim[lvl] == QLatin1Char(' ')) {
                    break;
                }
            }
            QString tmp1, tmp2;
            if (isUnorderedListItem(pLine, tmp1) || isOrderedListItem(pLine, tmp2, tmp1)) {
                break;
            }
            // Split paragraph if line explicitly switches RTL <-> LTR
            if (!paraLines.isEmpty() && TextDirectionHelper::detectRtl(pTrim) != paraRtl) {
                break;
            }
            paraLines.append(pLine);
            ++idx;
        }

        QStringList htmlLines;
        htmlLines.reserve(paraLines.size());
        for (const QString &pl : paraLines) {
            htmlLines.append(formatInlineHtml(pl));
        }
        const QString rawPara = paraLines.join(QLatin1Char('\n'));

        QVariantMap block;
        block.insert(QStringLiteral("type"), QStringLiteral("paragraph"));
        block.insert(QStringLiteral("rawText"), rawPara);
        block.insert(QStringLiteral("html"), wrapDirParagraph(htmlLines.join(QStringLiteral("<br/>")), paraRtl));
        block.insert(QStringLiteral("isRtl"), paraRtl);
        blocks.append(block);
    }

    return blocks;
}

} // namespace atena
