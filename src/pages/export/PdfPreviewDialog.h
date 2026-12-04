#pragma once

#include "../../services/booksettings/BookSettings.h"

#include <QDialog>

#include <memory>

class Book;
class PdfLayout;
class QCheckBox;
class QLabel;
class QPushButton;
class QSpinBox;

class SpreadView;
class CoverView;

// Shows the PDF before it is generated: the interior as facing pages, the
// way the printed book opens (page 1 alone on the right, then 2-3, 4-5,
// ...), and the wraparound cover. Both are drawn by the same code that
// writes the PDF (PdfLayout::paintPage(), PdfCoverExporter::paint()), so
// what is shown is what will be printed. Optional guides show the trim
// edge, the text area, folds, the safe area and the barcode box.
class PdfPreviewDialog : public QDialog
{
    Q_OBJECT

public:
    // `layout` must already be built from `settings`.
    PdfPreviewDialog(const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir,
                     std::unique_ptr<PdfLayout> layout, QWidget *parent = nullptr);
    ~PdfPreviewDialog() override;

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void showSpread(int spread);
    int spreadCount() const;
    static int spreadOfPage(int pageIndex);

    std::unique_ptr<PdfLayout> m_layout;
    SpreadView *m_spreadView = nullptr;
    CoverView *m_coverView = nullptr;
    QPushButton *m_previousButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QSpinBox *m_pageSpin = nullptr;
    QLabel *m_pageCountLabel = nullptr;
    int m_spread = 0;
};
