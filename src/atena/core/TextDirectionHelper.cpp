#include "TextDirectionHelper.h"

#include <QChar>

namespace atena {

namespace {

bool isStrongRtlChar(char32_t cp) {
    // Arabic, Persian, Urdu, Syriac, Thaana, Hebrew, Presentation Forms
    if ((cp >= 0x0590 && cp <= 0x05FF) || // Hebrew
        (cp >= 0x0600 && cp <= 0x06FF) || // Arabic & Persian
        (cp >= 0x0750 && cp <= 0x077F) || // Arabic Supplement
        (cp >= 0x08A0 && cp <= 0x08FF) || // Arabic Extended-A
        (cp >= 0x0870 && cp <= 0x089F) || // Arabic Extended-B
        (cp >= 0xFB50 && cp <= 0xFDFF) || // Arabic Presentation Forms-A
        (cp >= 0xFE70 && cp <= 0xFEFF)) { // Arabic Presentation Forms-B
        return true;
    }
    const auto dir = QChar::direction(cp);
    return dir == QChar::DirR || dir == QChar::DirAL || dir == QChar::DirRLE || dir == QChar::DirRLO;
}

bool isStrongLtrChar(char32_t cp) {
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z')) {
        return true;
    }
    const auto dir = QChar::direction(cp);
    return dir == QChar::DirL || dir == QChar::DirLRE || dir == QChar::DirLRO;
}

} // namespace

TextDirectionHelper::TextDirectionHelper(QObject *parent)
    : QObject(parent) {}

bool TextDirectionHelper::detectRtl(const QString &text) {
    if (text.isEmpty()) {
        return false;
    }

    // Iterate over Unicode scalar values, skipping whitespace, digits,
    // punctuation, symbols, and markdown syntax markers to find the first
    // strong directional character.
    const auto ucs4 = text.toUcs4();
    for (const char32_t cp : ucs4) {
        if (isStrongRtlChar(cp)) {
            return true;
        }
        if (isStrongLtrChar(cp)) {
            return false;
        }
    }
    return false;
}

bool TextDirectionHelper::hasRtlCharacters(const QString &text) {
    const auto ucs4 = text.toUcs4();
    for (const char32_t cp : ucs4) {
        if (isStrongRtlChar(cp)) {
            return true;
        }
    }
    return false;
}

bool TextDirectionHelper::isRtl(const QString &text) const {
    return detectRtl(text);
}

int TextDirectionHelper::layoutDirection(const QString &text) const {
    return detectRtl(text) ? Qt::RightToLeft : Qt::LeftToRight;
}

int TextDirectionHelper::textAlignment(const QString &text) const {
    return detectRtl(text) ? Qt::AlignRight : Qt::AlignLeft;
}

bool TextDirectionHelper::containsRtl(const QString &text) const {
    return hasRtlCharacters(text);
}

} // namespace atena
