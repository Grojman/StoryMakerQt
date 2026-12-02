#pragma once

#include <QString>
#include <QVector>

// Brings an existing manuscript into a book: a plain-text file, a Markdown
// file, or a Word document (.docx). The text is split into chapters at its
// own chapter headings, and each chapter comes back as the Markdown this
// app stores rich text in (see docs/decisions.md).
//
// What counts as a chapter heading:
// - .docx: a paragraph in the "Heading 1" (or "Title") style, in any of
//   Word's interface languages that name it "<word> 1".
// - .md:   a top-level "# Heading" (falling back to "## Heading" if the
//   file has none).
// - any format: a line that is just "Chapter 12", "Chapter Twelve: The
//   Storm", "Capítulo 3", "Chapitre IV", "Kapitel 2", "Prologue",
//   "Epilogue" and the like.
// A file with no headings at all becomes a single chapter named after it.
//
// From a .docx, bold/italic/underline and sub-headings are kept; everything
// else Word can do (fonts, colors, tables, images, footnotes, comments,
// tracked changes) is not -- only the text of the main document body is read.
namespace ManuscriptImporter {

struct ImportedChapter
{
    QString title;
    QString markdown;
};

struct Result
{
    bool ok = false;
    QString errorMessage; // already translated; set when !ok
    QVector<ImportedChapter> chapters;
};

// File-dialog filter covering every supported format.
QString fileDialogFilter();

Result importFile(const QString &path);

// The two text-based formats, exposed separately so they can be unit-tested
// without touching the filesystem.
QVector<ImportedChapter> chaptersFromPlainText(const QString &text, const QString &fallbackTitle);
QVector<ImportedChapter> chaptersFromMarkdown(const QString &markdown, const QString &fallbackTitle);

}
