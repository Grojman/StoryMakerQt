#pragma once

#include <QByteArray>
#include <QString>

// Marks where a PDF's pages are trimmed. A page printed with bleed is
// bigger than the finished page; printers read the TrimBox (the finished
// page) and BleedBox (the paper including bleed) to know which is which.
// QPdfWriter can't write either: it writes a TrimBox equal to the whole
// page for PDF/X-4 and nothing otherwise.
//
// This rewrites the page dictionaries of a PDF written by QPdfWriter --
// one classic cross-reference table, uncompressed object dictionaries --
// and the cross-reference offsets that change as a result. It is not a
// general PDF editor and refuses anything shaped differently.
namespace PdfPageBoxes {

// Sets every page's TrimBox to its MediaBox inset by `bleedPoints` on each
// side, and its BleedBox to the MediaBox. Returns the rewritten file, or
// an empty array (with `errorMessage` set) if `pdf` isn't what's expected.
QByteArray withTrimAndBleed(const QByteArray &pdf, double bleedPoints, QString *errorMessage = nullptr);

// Same, on a file in place.
bool applyToFile(const QString &path, double bleedPoints, QString *errorMessage = nullptr);

}
