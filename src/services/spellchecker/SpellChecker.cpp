#include "SpellChecker.h"

#include "../apppaths/AppPaths.h"
#include "../logger/Logger.h"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMenu>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QSyntaxHighlighter>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextStream>

#include <algorithm>

#ifdef STORYMAKER_HAVE_HUNSPELL
#include <hunspell.hxx>
#else
// Never instantiated without the engine -- only here so
// std::unique_ptr<Hunspell> has a complete type to destroy.
class Hunspell
{
};
#endif

namespace {

// Same definition of a word as TextStats::countWords(): letters/digits,
// with apostrophes and hyphens allowed inside.
const QRegularExpression &wordPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("[\\p{L}\\p{N}]+(?:['’\\-][\\p{L}\\p{N}]+)*"),
        QRegularExpression::UseUnicodePropertiesOption);
    return pattern;
}

QStringList dictionarySearchDirs()
{
    QStringList dirs = AppPaths::bundledDataDirs(QStringLiteral("dictionaries"));
    dirs.append(AppPaths::userDataDir(QStringLiteral("dictionaries")));
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    dirs << QStringLiteral("/usr/share/hunspell") << QStringLiteral("/usr/share/myspell")
         << QStringLiteral("/usr/share/myspell/dicts") << QStringLiteral("/usr/local/share/hunspell");
#endif
    return dirs;
}

class SpellHighlighter : public QSyntaxHighlighter
{
public:
    explicit SpellHighlighter(QTextDocument *document)
        : QSyntaxHighlighter(document)
    {
        m_format.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
        m_format.setUnderlineColor(Qt::red);
        connect(&SpellChecker::instance(), &SpellChecker::changed, this, &SpellHighlighter::recheck);

        // QSyntaxHighlighter queues a rehighlight of its own when it is
        // attached to a document; doing it here, quietly, first leaves that
        // queued one with nothing to do (see recheck()).
        recheck();
    }

    // rehighlight() wraps its work in an edit block, and closing an edit
    // block makes the document announce contentsChanged -- which QTextEdit
    // relays as textChanged, which every page here treats as "the writer
    // edited this, mark the book unsaved". Re-checking spelling changes no
    // text, so the document is kept quiet while it happens. The underlines
    // still repaint: the layout is told about them directly, not by signal.
    void recheck()
    {
        const QSignalBlocker blocker(document());
        rehighlight();
    }

protected:
    void highlightBlock(const QString &text) override
    {
        SpellChecker &checker = SpellChecker::instance();
        if (!checker.isEnabled())
            return;

        auto it = wordPattern().globalMatch(text);
        while (it.hasNext()) {
            const auto match = it.next();
            if (!checker.isCorrect(match.captured()))
                setFormat(match.capturedStart(), match.capturedLength(), m_format);
        }
    }

private:
    QTextCharFormat m_format;
};

// The word under `cursor` by wordPattern()'s definition (QTextCursor's own
// WordUnderCursor splits "don't" at the apostrophe), selected.
QTextCursor wordCursorAt(QTextCursor cursor)
{
    const QString blockText = cursor.block().text();
    const int positionInBlock = cursor.positionInBlock();

    auto it = wordPattern().globalMatch(blockText);
    while (it.hasNext()) {
        const auto match = it.next();
        if (positionInBlock >= match.capturedStart() && positionInBlock <= match.capturedEnd()) {
            cursor.setPosition(cursor.block().position() + match.capturedStart());
            cursor.setPosition(cursor.block().position() + match.capturedEnd(), QTextCursor::KeepAnchor);
            return cursor;
        }
    }
    return QTextCursor();
}

}

SpellChecker &SpellChecker::instance()
{
    static SpellChecker checker;
    return checker;
}

bool SpellChecker::isAvailable()
{
#ifdef STORYMAKER_HAVE_HUNSPELL
    return true;
#else
    return false;
#endif
}

SpellChecker::SpellChecker()
{
    loadPersonalDictionary();
}

