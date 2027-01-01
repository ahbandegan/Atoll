#pragma once

#include <QString>
#include <QVariantList>

namespace atena {

class MarkdownParser {
public:
    // Parses Markdown into structured blocks ready for native QML rendering
    // with per-paragraph BiDi detection and strictly LTR syntax-highlighted code cards.
    static QVariantList parseBlocks(const QString &markdown);

    // Syntax-highlights source code into Catppuccin Mocha colored HTML.
    static QString highlightCode(const QString &code, const QString &language);

    // Formats inline markdown (bold, italic, inline code, links, strikethrough) to RichText HTML.
    static QString formatInlineHtml(const QString &text);
};

} // namespace atena
