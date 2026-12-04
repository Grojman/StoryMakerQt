#include "models/TextStats.h"
#include "models/items/Chapter.h"
#include "models/items/Character.h"
#include "models/items/Interstitial.h"
#include "models/items/WordCountSample.h"
#include "pages/wordcounter/WordCountStats.h"
#include "services/bookfileservice/BookFileService.h"
#include "services/booksession/BookSession.h"
#include "services/bookformat/BookFormatMigrator.h"
#include "services/booksettings/BookSettings.h"
#include "services/docxexporter/DocxExporter.h"
#include "services/hyphenator/Hyphenator.h"
#include "services/legacyimport/LegacyProjectImporter.h"
#include "services/pdfexporter/PdfCoverExporter.h"
#include "services/pdfexporter/PdfLayout.h"
#include "services/pdfexporter/PdfPageBoxes.h"
#include "services/pdfexporter/PrintPreflight.h"
#include "services/manuscriptimport/ManuscriptImporter.h"
#include "services/spellchecker/SpellChecker.h"
#include "widgets/EditorToolbar.h"
#include "widgets/FindReplaceBar.h"
#include "widgets/RichTextShortcuts.h"

#include <quazip/JlCompress.h>

#include <QBuffer>
#include <QComboBox>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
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

// A small book for the print-layout tests: dedication, part, four chapters.
static Book printTestBook()
{
    Book book(QStringLiteral("Test Book"), QStringLiteral("An Author"));
    int id = 1;
    auto dedication = std::make_unique<Interstitial>(id++, QStringLiteral("Dedication"));
    dedication->setKind(Interstitial::Kind::Dedication);
    dedication->setContent(QStringLiteral("For someone."));
    book.items().push_back(std::move(dedication));
    auto part = std::make_unique<Interstitial>(id++, QStringLiteral("Part"));
    part->setKind(Interstitial::Kind::Part);
    book.items().push_back(std::move(part));
    book.renumberParts();
    for (int chapter = 1; chapter <= 4; ++chapter) {
        QString text;
        // Chapters of different lengths, so some end on odd pages.
        for (int paragraph = 0; paragraph < chapter * 9; ++paragraph) {
            text += QStringLiteral("This is paragraph %1 of chapter %2, long enough to wrap over several lines "
                                   "of a small book page so that pages fill up and break.\n\n")
                        .arg(paragraph)
                        .arg(chapter);
            if (paragraph == 4)
                text += QStringLiteral("* * *\n\n");
        }
        auto item = std::make_unique<Chapter>(id++, QStringLiteral("Chapter %1").arg(chapter));
        item->setContent(text);
        book.items().push_back(std::move(item));
    }
    return book;
}

// --- Book format fixtures --------------------------------------------

static bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