SpellChecker::~SpellChecker() = default;

QVector<SpellChecker::Dictionary> SpellChecker::availableDictionaries() const
{
    QVector<Dictionary> result;
    if (!isAvailable())
        return result;

    QSet<QString> seen;
    for (const QString &dirPath : dictionarySearchDirs()) {
        const QDir dir(dirPath);
        for (const QFileInfo &aff : dir.entryInfoList({QStringLiteral("*.aff")}, QDir::Files, QDir::Name)) {
            const QString code = aff.completeBaseName();
            const QString dicPath = dir.filePath(code + QStringLiteral(".dic"));
            if (seen.contains(code) || !QFileInfo::exists(dicPath))
                continue;
            seen.insert(code);

            const QLocale locale(code);
            Dictionary dictionary;
            dictionary.code = code;
            dictionary.displayName = locale.language() == QLocale::C
                ? code
                : QStringLiteral("%1 (%2)").arg(QLocale::languageToString(locale.language()),
                                                QLocale::territoryToString(locale.territory()));
            dictionary.affPath = aff.absoluteFilePath();
            dictionary.dicPath = dicPath;
            result.append(dictionary);
        }
    }

    std::sort(result.begin(), result.end(), [](const Dictionary &a, const Dictionary &b) {
        return a.displayName.localeAwareCompare(b.displayName) < 0;
    });
    return result;
}

QString SpellChecker::defaultLanguage() const
{
    const QLocale system = QLocale::system();
    const auto dictionaries = availableDictionaries();

    for (const Dictionary &dictionary : dictionaries) {
        if (dictionary.code == system.name())
            return dictionary.code;
    }
    for (const Dictionary &dictionary : dictionaries) {
        if (QLocale(dictionary.code).language() == system.language())
            return dictionary.code;
    }
    return QString();
}

bool SpellChecker::setLanguage(const QString &code)
{
    if (code.isEmpty()) {
        m_hunspell.reset();
        m_language.clear();
        m_cache.clear();
        emit changed();
        return true;
    }

#ifdef STORYMAKER_HAVE_HUNSPELL
    const auto dictionaries = availableDictionaries();
    const auto it = std::find_if(dictionaries.begin(), dictionaries.end(),
                                 [&code](const Dictionary &d) { return d.code == code; });
    if (it == dictionaries.end()) {
        qCWarning(lcApp) << "No spelling dictionary found for" << code;
        return false;
    }

    m_hunspell = std::make_unique<Hunspell>(QFile::encodeName(it->affPath).constData(),
                                            QFile::encodeName(it->dicPath).constData());
    m_encodingName = QByteArray(m_hunspell->get_dict_encoding().c_str());
    m_language = code;
    m_cache.clear();
    emit changed();
    return true;
#else
    return false;
#endif
}

QByteArray SpellChecker::encode(const QString &word) const
{
    QStringEncoder encoder(m_encodingName.constData());
    if (!encoder.isValid())
        return m_encodingName.toUpper().startsWith("ISO8859-1") ? word.toLatin1() : word.toUtf8();
    return encoder.encode(word);
}

QString SpellChecker::decode(const char *bytes) const
{
    QStringDecoder decoder(m_encodingName.constData());
    if (!decoder.isValid())
        return m_encodingName.toUpper().startsWith("ISO8859-1") ? QString::fromLatin1(bytes) : QString::fromUtf8(bytes);
    return decoder.decode(QByteArrayView(bytes));
}

bool SpellChecker::isCorrect(const QString &word)
{
    if (!m_hunspell)
        return true;

    const auto cached = m_cache.constFind(word);
    if (cached != m_cache.constEnd())
        return cached.value();

    bool correct = true;
#ifdef STORYMAKER_HAVE_HUNSPELL
    static const QRegularExpression hasDigit(QStringLiteral("\\p{N}"),
                                             QRegularExpression::UseUnicodePropertiesOption);
    if (m_personalWords.contains(word) || m_ignoredWords.contains(word) || word.contains(hasDigit)) {
        correct = true;
    } else {
        // Dictionaries are written with the plain ASCII apostrophe.
        QString normalized = word;
        normalized.replace(QChar(0x2019), QLatin1Char('\''));
        correct = m_hunspell->spell(encode(normalized).toStdString());
    }
#endif
    m_cache.insert(word, correct);
    return correct;
}

