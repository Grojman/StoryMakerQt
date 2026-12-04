#pragma once

#include "../booksettings/BookSettings.h"

#include <QString>
#include <QVector>

class Book;
class PdfLayout;

// Checks a book's print files against the things print shops commonly
// reject or warn about, before they are generated: page count under the
// printer's minimum, missing fonts, grey text in a black-and-white book,
// low-resolution images, margins too tight for the binding, a spine too
// narrow for its text, a blurb that doesn't fit the back cover.
//
// Warnings are likely problems; notes are things worth knowing that may be
// fine (e.g. no bleed on a text-only interior).
namespace PrintPreflight {

struct Issue
{
    enum class Severity
    {
        Warning,
        Note,
    };
    Severity severity = Severity::Warning;
    QString message;
};

// `layout` must already be built from `settings`.
QVector<Issue> checkInterior(const Book &book, const BookSettings::PdfSettings &settings, const PdfLayout &layout);

QVector<Issue> checkCover(const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir,
                          int interiorPages);

bool hasWarnings(const QVector<Issue> &issues);

}
