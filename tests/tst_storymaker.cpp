#include "models/TextStats.h"
#include "models/items/Chapter.h"
#include "models/items/WordCountSample.h"
#include "pages/wordcounter/WordCountStats.h"
#include "services/bookfileservice/BookFileService.h"
#include "services/booksession/BookSession.h"
#include "services/docxexporter/DocxExporter.h"
#include "services/manuscriptimport/ManuscriptImporter.h"
#include "services/spellchecker/SpellChecker.h"
#include "widgets/EditorToolbar.h"
#include "widgets/FindReplaceBar.h"
#include "widgets/RichTextShortcuts.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextEdit>
#include <QToolButton>

class TestStoryMaker : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Sessions, locks and backups go under a throwaway test location,
        // never the real per-user data folder.
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("StoryMakerTests"));
        QCoreApplication::setApplicationName(QStringLiteral("StoryMakerTests"));
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    }

    void cleanupTestCase()
    {
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    }

    // --- TextStats ---------------------------------------------------

    void countsWords_data()
    {
        QTest::addColumn<QString>("markdown");
        QTest::addColumn<int>("words");

        QTest::newRow("empty") << QString() << 0;
        QTest::newRow("plain") << QStringLiteral("The quick brown fox.") << 4;
        QTest::newRow("contraction and hyphen") << QStringLiteral("Don't touch the well-known door") << 5;
        QTest::newRow("curly apostrophe") << QStringLiteral("She couldn’t stay") << 3;
        QTest::newRow("emphasis") << QStringLiteral("A **bold** and *italic* and _underlined_ word") << 7;
        QTest::newRow("heading and list") << QStringLiteral("# Chapter One\n\n- first item\n- second item\n\n1. numbered") << 7;
        QTest::newRow("scene break is not a word") << QStringLiteral("Before\n\n- - -\n\nAfter") << 2;
        QTest::newRow("link keeps its text only") << QStringLiteral("See [the map](http://example.com/a-b-c) now") << 4;
        QTest::newRow("escapes") << QStringLiteral("5 \\* 3 \\< 20") << 3;
        QTest::newRow("spanish") << QStringLiteral("El niño comió rápido.") << 4;
    }

    void countsWords()
    {
        QFETCH(QString, markdown);
        QFETCH(int, words);
        QCOMPARE(TextStats::countWordsInMarkdown(markdown), words);
    }

    // --- WordCountStats ----------------------------------------------

    void wordsOnUsesRealCountsOnlyWhenBothSidesHaveThem()
    {
        const QDate today = QDate::currentDate();
        QVector<WordCountSample> samples = {
            WordCountSample(today.addDays(-2), 1000),                // legacy: characters only
            WordCountSample(today.addDays(-1), 2000, 400),
            WordCountSample(today, 3100, 650),
        };

        QCOMPARE(WordCountStats::wordsOn(samples, today), std::optional<int>(250));
        // Yesterday's delta would span an estimated and a counted total.
        QCOMPARE(WordCountStats::wordsOn(samples, today.addDays(-1)), std::optional<int>());
        QCOMPARE(WordCountStats::charactersOn(samples, today), 1100);
    }

    void wordCountSampleJsonRoundTrip()
    {
        const WordCountSample counted(QDate(2026, 10, 1), 500, 90);
        QCOMPARE(WordCountSample::fromJson(counted.toJson()).totalWords(), 90);

        const WordCountSample legacy(QDate(2026, 10, 1), 500);
        QVERIFY(!legacy.toJson().contains(QStringLiteral("totalWords")));
        QVERIFY(!WordCountSample::fromJson(legacy.toJson()).hasWords());
    }

    // --- ManuscriptImporter --------------------------------------------

    void importsPlainTextSplitOnChapterHeadings()
    {
        const QString text = QStringLiteral(
            "Chapter 1\n\nIt was a dark night.\nThe rain fell.\n\nShe waited.\n\n"
            "Chapter Two: The Storm\n\nMorning came with *stars* in it.\n");
        const auto chapters = ManuscriptImporter::chaptersFromPlainText(text, QStringLiteral("Fallback"));

        QCOMPARE(chapters.size(), 2);
        QCOMPARE(chapters[0].title, QStringLiteral("Chapter 1"));
        // Hard-wrapped lines of one paragraph are joined; paragraphs stay apart.
        QCOMPARE(chapters[0].markdown, QStringLiteral("It was a dark night. The rain fell.\n\nShe waited."));
        QCOMPARE(chapters[1].title, QStringLiteral("Chapter Two: The Storm"));
        // A literal asterisk in prose must not turn into italics.
        QCOMPARE(chapters[1].markdown, QStringLiteral("Morning came with \\*stars\\* in it."));
    }

    void importsPlainTextWithoutHeadingsAsOneChapter()
    {
        const auto chapters = ManuscriptImporter::chaptersFromPlainText(
            QStringLiteral("Line one.\nLine two.\n"), QStringLiteral("My Novel"));
        QCOMPARE(chapters.size(), 1);
        QCOMPARE(chapters[0].title, QStringLiteral("My Novel"));
        QCOMPARE(chapters[0].markdown, QStringLiteral("Line one.\n\nLine two."));
    }

    void importsMarkdownSplitOnTopLevelHeadings()
    {
        const QString markdown = QStringLiteral(
            "Front matter.\n\n# One\n\nFirst **bold** text.\n\n## A section\n\nMore.\n\n# Two\n\nSecond.\n");
        const auto chapters = ManuscriptImporter::chaptersFromMarkdown(markdown, QStringLiteral("Fallback"));

        QCOMPARE(chapters.size(), 3);
        QCOMPARE(chapters[0].title, QStringLiteral("Fallback"));
        QCOMPARE(chapters[1].title, QStringLiteral("One"));
        QVERIFY(chapters[1].markdown.contains(QStringLiteral("**bold**")));
        QVERIFY(chapters[1].markdown.contains(QStringLiteral("## A section")));
        QCOMPARE(chapters[2].markdown, QStringLiteral("Second."));
    }

    // --- DocxExporter -> ManuscriptImporter ------------------------------

    void docxExportThenImportKeepsChaptersAndFormatting()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("out.docx"));

        Book book(QStringLiteral("The Title"), QStringLiteral("An Author"));
        auto first = std::make_unique<Chapter>(1, QStringLiteral("Arrival"));
        first->setContent(QStringLiteral("Plain start with **bold words** and *italic words* & an <angle>.\n\n"
                                         "- - -\n\nAfter the break."));
        auto second = std::make_unique<Chapter>(2, QStringLiteral("Departure"));
        second->setContent(QStringLiteral("The end."));
        book.items().push_back(std::move(first));
        book.items().push_back(std::move(second));

        QString error;
        QVERIFY2(DocxExporter::generate(book, 12345, path, &error), qPrintable(error));
        QVERIFY(QFile::exists(path));

        const auto result = ManuscriptImporter::importFile(path);
        QVERIFY2(result.ok, qPrintable(result.errorMessage));

        // The title page comes back as a leading untitled block; the two
        // chapters follow, split on their Heading 1 titles.
        QVERIFY(result.chapters.size() >= 2);
        const auto &arrival = result.chapters[result.chapters.size() - 2];
        const auto &departure = result.chapters[result.chapters.size() - 1];
        QCOMPARE(arrival.title, QStringLiteral("Arrival"));
        QVERIFY2(arrival.markdown.contains(QStringLiteral("**bold words**")), qPrintable(arrival.markdown));
        QVERIFY2(arrival.markdown.contains(QStringLiteral("*italic words*")), qPrintable(arrival.markdown));
        QVERIFY2(arrival.markdown.contains(QStringLiteral("& an \\<angle>.")), qPrintable(arrival.markdown));
        QVERIFY(arrival.markdown.contains(QStringLiteral("After the break.")));
        QCOMPARE(departure.title, QStringLiteral("Departure"));
        QCOMPARE(departure.markdown, QStringLiteral("The end."));
    }

    // --- BookFileService / BookSession: the data-safety paths -----------

    void saveReplacesTheBookAtomicallyAndLeavesNoTempFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("book.bkf"));
        BookFileService service;
        QVERIFY(service.createBook(path, QStringLiteral("T"), QStringLiteral("A")));

        const auto session = service.openBook(path);
        QVERIFY(session.has_value());
        auto bookSession = BookSession::load(service, *session);
        QVERIFY(bookSession != nullptr);

        auto chapter = std::make_unique<Chapter>(bookSession->allocateItemId(), QStringLiteral("One"));
        chapter->setContent(QStringLiteral("Four words right here."));
        bookSession->book().items().push_back(std::move(chapter));
        bookSession->markDirty();

        QVERIFY(bookSession->save());
        QVERIFY(!bookSession->isDirty());
        QVERIFY(QFile::exists(path));
        QVERIFY(!QFile::exists(path + QStringLiteral(".tmp")));
        bookSession->close();

        // Reopen: the chapter and its real word count survived.
        const auto reopened = service.openBook(path);
        QVERIFY(reopened.has_value());
        auto reloaded = BookSession::load(service, *reopened);
        QVERIFY(reloaded != nullptr);
        QCOMPARE(reloaded->book().items().size(), size_t(1));
        QCOMPARE(reloaded->totalWordCount(), 4);
        QCOMPARE(reloaded->book().wordCountHistory().last().totalWords(), 4);
        reloaded->close();
    }

    void saveFailureIsReportedAndKeepsTheSessionDirty()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("shelf"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/book.bkf");

        BookFileService service;
        QVERIFY(service.createBook(path, QStringLiteral("T"), QStringLiteral("A")));
        const auto session = service.openBook(path);
        QVERIFY(session.has_value());
        auto bookSession = BookSession::load(service, *session);
        QVERIFY(bookSession != nullptr);
        bookSession->markDirty();

#ifdef Q_OS_UNIX
        // The folder the book lives in stops being writable while the book
        // is open (a read-only remount, a permissions change, a full disk).
        const QFile::Permissions original = QFile::permissions(folder);
        QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
        auto readBook = [&path] {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QByteArray bookBefore = readBook();
        QVERIFY(!bookBefore.isEmpty());

        const bool saved = bookSession->save();
        const bool stillDirty = bookSession->isDirty();
        const QByteArray bookAfter = readBook();

        QFile::setPermissions(folder, original);
        bookSession->close();

        if (saved)
            QSKIP("This user can write to a read-only folder (running as root?).");
        QVERIFY(stillDirty);
        // The existing book file was not damaged by the failed attempt.
        QCOMPARE(bookAfter, bookBefore);
#else
        bookSession->close();
        QSKIP("Needs POSIX folder permissions.");
#endif
    }

    void saveRecreatesAFolderThatWentMissing()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("shelf"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/book.bkf");

        BookFileService service;
        QVERIFY(service.createBook(path, QStringLiteral("T"), QStringLiteral("A")));
        const auto session = service.openBook(path);
        QVERIFY(session.has_value());
        auto bookSession = BookSession::load(service, *session);
        QVERIFY(bookSession != nullptr);
        bookSession->markDirty();

        QVERIFY(QDir(folder).removeRecursively());
        const bool saved = bookSession->save();
        bookSession->close();

        QVERIFY(saved);
        QVERIFY(QFile::exists(path));
    }

    void openingABookBacksItUpOncePerVersion()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("novel.bkf"));
        BookFileService service;
        QVERIFY(service.createBook(path, QStringLiteral("T"), QStringLiteral("A")));

        auto session = service.openBook(path);
        QVERIFY(session.has_value());
        QCOMPARE(service.backupsFor(path).size(), 1);
        service.closeBook(session->sessionId);

        // Unchanged since the last backup: no second copy.
        session = service.openBook(path);
        QVERIFY(session.has_value());
        QCOMPARE(service.backupsFor(path).size(), 1);
        service.closeBook(session->sessionId);

        QVERIFY(QFile::exists(service.backupsFor(path).first().path));
    }

    void crashedSessionIsFoundAndRecoverable()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("crash.bkf"));

        QString abandonedSessionId;
        {
            // A first "run" of the app that edits a book and then dies
            // without saving or closing it.
            BookFileService crashed;
            QVERIFY(crashed.createBook(path, QStringLiteral("T"), QStringLiteral("A")));
            const auto session = crashed.openBook(path);
            QVERIFY(session.has_value());
            abandonedSessionId = session->sessionId;

            auto bookSession = BookSession::load(crashed, *session);
            auto chapter = std::make_unique<Chapter>(bookSession->allocateItemId(), QStringLiteral("Unsaved"));
            chapter->setContent(QStringLiteral("Work that was never saved to the book file."));
            bookSession->book().items().push_back(std::move(chapter));

            // What the workbench and BookSettings do continuously, and what
            // a half-finished save leaves behind: content in the session dir.
            QVERIFY(crashed.writeManuscriptItem(session->contentDir, 1, bookSession->book().items().front()->toJson()));
            QVERIFY(crashed.writeBookJson(session->contentDir, bookSession->book().toJson()));
            // ~BookFileService releases the lock, as the OS does for a dead process.
        }

        BookFileService service;
        const auto unclosed = service.findUnclosedSessions();
        QCOMPARE(unclosed.size(), 1);
        QCOMPARE(unclosed.first().sessionId, abandonedSessionId);
        QCOMPARE(unclosed.first().sourcePath, path);

        const auto adopted = service.adoptUnclosedSession(abandonedSessionId);
        QVERIFY(adopted.has_value());
        auto recovered = BookSession::load(service, *adopted);
        QVERIFY(recovered != nullptr);
        QCOMPARE(recovered->book().items().size(), size_t(1));
        QCOMPARE(recovered->book().items().front()->name(), QStringLiteral("Unsaved"));

        // Saving writes the recovered work into the real book file; closing
        // leaves nothing behind to recover again.
        QVERIFY(recovered->save());
        recovered->close();
        QVERIFY(service.findUnclosedSessions().isEmpty());
    }

    void discardingACrashedSessionRemovesIt()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("discard.bkf"));
        QString sessionId;
        {
            BookFileService crashed;
            QVERIFY(crashed.createBook(path, QStringLiteral("T"), QStringLiteral("A")));
            sessionId = crashed.openBook(path)->sessionId;
        }

        BookFileService service;
        QCOMPARE(service.findUnclosedSessions().size(), 1);
        QVERIFY(service.discardUnclosedSession(sessionId));
        QVERIFY(service.findUnclosedSessions().isEmpty());
        QVERIFY(QFile::exists(path)); // the book itself is untouched
    }

    // --- Editor widgets --------------------------------------------------

    void toolbarFormattingSurvivesTheMarkdownRoundTrip()
    {
        QTextEdit editor;
        EditorToolbar toolbar(&editor);
        auto *styleCombo = toolbar.findChild<QComboBox *>();
        QVERIFY(styleCombo != nullptr);

        auto clickButton = [&toolbar](const QString &text) {
            for (QToolButton *button : toolbar.findChildren<QToolButton *>()) {
                if (button->text() == text) {
                    button->click();
                    return true;
                }
            }
            return false;
        };

        editor.setPlainText(QStringLiteral("A heading"));
        styleCombo->setCurrentIndex(styleCombo->findData(2));
        emit styleCombo->activated(styleCombo->currentIndex());

        editor.moveCursor(QTextCursor::End);
        editor.textCursor().insertBlock(QTextBlockFormat(), QTextCharFormat());
        editor.textCursor().insertText(QStringLiteral("First scene."));
        QVERIFY(clickButton(QStringLiteral("Scene break")));
        editor.textCursor().insertText(QStringLiteral("Second scene."));

        editor.textCursor().insertBlock(QTextBlockFormat(), QTextCharFormat());
        editor.textCursor().insertText(QStringLiteral("A list item"));
        QVERIFY(clickButton(QStringLiteral("Bulleted list")));

        const QString markdown = editor.toMarkdown();
        QVERIFY2(markdown.contains(QStringLiteral("## A heading")), qPrintable(markdown));
        QVERIFY2(markdown.contains(QStringLiteral("First scene.")), qPrintable(markdown));
        QVERIFY2(markdown.contains(QStringLiteral("- A list item")), qPrintable(markdown));

        // Loaded back, it is the same document: saving it again changes nothing.
        QTextEdit reloaded;
        reloaded.setMarkdown(markdown);
        QCOMPARE(reloaded.toMarkdown(), markdown);

        bool hasRule = false;
        for (QTextBlock block = reloaded.document()->begin(); block.isValid(); block = block.next())
            hasRule = hasRule || block.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
        QVERIFY2(hasRule, qPrintable(markdown));

        // And the scene break is not counted as words.
        QCOMPARE(TextStats::countWordsInMarkdown(markdown), 9);
    }

    void findAndReplaceAllIsOneUndoStep()
    {
        QTextEdit editor;
        editor.setPlainText(QStringLiteral("Anna met anna. ANNA left. Annabel stayed."));
        FindReplaceBar bar(&editor);

        const auto edits = bar.findChildren<QLineEdit *>();
        QCOMPARE(edits.size(), 2);
        edits[0]->setText(QStringLiteral("anna"));
        edits[1]->setText(QStringLiteral("Maria"));

        auto click = [&bar](const QString &text) {
            for (QPushButton *button : bar.findChildren<QPushButton *>()) {
                if (button->text() == text)
                    button->click();
            }
        };

        bar.open(true);
        click(QStringLiteral("Replace All"));
        // Case-insensitive, not whole-word, by default.
        QCOMPARE(editor.toPlainText(), QStringLiteral("Maria met Maria. Maria left. Mariabel stayed."));

        editor.undo();
        QCOMPARE(editor.toPlainText(), QStringLiteral("Anna met anna. ANNA left. Annabel stayed."));
    }

    void findWrapsAround()
    {
        QTextEdit editor;
        editor.setPlainText(QStringLiteral("needle in a haystack, and nothing after"));
        editor.moveCursor(QTextCursor::End);

        FindReplaceBar bar(&editor);
        bar.findChildren<QLineEdit *>().first()->setText(QStringLiteral("needle"));
        for (QPushButton *button : bar.findChildren<QPushButton *>()) {
            if (button->text() == QStringLiteral("Next"))
                button->click();
        }
        QCOMPARE(editor.textCursor().selectedText(), QStringLiteral("needle"));
    }

    // --- Spell checking -----------------------------------------------------

    void spellCheckFlagsMisspellingsWithoutTouchingTheDocument()
    {
        if (!SpellChecker::isAvailable())
            QSKIP("Built without Hunspell.");

        SpellChecker &checker = SpellChecker::instance();
        const auto dictionaries = checker.availableDictionaries();
        QString english;
        for (const auto &dictionary : dictionaries) {
            if (dictionary.code.startsWith(QStringLiteral("en")))
                english = dictionary.code;
        }
        if (english.isEmpty())
            QSKIP("No English Hunspell dictionary installed on this machine.");

        QVERIFY(checker.setLanguage(english));
        QVERIFY(checker.isCorrect(QStringLiteral("house")));
        QVERIFY(checker.isCorrect(QStringLiteral("don’t")));
        QVERIFY(!checker.isCorrect(QStringLiteral("houze")));
        QVERIFY(checker.suggestions(QStringLiteral("houze")).contains(QStringLiteral("house")));

        checker.ignoreWord(QStringLiteral("houze"));
        QVERIFY(checker.isCorrect(QStringLiteral("houze")));

        // Underlines are layout-only: installing the checker and re-checking
        // must neither change what gets saved nor look like an edit.
        QTextEdit editor;
        QSignalSpy attached(&editor, &QTextEdit::textChanged);
        installRichTextShortcuts(&editor);
        QCoreApplication::processEvents(); // QSyntaxHighlighter's own queued first pass
        QCOMPARE(attached.count(), 0);

        editor.setMarkdown(QStringLiteral("A **bold** mispeled word."));
        const QString before = editor.toMarkdown();

        QSignalSpy textChanged(&editor, &QTextEdit::textChanged);
        checker.setLanguage(QString());
        checker.setLanguage(english);
        QCoreApplication::processEvents();
        QCOMPARE(textChanged.count(), 0);
        QCOMPARE(editor.toMarkdown(), before);

        checker.setLanguage(QString());
    }
};

QTEST_MAIN(TestStoryMaker)
#include "tst_storymaker.moc"