QStringList SpellChecker::suggestions(const QString &word)
{
    QStringList result;
#ifdef STORYMAKER_HAVE_HUNSPELL
    if (!m_hunspell)
        return result;
    for (const std::string &suggestion : m_hunspell->suggest(encode(word).toStdString()))
        result.append(decode(suggestion.c_str()));
#else
    Q_UNUSED(word)
#endif
    return result;
}

QString SpellChecker::personalDictionaryPath()
{
    return AppPaths::userDataDir(QStringLiteral("dictionaries")) + QStringLiteral("/personal.txt");
}

void SpellChecker::loadPersonalDictionary()
{
    QFile file(personalDictionaryPath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    QTextStream stream(&file);
    while (!stream.atEnd()) {
        const QString word = stream.readLine().trimmed();
        if (!word.isEmpty())
            m_personalWords.insert(word);
    }
}

void SpellChecker::addToPersonalDictionary(const QString &word)
{
    if (word.isEmpty() || m_personalWords.contains(word))
        return;
    m_personalWords.insert(word);

    QFile file(personalDictionaryPath());
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(&file);
        stream << word << '\n';
    } else {
        qCWarning(lcApp) << "Could not write personal dictionary:" << file.fileName();
    }

    m_cache.remove(word);
    emit changed();
}

void SpellChecker::ignoreWord(const QString &word)
{
    m_ignoredWords.insert(word);
    m_cache.remove(word);
    emit changed();
}

void installSpellCheck(QTextEdit *editor)
{
    new SpellHighlighter(editor->document());

    editor->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(editor, &QTextEdit::customContextMenuRequested, editor, [editor](const QPoint &pos) {
        QMenu *menu = editor->createStandardContextMenu(pos);
        menu->setAttribute(Qt::WA_DeleteOnClose);

        SpellChecker &checker = SpellChecker::instance();
        QTextCursor wordCursor = wordCursorAt(editor->cursorForPosition(pos));
        const QString word = wordCursor.selectedText();

        if (checker.isEnabled() && !editor->isReadOnly() && !word.isEmpty() && !checker.isCorrect(word)) {
            QAction *first = menu->actions().value(0);
            QList<QAction *> spellingActions;

            const QStringList suggestions = checker.suggestions(word).mid(0, 7);
            for (const QString &suggestion : suggestions) {
                auto *action = new QAction(suggestion, menu);
                QFont font = action->font();
                font.setBold(true);
                action->setFont(font);
                QObject::connect(action, &QAction::triggered, editor, [wordCursor, suggestion]() mutable {
                    wordCursor.insertText(suggestion);
                });
                spellingActions.append(action);
            }
            if (suggestions.isEmpty()) {
                auto *none = new QAction(SpellChecker::tr("No Suggestions"), menu);
                none->setEnabled(false);
                spellingActions.append(none);
            }

            auto *addAction = new QAction(SpellChecker::tr("Add \"%1\" to Dictionary").arg(word), menu);
            QObject::connect(addAction, &QAction::triggered, editor,
                             [word] { SpellChecker::instance().addToPersonalDictionary(word); });
            spellingActions.append(addAction);

            auto *ignoreAction = new QAction(SpellChecker::tr("Ignore"), menu);
            QObject::connect(ignoreAction, &QAction::triggered, editor,
                             [word] { SpellChecker::instance().ignoreWord(word); });
            spellingActions.append(ignoreAction);

            auto *separator = new QAction(menu);
            separator->setSeparator(true);
            spellingActions.append(separator);

            menu->insertActions(first, spellingActions);
        }

        menu->popup(editor->viewport()->mapToGlobal(pos));
    });
}
