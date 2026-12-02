#pragma once

#include <QString>

class Book;

// Writes the manuscript as a Word document (.docx) in standard manuscript
// format -- the layout agents, editors and most submission guidelines ask
// for: 12 pt Times New Roman, double-spaced, one-inch margins, half-inch
// first-line indents, each chapter starting on a new page, and a title page
// carrying the title, author and word count.
//
// Unlike the PDF and EPUB exporters this one has no settings of its own:
// the point of the format is that it is the same for everybody, and a
// .docx is meant to be restyled by whoever receives it anyway.
//
// A .docx is a zip of XML parts; this streams one out via QuaZip, the same
// approach EpubExporter takes. Chapter text goes through the same
// Markdown -> QTextDocument parse as every other consumer of the book's
// rich text, then each paragraph and formatted run is written out as
// WordprocessingML.
class DocxExporter
{
public:
    // Never throws. On failure returns false, removes any partial file, and
    // sets *errorMessage (already translated).
    static bool generate(const Book &book, int totalWordCount, const QString &outputPath,
                         QString *errorMessage = nullptr);
};
