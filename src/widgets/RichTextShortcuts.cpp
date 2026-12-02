#include "RichTextShortcuts.h"

#include "../services/spellchecker/SpellChecker.h"

#include <QFont>
#include <QKeySequence>
#include <QShortcut>
#include <QString>
#include <QTextCharFormat>
#include <QTextEdit>

namespace {

void toggleBold(QTextEdit *editor)
{
    QTextCharFormat format;
    format.setFontWeight(editor->fontWeight() > QFont::Normal ? QFont::Normal : QFont::Bold);
    editor->mergeCurrentCharFormat(format);
}

void toggleItalic(QTextEdit *editor)
{
    QTextCharFormat format;
    format.setFontItalic(!editor->fontItalic());
    editor->mergeCurrentCharFormat(format);
}

void toggleUnderline(QTextEdit *editor)
{
    QTextCharFormat format;
    format.setFontUnderline(!editor->fontUnderline());
    editor->mergeCurrentCharFormat(format);
}

}

void installRichTextShortcuts(QTextEdit *editor)
{
    auto addShortcut = [editor](const QKeySequence &keys, auto slot) {
        auto *shortcut = new QShortcut(keys, editor);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        QObject::connect(shortcut, &QShortcut::activated, editor, slot);
    };

    addShortcut(QKeySequence::Bold, [editor] { toggleBold(editor); });
    addShortcut(QKeySequence::Italic, [editor] { toggleItalic(editor); });
    addShortcut(QKeySequence::Underline, [editor] { toggleUnderline(editor); });

    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_L), [editor] { editor->setAlignment(Qt::AlignLeft); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_E), [editor] { editor->setAlignment(Qt::AlignCenter); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_R), [editor] { editor->setAlignment(Qt::AlignRight); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_J), [editor] { editor->setAlignment(Qt::AlignJustify); });

    // Every rich-text field goes through this function, which makes it the
    // one place that gives all of them spell checking too.
    installSpellCheck(editor);
}

QString escapeMarkdownAngleBracketHazard(const QString &markdown)
{
    QString out;
    out.reserve(markdown.size());
    for (int i = 0; i < markdown.size(); ++i) {
        const QChar c = markdown.at(i);
        if (c == QLatin1Char('\\') && i + 1 < markdown.size()) {
            // Already-escaped character (e.g. the leading '<' of a "<<" run,
            // which QTextMarkdownWriter does escape) -- copy both untouched.
            out += c;
            out += markdown.at(++i);
            continue;
        }
        if (c == QLatin1Char('<')) {
            out += QStringLiteral("\\<");
            continue;
        }
        out += c;
    }
    return out;
}
