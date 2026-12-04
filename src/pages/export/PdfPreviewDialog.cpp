#include "PdfPreviewDialog.h"

#include "../../models/Book.h"
#include "../../services/pdfexporter/PdfCoverExporter.h"
#include "../../services/pdfexporter/PdfLayout.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {

constexpr double kViewMargin = 20.0;

void drawPaperShadow(QPainter &painter, const QRectF &rect)
{
    painter.fillRect(rect.translated(3.0, 3.0), QColor(0, 0, 0, 60));
    painter.fillRect(rect, Qt::white);
}

}

// Two facing pages, scaled to fit.
class SpreadView : public QWidget
{
public:
    explicit SpreadView(const PdfLayout &layout, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_layout(layout)
    {
        setMinimumSize(400, 300);
    }

    void setPages(int left, int right)
    {
        m_left = left;
        m_right = right;
        update();
    }

    void setShowGuides(bool show)
    {
        m_guides = show;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.fillRect(rect(), palette().color(QPalette::Mid));

        const QSizeF paper = m_layout.paperSize();
        const double scale = qMin((width() - 2 * kViewMargin) / (2 * paper.width()),
                                  (height() - 2 * kViewMargin) / paper.height());
        if (scale <= 0.0)
            return;
        const double spreadWidth = 2 * paper.width() * scale;
        const double left = (width() - spreadWidth) / 2.0;
        const double top = (height() - paper.height() * scale) / 2.0;

        drawPage(painter, m_left, QPointF(left, top), scale);
        drawPage(painter, m_right, QPointF(left + paper.width() * scale, top), scale);
    }

private:
    void drawPage(QPainter &painter, int index, const QPointF &origin, double scale)
    {
        if (index < 0 || index >= m_layout.pageCount())
            return;
        const QSizeF paper = m_layout.paperSize();
        drawPaperShadow(painter, QRectF(origin, paper * scale));

        painter.save();
        painter.translate(origin);
        painter.scale(scale, scale);
        painter.setClipRect(QRectF(QPointF(0, 0), paper));
        m_layout.paintPage(painter, index);

        if (m_guides) {
            painter.setBrush(Qt::NoBrush);
            if (m_layout.bleed() > 0.0) {
                painter.setPen(QPen(QColor(220, 0, 0), 0.0, Qt::DashLine));
                painter.drawRect(QRectF(QPointF(m_layout.bleed(), m_layout.bleed()), m_layout.trimSize()));
            }
            painter.setPen(QPen(QColor(0, 90, 220), 0.0, Qt::DotLine));
            painter.drawRect(m_layout.contentRect(index));
        }
        painter.restore();

        painter.setPen(palette().color(QPalette::WindowText));
        const QRectF label(origin.x(), origin.y() + paper.height() * scale + 2.0, paper.width() * scale, 16.0);
        painter.drawText(label, Qt::AlignHCenter | Qt::AlignTop, QString::number(index + 1));
    }

    const PdfLayout &m_layout;
    int m_left = -1;
    int m_right = 0;
    bool m_guides = false;
};

// The whole cover sheet, scaled to fit.
class CoverView : public QWidget
{
public:
    CoverView(const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir,
              int interiorPages, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_book(book)
        , m_settings(settings)
        , m_imagesRootDir(imagesRootDir)
        , m_interiorPages(interiorPages)
    {
        setMinimumSize(400, 300);
    }

    void setShowGuides(bool show)
    {
        m_guides = show;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.fillRect(rect(), palette().color(QPalette::Mid));

        const QSizeF paper = PdfCoverExporter::geometry(m_settings, m_interiorPages).paper;
        const double scale = qMin((width() - 2 * kViewMargin) / paper.width(), (height() - 2 * kViewMargin) / paper.height());
        if (scale <= 0.0)
            return;
        const QPointF origin((width() - paper.width() * scale) / 2.0, (height() - paper.height() * scale) / 2.0);
        drawPaperShadow(painter, QRectF(origin, paper * scale));

        painter.translate(origin);
        painter.scale(scale, scale);
        painter.setClipRect(QRectF(QPointF(0, 0), paper));
        PdfCoverExporter::paint(painter, m_book, m_settings, m_imagesRootDir, m_interiorPages, m_guides);
    }

private:
    const Book &m_book;
    BookSettings::PdfSettings m_settings;
    QString m_imagesRootDir;
    int m_interiorPages = 0;
    bool m_guides = true;
};

PdfPreviewDialog::PdfPreviewDialog(const Book &book, const BookSettings::PdfSettings &settings,
                                   const QString &imagesRootDir, std::unique_ptr<PdfLayout> layout, QWidget *parent)
    : QDialog(parent)
    , m_layout(std::move(layout))
{
    setWindowTitle(tr("Print Preview"));
    resize(1100, 760);

    // --- Interior ---
    m_spreadView = new SpreadView(*m_layout);

    m_previousButton = new QPushButton(tr("Previous"));
    m_nextButton = new QPushButton(tr("Next"));
    m_pageSpin = new QSpinBox;
    m_pageSpin->setRange(1, qMax(1, m_layout->pageCount()));
    m_pageCountLabel = new QLabel(tr("of %1").arg(m_layout->pageCount()));
    auto *guidesCheck = new QCheckBox(tr("Show trim and text area"));

    auto *navigation = new QHBoxLayout;
    navigation->addWidget(m_previousButton);
    navigation->addWidget(new QLabel(tr("Page")));
    navigation->addWidget(m_pageSpin);
    navigation->addWidget(m_pageCountLabel);
    navigation->addWidget(m_nextButton);
    navigation->addStretch();
    navigation->addWidget(guidesCheck);

    auto *interior = new QWidget;
    auto *interiorLayout = new QVBoxLayout(interior);
    interiorLayout->addWidget(m_spreadView, 1);
    interiorLayout->addLayout(navigation);

    // --- Cover ---
    m_coverView = new CoverView(book, settings, imagesRootDir, m_layout->pageCount());
    auto *coverGuidesCheck = new QCheckBox(tr("Show trim, folds, safe area and barcode box"));
    coverGuidesCheck->setChecked(true);
    const PdfCoverExporter::Geometry geometry = PdfCoverExporter::geometry(settings, m_layout->pageCount());
    auto *coverInfo = new QLabel(tr("Spine: %1 mm. Whole sheet with bleed: %2 × %3 mm.")
                                     .arg(QString::number(PdfUnits::pointsToMm(geometry.spine), 'f', 1),
                                          QString::number(PdfUnits::pointsToMm(geometry.paper.width()), 'f', 1),
                                          QString::number(PdfUnits::pointsToMm(geometry.paper.height()), 'f', 1)));

    auto *coverBar = new QHBoxLayout;
    coverBar->addWidget(coverInfo);
    coverBar->addStretch();
    coverBar->addWidget(coverGuidesCheck);

    auto *coverPage = new QWidget;
    auto *coverLayout = new QVBoxLayout(coverPage);
    coverLayout->addWidget(m_coverView, 1);
    coverLayout->addLayout(coverBar);

    auto *tabs = new QTabWidget;
    tabs->addTab(interior, tr("Pages"));
    tabs->addTab(coverPage, tr("Cover"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(tabs, 1);
    mainLayout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_previousButton, &QPushButton::clicked, this, [this] { showSpread(m_spread - 1); });
    connect(m_nextButton, &QPushButton::clicked, this, [this] { showSpread(m_spread + 1); });
    connect(m_pageSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int page) {
        const int spread = spreadOfPage(page - 1);
        if (spread != m_spread)
            showSpread(spread);
    });
    connect(guidesCheck, &QCheckBox::toggled, m_spreadView, [this](bool checked) { m_spreadView->setShowGuides(checked); });
    connect(coverGuidesCheck, &QCheckBox::toggled, m_coverView, [this](bool checked) { m_coverView->setShowGuides(checked); });

    showSpread(0);
}

PdfPreviewDialog::~PdfPreviewDialog() = default;

int PdfPreviewDialog::spreadOfPage(int pageIndex)
{
    // Spread 0 is page 1 alone (index 0, a right-hand page); spread n is
    // pages 2n and 2n + 1, i.e. indexes 2n - 1 and 2n.
    return (pageIndex + 1) / 2;
}

int PdfPreviewDialog::spreadCount() const
{
    return spreadOfPage(m_layout->pageCount() - 1) + 1;
}

void PdfPreviewDialog::showSpread(int spread)
{
    m_spread = qBound(0, spread, spreadCount() - 1);
    const int left = m_spread == 0 ? -1 : 2 * m_spread - 1;
    const int right = 2 * m_spread;
    m_spreadView->setPages(left, right < m_layout->pageCount() ? right : -1);

    const QSignalBlocker blocker(m_pageSpin);
    m_pageSpin->setValue((left >= 0 ? left : right) + 1);
    m_previousButton->setEnabled(m_spread > 0);
    m_nextButton->setEnabled(m_spread < spreadCount() - 1);
}

void PdfPreviewDialog::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Right:
    case Qt::Key_PageDown:
        showSpread(m_spread + 1);
        return;
    case Qt::Key_Left:
    case Qt::Key_PageUp:
        showSpread(m_spread - 1);
        return;
    case Qt::Key_Home:
        showSpread(0);
        return;
    case Qt::Key_End:
        showSpread(spreadCount() - 1);
        return;
    default:
        QDialog::keyPressEvent(event);
    }
}