static QByteArray readBytes(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// A chunk file of the old .NET app: the entries back to back, then "|" and
// an "id:byteOffset" pointer table.
static QByteArray legacyChunkFile(const QVector<QPair<int, QString>> &entries)
{
    QByteArray content;
    QStringList pointers;
    for (const auto &entry : entries) {
        pointers << QStringLiteral("%1:%2").arg(entry.first).arg(content.size());
        content += entry.second.toUtf8();
    }
    return content + '|' + pointers.join(QLatin1Char('-')).toLatin1();
}

// A small book as the old StoryMaker for Windows saved it, extracted.
static void writeLegacyBook(const QString &dir)
{
    const QString v = QStringLiteral("⟐");
    const QString e = QStringLiteral("⟑");
    const QString metadata =
        QStringLiteral("TITLE//El libro viejo\n")
        + QStringLiteral("CHAPTERS//1") + v + QStringLiteral("Uno") + v + QStringLiteral("STARTED") + v
        + QStringLiteral(R"({"Value":2,"Unit":3})") + v + QStringLiteral(R"({"Value":5,"Unit":6})") + e
        + QStringLiteral("2") + v + QStringLiteral("Dos") + v + QStringLiteral("FINISHED") + v + v + QStringLiteral("\n")
        + QStringLiteral("CHARACTERS//7") + v + QStringLiteral("Ana") + v + QStringLiteral(R"(["hero"])") + QStringLiteral("\n")
        + QStringLiteral("NOTES//3") + v + QStringLiteral("<p>Remember</p>\n")
        + QStringLiteral("PLOTS//1") + v + e + QStringLiteral("2") + v + QStringLiteral("Revenge\n")
        + QStringLiteral("WORKBENCH//1") + v + QStringLiteral("0") + v + QStringLiteral("Ideas") + v + QStringLiteral("folder") + e
        + QStringLiteral("2") + v + QStringLiteral("1") + v + QStringLiteral("draft") + v + QStringLiteral("file\n")
        + QStringLiteral("LAST_OPENED_PAGE//CHAPTERS\n");
    writeBytes(dir + QStringLiteral("/metadata"), metadata.toUtf8());
    writeBytes(dir + QStringLiteral("/chapters"),
               legacyChunkFile({ { 1, QStringLiteral("[S]:<p>Sum</p>[N]:<p>n</p>[C]:<p>Había una vez, señor.</p>") },
                                 { 2, QStringLiteral("[S]:[N]:[C]:<p>The <b>end</b>.</p>") } }));
    writeBytes(dir + QStringLiteral("/characters"),
               legacyChunkFile({ { 7, QStringLiteral(R"([I]:ana.png[D]:<p>Tall</p>[P]:[O]:[T]:[{"Id":1,"Key":"Age","Value":"30"}])") } }));
    writeBytes(dir + QStringLiteral("/notesboard"),
               legacyChunkFile({ { 3, QStringLiteral("[C]:#ffcc00[L]:800[T]:450[U]:[]") } }));
    writeBytes(dir + QStringLiteral("/plotboard"),
               legacyChunkFile({ { 1, QStringLiteral("[S]:<p>Main plot</p>") }, { 2, QStringLiteral("[S]:<p>Sub</p>") } }));
    writeBytes(dir + QStringLiteral("/workbench"), legacyChunkFile({ { 2, QStringLiteral("[S]:<p>An idea</p>") } }));
    writeBytes(dir + QStringLiteral("/locations"), QByteArray());
    writeBytes(dir + QStringLiteral("/imgs/ana.png"), QByteArrayLiteral("png bytes"));
}

// A step for the chain tests: records that it ran, adds a file named after
// itself, and fails if told to.
class FakeMigration : public BookFormatMigration
{
public:
    FakeMigration(int from, QStringList *log, bool fail = false)
        : m_from(from), m_log(log), m_fail(fail) {}
    int fromVersion() const override { return m_from; }
    QString description() const override { return QStringLiteral("step %1").arg(m_from); }
    bool migrate(const QString &contentDir, QStringList &warnings, QString &error) const override
    {
        // Each step must see the version the previous one left behind.
        m_log->append(QStringLiteral("%1 saw %2").arg(m_from).arg(BookFormat::detectVersion(contentDir)));
        if (m_fail) {
            writeBytes(contentDir + QStringLiteral("/half-done"), "x");
            error = QStringLiteral("boom");
            return false;
        }
        warnings << QStringLiteral("note from %1").arg(m_from);
        return writeBytes(contentDir + QStringLiteral("/step%1").arg(m_from), "x");
    }

private:
    int m_from;
    QStringList *m_log;
    bool m_fail;
};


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
    // --- Print PDF ---------------------------------------------------

    void hyphenatorAppliesLiangPatterns()
    {
        // The patterns from Liang's thesis that hyphenate "hyphenation".
        Hyphenator hyphenator;
        hyphenator.loadPatterns(QStringLiteral(
            "LEFTHYPHENMIN 2\nRIGHTHYPHENMIN 3\n% a comment\nCOMPOUNDLEFTHYPHENMIN 2\n"
            "hy3ph\nhe2n\nhena4\nhen5at\n1na\nn2at\n1tio\n2io\no2n\n"));
        QVERIFY(hyphenator.isLoaded());
        QCOMPARE(hyphenator.hyphenationPoints(QStringLiteral("hyphenation")), (QVector<int>{ 2, 6 }));
        QCOMPARE(hyphenator.hyphenate(QStringLiteral("Hyphenation")),
                 QStringLiteral("Hy­phen­ation"));
        // Too short, or not a plain word: left alone.
        QVERIFY(hyphenator.hyphenationPoints(QStringLiteral("hyph")).isEmpty());
        QVERIFY(hyphenator.hyphenationPoints(QStringLiteral("hyphen4tion")).isEmpty());
    }

    void pageBoxesMarkTrimAndBleed_data()
    {
        QTest::addColumn<bool>("pdfX4");
        QTest::newRow("plain PDF") << false;
        QTest::newRow("PDF/X-4") << true; // Qt writes its own TrimBox, which must be replaced
    }

    void pageBoxesMarkTrimAndBleed()
    {
        QFETCH(bool, pdfX4);
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        {
            QPdfWriter writer(&buffer);
            writer.setResolution(72);
            if (pdfX4)
                writer.setPdfVersion(QPagedPaintDevice::PdfVersion_X4);
            writer.setPageSize(QPageSize(QSizeF(400, 600), QPageSize::Point, QString(), QPageSize::ExactMatch));
            writer.setPageMargins(QMarginsF(0, 0, 0, 0));
            QPainter painter(&writer);
            painter.drawText(QPointF(50, 50), QStringLiteral("one"));
            writer.newPage();
            painter.drawText(QPointF(50, 50), QStringLiteral("two"));
        }

        QString error;
        const QByteArray pdf = PdfPageBoxes::withTrimAndBleed(buffer.data(), 8.5, &error);
        QVERIFY2(!pdf.isEmpty(), qPrintable(error));
        QCOMPARE(pdf.count("/TrimBox [8.5000 8.5000 391.5000 591.5000]"), 2);
        QCOMPARE(pdf.count("/TrimBox"), 2);
        QCOMPARE(pdf.count("/BleedBox [0.0000 0.0000 400.0000 600.0000]"), 2);

        // Every cross-reference entry must still point at its object.
        const qsizetype startxref = pdf.lastIndexOf("startxref");
        const qint64 xrefAt = pdf.mid(startxref + 9).trimmed().split('\n').first().toLongLong();
        QVERIFY(pdf.mid(xrefAt).startsWith("xref\n"));
        const QList<QByteArray> lines = pdf.mid(xrefAt).split('\n');
        const int count = lines.at(1).split(' ').at(1).toInt();
        for (int object = 0; object < count; ++object) {
            const QList<QByteArray> fields = lines.at(object + 2).simplified().split(' ');
            if (fields.at(2) != "n")
                continue;
            const qint64 offset = fields.at(0).toLongLong();
            QVERIFY2(pdf.mid(offset).startsWith(QByteArray::number(object) + " 0 obj"),
                     qPrintable(QStringLiteral("object %1").arg(object)));
        }

        QVERIFY(PdfPageBoxes::withTrimAndBleed(QByteArray("not a pdf"), 8.5).isEmpty());
    }

    void pdfSettingsRoundTrip()
    {
        QTemporaryDir dir;
        BookSettings::PdfSettings written;
        written.pageFormat = QStringLiteral("Custom");
        written.customWidthMm = 135.0;
        written.customHeightMm = 215.0;
        written.mirrorMargins = true;
        written.bleedMm = 3.0;
        written.printFrontMatter = true;
        written.frontMatter.isbn = QStringLiteral("978-84-000-0000-0");
        written.frontMatter.legalDeposit = QStringLiteral("M-1-2027");
        written.chaptersStartOnRight = true;
        written.padPageCountTo = 4;
        written.pageNumberPosition = BookSettings::PdfPageNumberPosition::BottomOutside;
        written.runningHeads = BookSettings::PdfRunningHeads::AuthorAndTitle;
        written.hyphenate = true;
        written.hyphenationLanguage = QStringLiteral("es");
        written.sceneBreakMark = QStringLiteral("⁂");
        written.chapterOpening = BookSettings::PdfChapterOpening::DropCap;
        written.pdfX4 = true;
        written.grayscale = true;
        written.minimumPageCount = 26;
        written.cover.spineWidthMm = 7.9;
        written.cover.spineTopToBottom = false;
        written.cover.backgroundColor = QStringLiteral("#123456");
        {
            BookSettings settings(dir.path());
            settings.setPdf(written);
        }

        const BookSettings::PdfSettings read = BookSettings(dir.path()).pdf();
        QCOMPARE(read.pageFormat, written.pageFormat);
        QCOMPARE(read.customWidthMm, 135.0);
        QCOMPARE(read.customHeightMm, 215.0);
        QVERIFY(read.mirrorMargins);
        QCOMPARE(read.bleedMm, 3.0);
        QVERIFY(read.printFrontMatter);
        QCOMPARE(read.frontMatter.isbn, written.frontMatter.isbn);
        QCOMPARE(read.frontMatter.legalDeposit, written.frontMatter.legalDeposit);
        QVERIFY(read.chaptersStartOnRight);
        QCOMPARE(read.padPageCountTo, 4);
        QCOMPARE(read.pageNumberPosition, BookSettings::PdfPageNumberPosition::BottomOutside);
        QCOMPARE(read.runningHeads, BookSettings::PdfRunningHeads::AuthorAndTitle);
        QVERIFY(read.hyphenate);
        QCOMPARE(read.hyphenationLanguage, QStringLiteral("es"));
        QCOMPARE(read.sceneBreakMark, QStringLiteral("⁂"));
        QCOMPARE(read.chapterOpening, BookSettings::PdfChapterOpening::DropCap);
        QVERIFY(read.pdfX4);
        QVERIFY(read.grayscale);
        QCOMPARE(read.minimumPageCount, 26);
        QCOMPARE(read.cover.spineWidthMm, 7.9);
        QVERIFY(!read.cover.spineTopToBottom);
        QCOMPARE(read.cover.backgroundColor, QStringLiteral("#123456"));
        // Untouched fields keep their defaults.
        QCOMPARE(read.cover.bleedMm, 3.0);
        QVERIFY(read.widowOrphanControl);
    }

    void printLayoutStartsChaptersOnRightHandPages()
    {
        const Book book = printTestBook();
        BookSettings::PdfSettings settings;
        settings.pageFormat = QStringLiteral("A5");
        settings.printFrontMatter = true;
        settings.chaptersStartOnRight = true;
        settings.padPageCountTo = 4;
        settings.chapterOpening = BookSettings::PdfChapterOpening::DropCap;
        settings.chapterDropMm = 30.0;

        PdfLayout layout(book, settings, QString());
        QString error;
        QVERIFY2(layout.build(&error), qPrintable(error));

        QCOMPARE(layout.pageKind(0), PdfLayout::PageKind::HalfTitle);
        QCOMPARE(layout.pageKind(1), PdfLayout::PageKind::Blank);
        QCOMPARE(layout.pageKind(2), PdfLayout::PageKind::TitlePage);
        QCOMPARE(layout.pageKind(3), PdfLayout::PageKind::Copyright);
        QCOMPARE(layout.pageKind(4), PdfLayout::PageKind::Contents);
        QCOMPARE(layout.pageCount() % 4, 0);

        int openings = 0;
        for (int i = 0; i < layout.pageCount(); ++i) {
            if (!layout.opensItem(i))
                continue;
            ++openings;
            QVERIFY2(PdfLayout::isRightHandPage(i), qPrintable(QStringLiteral("page %1").arg(i + 1)));
        }
        QCOMPARE(openings, 6); // dedication, part, four chapters

        // Painting every page must work on a plain image too (the preview).
        QImage image(layout.paperSize().toSize(), QImage::Format_RGB32);
        QPainter painter(&image);
        for (int i = 0; i < layout.pageCount(); ++i)
            layout.paintPage(painter, i);
    }

    void printLayoutMirrorsMarginsAndAddsBleed()
    {
        const Book book = printTestBook();
        BookSettings::PdfSettings settings;
        settings.pageFormat = QStringLiteral("Custom");
        settings.customWidthMm = 135.0;
        settings.customHeightMm = 215.0;
        settings.margins.leftPoints = PdfUnits::mmToPoints(20.0);  // inside
        settings.margins.rightPoints = PdfUnits::mmToPoints(15.0); // outside
        settings.mirrorMargins = true;
        settings.bleedMm = 3.0;

        PdfLayout layout(book, settings, QString());
        QVERIFY(layout.build());
        const double bleed = PdfUnits::mmToPoints(3.0);
        QCOMPARE(layout.paperSize().width(), PdfUnits::mmToPoints(135.0) + 2 * bleed);
        QCOMPARE(layout.contentRect(0).left(), bleed + PdfUnits::mmToPoints(20.0)); // right-hand page
        QCOMPARE(layout.contentRect(1).left(), bleed + PdfUnits::mmToPoints(15.0)); // left-hand page
        QCOMPARE(layout.contentRect(0).width(), layout.contentRect(1).width());

        settings.margins.leftPoints = 400.0;
        PdfLayout impossible(book, settings, QString());
        QString error;
        QVERIFY(!impossible.build(&error));
        QVERIFY(!error.isEmpty());
    }

    void preflightFlagsPrintProblems()
    {
        const Book book = printTestBook();
        BookSettings::PdfSettings settings;
        settings.minimumPageCount = 500;
        settings.grayscale = true; // and the default title color is #333333
        settings.margins.topPoints = 5.0;

        PdfLayout layout(book, settings, QString());
        QVERIFY(layout.build());
        const QVector<PrintPreflight::Issue> issues = PrintPreflight::checkInterior(book, settings, layout);
        QVERIFY(PrintPreflight::hasWarnings(issues));
        auto mentions = [&issues](const QString &needle) {
            return std::any_of(issues.begin(), issues.end(),
                               [&needle](const PrintPreflight::Issue &issue) { return issue.message.contains(needle); });
        };
        QVERIFY(mentions(QStringLiteral("500")));
        QVERIFY(mentions(QStringLiteral("#333333")));
        QVERIFY(mentions(QStringLiteral("1.8 mm")));

        // A cover with a 2 mm spine is too thin for text.
        settings.cover.spineWidthMm = 2.0;
        const QVector<PrintPreflight::Issue> cover = PrintPreflight::checkCover(book, settings, QString(), 40);
        QVERIFY(std::any_of(cover.begin(), cover.end(), [](const PrintPreflight::Issue &issue) {
            return issue.message.contains(QStringLiteral("2.0 mm"));
        }));
        QVERIFY(!PdfCoverExporter::spineHasText(settings, 40));
        settings.cover.spineWidthMm = 0.0;
        settings.cover.paperThicknessMm = 0.1;
        QCOMPARE(PdfUnits::pointsToMm(PdfCoverExporter::geometry(settings, 300).spine), 15.0);
    }
    // --- Book format versions -------------------------------------------

    void bookFormatIsDetectedFromTheFiles()
    {
        QTemporaryDir dir;
        QCOMPARE(BookFormat::detectVersion(dir.path()), BookFormatVersion::kUnknown);

        writeBytes(dir.filePath(QStringLiteral("metadata")), "TITLE//x\n");
        QCOMPARE(BookFormat::detectVersion(dir.path()), BookFormatVersion::kLegacy);

        // book.json wins; without a number it is a book from before numbers.
        writeBytes(dir.filePath(QStringLiteral("book.json")), R"({"title":"t"})");
        QCOMPARE(BookFormat::detectVersion(dir.path()), 1);
        writeBytes(dir.filePath(QStringLiteral("book.json")), R"({"formatVersion":7})");
        QCOMPARE(BookFormat::detectVersion(dir.path()), 7);
        writeBytes(dir.filePath(QStringLiteral("book.json")), R"({"formatVersion":"2"})");
        QCOMPARE(BookFormat::detectVersion(dir.path()), BookFormatVersion::kUnknown);
        writeBytes(dir.filePath(QStringLiteral("book.json")), "not json");
        QCOMPARE(BookFormat::detectVersion(dir.path()), BookFormatVersion::kUnknown);

        // New books, and every save, carry the current number.
        const QString path = dir.filePath(QStringLiteral("new.bkf"));
        BookFileService service;
        QVERIFY(service.createBook(path, QStringLiteral("T"), QStringLiteral("A")));
        QCOMPARE(BookFormat::detectArchiveVersion(path), BookFormatVersion::kCurrent);
        QCOMPARE(BookFormat::detectArchiveVersion(dir.filePath(QStringLiteral("missing.bkf"))), BookFormatVersion::kUnknown);
    }

    void formatMigrationsRunAsAChain()
    {
        QTemporaryDir dir;
        const QString content = dir.filePath(QStringLiteral("content"));
        writeBytes(content + QStringLiteral("/book.json"), R"({"title":"t"})"); // format 1
        writeBytes(content + QStringLiteral("/chapters/1.json"), "{}");

        QStringList log;
        std::vector<std::unique_ptr<BookFormatMigration>> steps;
        steps.push_back(std::make_unique<FakeMigration>(2, &log)); // registered out of order on purpose
        steps.push_back(std::make_unique<FakeMigration>(1, &log));
        const BookFormatMigrator migrator(std::move(steps), 3);

        QVERIFY(migrator.canMigrateFrom(1));
        QVERIFY(!migrator.canMigrateFrom(0));
        QVERIFY(!migrator.canMigrateFrom(4));
        QCOMPARE(migrator.stepDescriptions(1), (QStringList{ QStringLiteral("step 1"), QStringLiteral("step 2") }));

        const BookFormatMigrator::Result result = migrator.migrate(content);
        QVERIFY2(result.success, qPrintable(result.errorMessage));
        QCOMPARE(result.fromVersion, 1);
        QCOMPARE(result.toVersion, 3);
        QCOMPARE(log, (QStringList{ QStringLiteral("1 saw 1"), QStringLiteral("2 saw 2") }));
        QCOMPARE(result.warnings, (QStringList{ QStringLiteral("note from 1"), QStringLiteral("note from 2") }));
        QCOMPARE(BookFormat::detectVersion(content), 3);
        QVERIFY(QFile::exists(content + QStringLiteral("/step1")));
        QVERIFY(QFile::exists(content + QStringLiteral("/step2")));
        QVERIFY(QFile::exists(content + QStringLiteral("/chapters/1.json")));
        QVERIFY(!QDir(content + QStringLiteral(".migrating")).exists());
        QVERIFY(!QDir(content + QStringLiteral(".previous")).exists());

        // Already current: nothing runs.
        log.clear();
        QVERIFY(migrator.migrate(content).success);
        QVERIFY(log.isEmpty());

        // Newer than the migrator knows: refused, untouched.
        writeBytes(content + QStringLiteral("/book.json"), R"({"formatVersion":9})");
        QVERIFY(!migrator.migrate(content).success);
        QCOMPARE(BookFormat::detectVersion(content), 9);
    }

    void aFailedMigrationLeavesTheBookAsItWas()
    {
        QTemporaryDir dir;
        const QString content = dir.filePath(QStringLiteral("content"));
        const QByteArray bookJson = R"({"title":"t"})";
        writeBytes(content + QStringLiteral("/book.json"), bookJson);

        QStringList log;
        std::vector<std::unique_ptr<BookFormatMigration>> steps;
        steps.push_back(std::make_unique<FakeMigration>(1, &log));
        steps.push_back(std::make_unique<FakeMigration>(2, &log, true));
        const BookFormatMigrator migrator(std::move(steps), 3);

        const BookFormatMigrator::Result result = migrator.migrate(content);
        QVERIFY(!result.success);
        QCOMPARE(result.errorMessage, QStringLiteral("boom"));
        QCOMPARE(readBytes(content + QStringLiteral("/book.json")), bookJson);
        QVERIFY(!QFile::exists(content + QStringLiteral("/step1")));
        QVERIFY(!QFile::exists(content + QStringLiteral("/half-done")));
        QVERIFY(!QDir(content + QStringLiteral(".migrating")).exists());
    }

    void legacyWindowsBooksAreConvertedToTheJsonFormat()
    {
        QTemporaryDir dir;
        const QString content = dir.filePath(QStringLiteral("content"));
        writeLegacyBook(content);
        QCOMPARE(BookFormat::detectVersion(content), BookFormatVersion::kLegacy);

        const BookFormatMigrator::Result result = BookFormatMigrator::standard().migrate(content);
        QVERIFY2(result.success, qPrintable(result.errorMessage));
        QCOMPARE(BookFormat::detectVersion(content), BookFormatVersion::kCurrent);
        QVERIFY(!result.warnings.isEmpty()); // note positions are approximate

        // Nothing of the old layout is left to end up in the saved file.
        for (const QString &old : { "metadata", "notesboard", "plotboard", "imgs" })
            QVERIFY2(!QFileInfo::exists(content + QLatin1Char('/') + old), qPrintable(old));
        QCOMPARE(readBytes(content + QStringLiteral("/images/ana.png")), QByteArrayLiteral("png bytes"));

        BookFileService service;
        const BookFileService::Session session{ QStringLiteral("test"), dir.filePath(QStringLiteral("b.bkf")), content };
        auto book = BookSession::load(service, session);
        QVERIFY(book != nullptr);
        QCOMPARE(book->book().title(), QStringLiteral("El libro viejo"));
        QCOMPARE(book->book().items().size(), size_t(2));
        const auto *one = dynamic_cast<const Chapter *>(book->book().items().at(0).get());
        QVERIFY(one != nullptr);
        QCOMPARE(one->name(), QStringLiteral("Uno"));
        QCOMPARE(one->state(), Chapter::State::Started);
        QCOMPARE(one->content(), QStringLiteral("Había una vez, señor."));
        QCOMPARE(one->duration().value(), 2);
        QCOMPARE(one->position().unit(), TimeUnit::Years);
        const auto *two = dynamic_cast<const Chapter *>(book->book().items().at(1).get());
        QCOMPARE(two->content(), QStringLiteral("The **end**."));

        QCOMPARE(book->book().characters().size(), 1);
        const Character &ana = book->book().characters().first();
        QCOMPARE(ana.id(), 7);
        QCOMPARE(ana.tags(), QStringList{ QStringLiteral("hero") });
        QCOMPARE(ana.imagePath(), QStringLiteral("ana.png"));
        QCOMPARE(ana.data().size(), 1);
        QCOMPARE(ana.data().first().key(), QStringLiteral("Age"));

        QCOMPARE(book->book().notes().size(), 1);
        QCOMPARE(book->book().notes().first().color(), QStringLiteral("#ffcc00"));
        QCOMPARE(book->book().notes().first().xFraction(), 0.5);

        QCOMPARE(book->book().mainPlotSummary(), QStringLiteral("Main plot"));
        QCOMPARE(book->book().subplots().size(), 1);
        QCOMPARE(book->book().subplots().first().name(), QStringLiteral("Revenge"));

        QVERIFY(QFile::exists(content + QStringLiteral("/workbench/Ideas/draft.md")));
        QVERIFY(readBytes(content + QStringLiteral("/workbench/Ideas/draft.md")).contains("An idea"));
    }

    void importingAnOldBookWritesAConvertedCopy()
    {
        QTemporaryDir dir;
        const QString legacyContent = dir.filePath(QStringLiteral("legacy"));
        writeLegacyBook(legacyContent);
        const QString legacyPath = dir.filePath(QStringLiteral("old.bkf"));
        QVERIFY(JlCompress::compressDir(legacyPath, legacyContent, true));
        const QByteArray original = readBytes(legacyPath);
        QCOMPARE(BookFormat::detectArchiveVersion(legacyPath), BookFormatVersion::kLegacy);

        const QString importedPath = dir.filePath(QStringLiteral("imported.bkf"));
        const LegacyProjectImporter::Result result = LegacyProjectImporter{}.import(legacyPath, importedPath);
        QVERIFY2(result.success, qPrintable(result.errorMessage));
        QCOMPARE(BookFormat::detectArchiveVersion(importedPath), BookFormatVersion::kCurrent);
        QCOMPARE(readBytes(legacyPath), original);

        BookFileService service;
        const auto session = service.openBook(importedPath);
        QVERIFY(session.has_value());
        auto book = BookSession::load(service, *session);
        QVERIFY(book != nullptr);
        QCOMPARE(book->book().items().size(), size_t(2));
        book->close();

        // Never over an existing file, and only from the old format.
        QVERIFY(!LegacyProjectImporter{}.import(legacyPath, importedPath).success);
        QVERIFY(!LegacyProjectImporter{}.import(importedPath, dir.filePath(QStringLiteral("x.bkf"))).success);
    }
};

QTEST_MAIN(TestStoryMaker)
#include "tst_storymaker.moc"
