#include "TextStats.h"

#include <QRegularExpression>

namespace TextStats {

QString plainTextFromMarkdown(const QString &markdown)
{
    static const QRegularExpression horizontalRule(
        QStringLiteral("^[ \\t]*([-*_])([ \\t]*\\1){2,}[ \\t]*$"), QRegularExpression::MultilineOption);
    static const QRegularExpression blockPrefix(
        QStringLiteral("^[ \\t]*(?:#{1,6}[ \\t]+|(?:>[ \\t]?)+|[-*+][ \\t]+|\\d+[.)][ \\t]+)"),
        QRegularExpression::MultilineOption);
    static const QRegularExpression linkOrImage(QStringLiteral("!?\\[([^\\]]*)\\]\\([^)]*\\)"));
    static const QRegularExpression emphasis(QStringLiteral("(?<!\\\\)(?:\\*+|~~|`+)"));
    // An underscore is markup only at a word edge -- "snake_case" keeps its own.
    static const QRegularExpression underscoreEmphasis(QStringLiteral("(?<![\\\\\\w])_+|_+(?!\\w)"));
    static const QRegularExpression escape(QStringLiteral("\\\\([\\\\`*_{}\\[\\]()#+\\-.!<>~|])"));

    QString text = markdown;
    text.remove(horizontalRule);
    text.remove(blockPrefix);
    text.replace(linkOrImage, QStringLiteral("\\1"));
    text.remove(emphasis);
    text.remove(underscoreEmphasis);
    text.replace(escape, QStringLiteral("\\1"));
    return text;
}

int countWords(const QString &plainText)
{
    static const QRegularExpression word(
        QStringLiteral("[\\p{L}\\p{N}]+(?:['’\\-][\\p{L}\\p{N}]+)*"),
        QRegularExpression::UseUnicodePropertiesOption);

    int count = 0;
    auto it = word.globalMatch(plainText);
    while (it.hasNext()) {
        it.next();
        ++count;
    }
    return count;
}

int countWordsInMarkdown(const QString &markdown)
{
    return countWords(plainTextFromMarkdown(markdown));
}

}
