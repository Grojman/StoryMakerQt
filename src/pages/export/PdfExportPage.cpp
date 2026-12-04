#include "PdfExportPage.h"

#include "PdfPreviewDialog.h"
#include "PreflightDialog.h"

#include "../../services/bookfileservice/BookFileService.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/hyphenator/Hyphenator.h"
#include "../../services/pdfexporter/PdfCoverExporter.h"
#include "../../services/pdfexporter/PdfExporter.h"
#include "../../services/pdfexporter/PdfLayout.h"
#include "../../services/pdfexporter/PrintPreflight.h"
#include "../../widgets/ImagePickerDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFont>
#include <QFontComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSize>
#include <QSpinBox>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace {

QLabel *makeNote(const QString &text)
{
    auto *note = new QLabel(text);
    note->setWordWrap(true);
    QFont font = note->font();
    font.setItalic(true);
    note->setFont(font);
    return note;
}

}

PdfExportPage::PdfExportPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_settings(session.settings().pdf())
{
    auto *scrollContent = new QWidget;
    auto *scrollLayout = new QVBoxLayout(scrollContent);

    auto *rowA = new QHBoxLayout;
    rowA->addWidget(makeFrontMatterGroup(), 1);
    rowA->addWidget(makePageSetupGroup(), 1);
    scrollLayout->addLayout(rowA);

    auto *rowB = new QHBoxLayout;
    rowB->addWidget(makeNumberingGroup(), 1);
    rowB->addWidget(makeTypographyGroup(), 1);
    scrollLayout->addLayout(rowB);

    auto *stylesRow = new QHBoxLayout;
    stylesRow->addWidget(makeStyleGroup(tr("Title Page"), &m_settings.titleStyle));
    stylesRow->addWidget(makeStyleGroup(tr("Chapter Headings"), &m_settings.headingStyle));
    stylesRow->addWidget(makeStyleGroup(tr("Body Text"), &m_settings.bodyStyle));
    scrollLayout->addLayout(stylesRow);

    auto *rowC = new QHBoxLayout;
    rowC->addWidget(makePrintingGroup(), 1);
    rowC->addWidget(makeCoverGroup(), 1);
    scrollLayout->addLayout(rowC);
    scrollLayout->addStretch();

    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(scrollContent);

    m_lastSavedLabel = new QLabel;
    m_lastSavedLabel->setWordWrap(true);

    auto *checkButton = new QPushButton(tr("Check for Printing..."));
    checkButton->setToolTip(tr("Look for things print shops commonly reject: page count, fonts, image "
                               "resolution, margins, spine width."));
    auto *previewButton = new QPushButton(tr("Preview..."));
    auto *generateButton = new QPushButton(tr("Generate PDF..."));
    QFont generateFont = generateButton->font();
    generateFont.setBold(true);
    generateButton->setFont(generateFont);

    auto *bottomLayout = new QHBoxLayout;
    bottomLayout->addWidget(m_lastSavedLabel, 1);
    bottomLayout->addWidget(checkButton);
    bottomLayout->addWidget(previewButton);
    bottomLayout->addWidget(generateButton);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(scrollArea, 1);
    mainLayout->addLayout(bottomLayout);

    connect(checkButton, &QPushButton::clicked, this, &PdfExportPage::onCheckClicked);
    connect(previewButton, &QPushButton::clicked, this, &PdfExportPage::onPreviewClicked);
    connect(generateButton, &QPushButton::clicked, this, &PdfExportPage::onGenerateClicked);

    refreshCoverButton();
    refreshImageButton(m_frontImageButton, m_settings.cover.frontImagePath);
    refreshImageButton(m_backImageButton, m_settings.cover.backImagePath);
    refreshEnabledState();

    m_lastSavedLabel->setText(m_settings.outputPath.isEmpty()
        ? tr("Not exported yet.")
        : tr("Last saved to: %1").arg(m_settings.outputPath));
}

// --- Control factories -----------------------------------------------------

QCheckBox *PdfExportPage::makeCheck(const QString &text, bool *field, const QString &toolTip)
{
    auto *check = new QCheckBox(text);
    check->setChecked(*field);
    if (!toolTip.isEmpty())
        check->setToolTip(toolTip);
    connect(check, &QCheckBox::toggled, this, [this, field](bool checked) {
        *field = checked;
        persistSettings();
        refreshEnabledState();
    });
    return check;
}

QDoubleSpinBox *PdfExportPage::makeMmSpin(double *field, double maximum, int decimals)
{
    auto *spin = new QDoubleSpinBox;
    spin->setDecimals(decimals);
    spin->setRange(0.0, maximum);
    spin->setSingleStep(decimals > 1 ? 0.01 : 0.5);
    spin->setSuffix(tr(" mm"));
    spin->setValue(*field);
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, field](double value) {
        *field = value;
        persistSettings();
    });
    return spin;
}

QToolButton *PdfExportPage::makeColorButton(QString *field)
{
    auto *button = new QToolButton;
    button->setFixedSize(40, 24);
    auto refresh = [button, field] {
        button->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid palette(mid);").arg(*field));
    };
    refresh();
    connect(button, &QToolButton::clicked, this, [this, field, refresh] {
        const QColor chosen = QColorDialog::getColor(QColor(*field), this, tr("Choose Color"));
        if (chosen.isValid()) {
            *field = chosen.name();
            refresh();
            persistSettings();
        }
    });
    return button;
}

// --- Groups ----------------------------------------------------------------

QWidget *PdfExportPage::makeFrontMatterGroup()
{
    auto *group = new QGroupBox(tr("Title Page and Front Matter"));

    auto *printCheck = makeCheck(tr("Print book layout"), &m_settings.printFrontMatter,
        tr("Start with a half-title page, a blank page, the title page and a copyright page instead of a cover "
           "page, and lay out part, dedication and epigraph pages the way printed books do."));

    m_coverButton = new QToolButton;
    m_coverButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_coverButton->setText(tr("Change Cover"));
    m_coverButton->setIconSize(QSize(70, 100));
    m_coverButton->setFixedSize(90, 130);
    m_coverButton->setToolTip(tr("Image for the first page of the PDF. Not used in print book layout: a printed "
                                 "book's cover is a separate file (see Print Cover)."));

    m_showCreationDateCheck = makeCheck(tr("Show creation date on cover"), &m_settings.showCreationDate);
    auto *tocCheck = makeCheck(tr("Include a table of contents"), &m_settings.appendIndex);

    auto *coverForm = new QVBoxLayout;
    coverForm->addWidget(m_showCreationDateCheck);
    coverForm->addWidget(tocCheck);
    coverForm->addWidget(makeNote(tr("Title, subtitle, author, and description come from Book Info under Settings.")));
    coverForm->addStretch();

    auto *coverRow = new QHBoxLayout;
    coverRow->addWidget(m_coverButton);
    coverRow->addLayout(coverForm, 1);

    // Copyright page
    m_frontMatterFields = new QGroupBox(tr("Copyright Page"));
    BookSettings::PdfFrontMatter &front = m_settings.frontMatter;
    auto bindLine = [this](QString *field, const QString &placeholder) {
        auto *edit = new QLineEdit(*field);
        edit->setPlaceholderText(placeholder);
        connect(edit, &QLineEdit::textEdited, this, [this, field](const QString &text) {
            *field = text;
            persistSettings();
        });
        return edit;
    };
    auto *noticeEdit = new QPlainTextEdit(front.copyrightNotice);
    noticeEdit->setPlaceholderText(tr("© %1 Author. All rights reserved.").arg(QDate::currentDate().year()));
    noticeEdit->setFixedHeight(noticeEdit->fontMetrics().lineSpacing() * 4 + 12);
    connect(noticeEdit, &QPlainTextEdit::textChanged, this, [this, noticeEdit] {
        m_settings.frontMatter.copyrightNotice = noticeEdit->toPlainText();
        persistSettings();
    });

    auto *frontForm = new QFormLayout(m_frontMatterFields);
    frontForm->addRow(tr("Copyright notice:"), noticeEdit);
    frontForm->addRow(tr("Edition:"), bindLine(&front.edition, tr("e.g. First edition: March 2027")));
    frontForm->addRow(tr("ISBN:"), bindLine(&front.isbn, tr("The print edition's own ISBN")));
    frontForm->addRow(tr("Legal deposit:"), bindLine(&front.legalDeposit, tr("If your country requires one")));
    frontForm->addRow(tr("Publisher:"), bindLine(&front.publisher, tr("Also shown at the foot of the title page")));

    auto *layout = new QVBoxLayout(group);
    layout->addWidget(printCheck);
    layout->addLayout(coverRow);
    layout->addWidget(m_frontMatterFields);
    layout->addStretch();

    connect(m_coverButton, &QToolButton::clicked, this, &PdfExportPage::onChangeCoverClicked);
    return group;
}

QWidget *PdfExportPage::makePageSetupGroup()
{
    auto *group = new QGroupBox(tr("Page Setup"));

    auto *formatCombo = new QComboBox;
    for (const QString &format : { QStringLiteral("A4"), QStringLiteral("Letter"), QStringLiteral("Legal"),
                                    QStringLiteral("A3"), QStringLiteral("A5"), QStringLiteral("B5"),
                                    QStringLiteral("Tabloid") }) {
        formatCombo->addItem(format, format);
    }
    formatCombo->addItem(tr("Custom size"), QStringLiteral("Custom"));
    formatCombo->setCurrentIndex(qMax(0, formatCombo->findData(m_settings.pageFormat)));

    auto *landscapeCheck = makeCheck(tr("Landscape"), &m_settings.horizontal);

    auto *widthSpin = makeMmSpin(&m_settings.customWidthMm, 1000.0);
    widthSpin->setMinimum(20.0);
    auto *heightSpin = makeMmSpin(&m_settings.customHeightMm, 1000.0);
    heightSpin->setMinimum(20.0);
    m_customSizeRow = new QWidget;
    auto *customLayout = new QHBoxLayout(m_customSizeRow);
    customLayout->setContentsMargins(0, 0, 0, 0);
    customLayout->addWidget(new QLabel(tr("Width:")));
    customLayout->addWidget(widthSpin);
    customLayout->addWidget(new QLabel(tr("Height:")));
    customLayout->addWidget(heightSpin);
    customLayout->addStretch();

    auto *sizeRow = new QHBoxLayout;
    sizeRow->addWidget(formatCombo);
    sizeRow->addWidget(landscapeCheck);
    sizeRow->addStretch();

    // Margins: stored in points, edited in millimetres.
    auto makeMarginSpin = [this](double *points) {
        auto *spin = new QDoubleSpinBox;
        spin->setDecimals(1);
        spin->setRange(0.0, 100.0);
        spin->setSingleStep(0.5);
        spin->setSuffix(tr(" mm"));
        spin->setValue(PdfUnits::pointsToMm(*points));
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, points](double mm) {
            *points = PdfUnits::mmToPoints(mm);
            persistSettings();
        });
        return spin;
    };
    m_marginLeftLabel = new QLabel;
    m_marginRightLabel = new QLabel;
    auto *marginsGrid = new QGridLayout;
    marginsGrid->addWidget(new QLabel(tr("Top:")), 0, 0);
    marginsGrid->addWidget(makeMarginSpin(&m_settings.margins.topPoints), 0, 1);
    marginsGrid->addWidget(new QLabel(tr("Bottom:")), 0, 2);
    marginsGrid->addWidget(makeMarginSpin(&m_settings.margins.bottomPoints), 0, 3);
    marginsGrid->addWidget(m_marginLeftLabel, 1, 0);
    marginsGrid->addWidget(makeMarginSpin(&m_settings.margins.leftPoints), 1, 1);
    marginsGrid->addWidget(m_marginRightLabel, 1, 2);
    marginsGrid->addWidget(makeMarginSpin(&m_settings.margins.rightPoints), 1, 3);

    auto *mirrorCheck = makeCheck(tr("Mirror margins on facing pages"), &m_settings.mirrorMargins,
        tr("Left becomes the inside margin (next to the spine) and right the outside one, swapped on "
           "left-hand pages. Printed books need a wider inside margin."));

    auto *bleedSpin = makeMmSpin(&m_settings.bleedMm, 10.0);
    bleedSpin->setToolTip(tr("Extra paper around each page that is trimmed off after printing. Printers usually "
                             "ask for 3 mm if anything reaches the page edge."));

    auto *indentSpin = new QDoubleSpinBox;
    indentSpin->setRange(0.0, 72.0);
    indentSpin->setSuffix(tr(" pt"));
    indentSpin->setValue(m_settings.firstLineIndentPoints);
    auto *spacingSpin = new QDoubleSpinBox;
    spacingSpin->setRange(0.0, 72.0);
    spacingSpin->setSuffix(tr(" pt"));
    spacingSpin->setValue(m_settings.paragraphSpacingPoints);

    auto *form = new QFormLayout;
    form->addRow(tr("Page size:"), sizeRow);
    form->addRow(QString(), m_customSizeRow);
    form->addRow(tr("Margins:"), marginsGrid);
    form->addRow(QString(), mirrorCheck);
    form->addRow(tr("Bleed:"), bleedSpin);
    form->addRow(tr("First-line indent:"), indentSpin);
    form->addRow(tr("Space between paragraphs:"), spacingSpin);

    auto *layout = new QVBoxLayout(group);
    layout->addLayout(form);
    layout->addStretch();

    connect(formatCombo, QOverload<int>::of(&QComboBox::activated), this, [this, formatCombo](int index) {
        m_settings.pageFormat = formatCombo->itemData(index).toString();
        persistSettings();
        refreshEnabledState();
    });
    connect(indentSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.firstLineIndentPoints = value;
        persistSettings();
    });
    connect(spacingSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.paragraphSpacingPoints = value;
        persistSettings();
    });

    return group;
}

QWidget *PdfExportPage::makeNumberingGroup()
{
    auto *group = new QGroupBox(tr("Page Numbers and Chapters"));

    auto *styleCombo = new QComboBox;
    for (auto style : { BookSettings::PdfPageNumberStyle::None, BookSettings::PdfPageNumberStyle::Number,
                        BookSettings::PdfPageNumberStyle::PageOfTotal, BookSettings::PdfPageNumberStyle::Dashed }) {
        styleCombo->addItem(pdfPageNumberStyleDisplayName(style), static_cast<int>(style));
    }
    styleCombo->setCurrentIndex(styleCombo->findData(static_cast<int>(m_settings.pageNumberStyle)));

    auto *positionCombo = new QComboBox;
    for (auto position : { BookSettings::PdfPageNumberPosition::BottomCenter,
                           BookSettings::PdfPageNumberPosition::BottomOutside,
                           BookSettings::PdfPageNumberPosition::TopOutside }) {
        positionCombo->addItem(pdfPageNumberPositionDisplayName(position), static_cast<int>(position));
    }
    positionCombo->setCurrentIndex(positionCombo->findData(static_cast<int>(m_settings.pageNumberPosition)));

    auto *headsCombo = new QComboBox;
    for (auto heads : { BookSettings::PdfRunningHeads::None, BookSettings::PdfRunningHeads::TitleAndChapter,
                        BookSettings::PdfRunningHeads::AuthorAndTitle }) {
        headsCombo->addItem(pdfRunningHeadsDisplayName(heads), static_cast<int>(heads));
    }
    headsCombo->setCurrentIndex(headsCombo->findData(static_cast<int>(m_settings.runningHeads)));
    headsCombo->setToolTip(tr("A line at the top of each text page: the first on left-hand pages, the second on "
                              "right-hand pages."));

    auto *hideOnOpeningCheck = makeCheck(tr("No page number on a chapter's first page"),
                                         &m_settings.hidePageNumberOnChapterOpening);
    auto *rightHandCheck = makeCheck(tr("Start chapters on a right-hand page"), &m_settings.chaptersStartOnRight,
                                     tr("Adds a blank page before a chapter when it would otherwise start on a "
                                        "left-hand page."));

    auto *padCombo = new QComboBox;
    padCombo->addItem(tr("No"), 1);
    padCombo->addItem(tr("To an even number"), 2);
    padCombo->addItem(tr("To a multiple of 4"), 4);
    for (const int multiple : { 8, 16, 32 })
        padCombo->addItem(tr("To a multiple of %1").arg(multiple), multiple);
    padCombo->setCurrentIndex(qMax(0, padCombo->findData(m_settings.padPageCountTo)));
    padCombo->setToolTip(tr("Adds blank pages at the end. Some printers need the page count to be even or a multiple of 4; books printed in signatures, a multiple of 16 or 32."));

    auto *dropSpin = makeMmSpin(&m_settings.chapterDropMm, 150.0);
    dropSpin->setToolTip(tr("Extra space above each chapter title -- printed books often start chapters a "
                            "third of the way down the page."));

    auto *form = new QFormLayout(group);
    form->addRow(tr("Page numbers:"), styleCombo);
    form->addRow(tr("Position:"), positionCombo);
    form->addRow(QString(), hideOnOpeningCheck);
    form->addRow(tr("Running heads:"), headsCombo);
    form->addRow(QString(), rightHandCheck);
    form->addRow(tr("Space above chapter titles:"), dropSpin);
    form->addRow(tr("Add blank pages at the end:"), padCombo);

    connect(styleCombo, QOverload<int>::of(&QComboBox::activated), this, [this, styleCombo](int index) {
        m_settings.pageNumberStyle = static_cast<BookSettings::PdfPageNumberStyle>(styleCombo->itemData(index).toInt());
        persistSettings();
    });
    connect(positionCombo, QOverload<int>::of(&QComboBox::activated), this, [this, positionCombo](int index) {
        m_settings.pageNumberPosition
            = static_cast<BookSettings::PdfPageNumberPosition>(positionCombo->itemData(index).toInt());
        persistSettings();
    });
    connect(headsCombo, QOverload<int>::of(&QComboBox::activated), this, [this, headsCombo](int index) {
        m_settings.runningHeads = static_cast<BookSettings::PdfRunningHeads>(headsCombo->itemData(index).toInt());
        persistSettings();
    });
    connect(padCombo, QOverload<int>::of(&QComboBox::activated), this, [this, padCombo](int index) {
        m_settings.padPageCountTo = padCombo->itemData(index).toInt();
        persistSettings();
    });

    return group;
}

QWidget *PdfExportPage::makeTypographyGroup()
{
    auto *group = new QGroupBox(tr("Typography"));

    m_hyphenateCheck = makeCheck(tr("Hyphenate"), &m_settings.hyphenate,
                                 tr("Breaks long words at the end of lines, so justified text doesn't open wide "
                                    "gaps between words."));
    m_hyphenationLanguageCombo = new QComboBox;
    const QVector<Hyphenator::Dictionary> dictionaries = Hyphenator::availableDictionaries();
    for (const Hyphenator::Dictionary &dictionary : dictionaries)
        m_hyphenationLanguageCombo->addItem(dictionary.displayName, dictionary.code);
    if (dictionaries.isEmpty()) {
        m_hyphenationLanguageCombo->addItem(tr("No hyphenation dictionaries found"), QString());
    } else {
        int index = m_hyphenationLanguageCombo->findData(m_settings.hyphenationLanguage);
        if (index < 0) {
            // Nothing chosen yet: default to the language of the app's
            // locale, or the first dictionary.
            const QString system = QLocale::system().name();
            index = m_hyphenationLanguageCombo->findData(system);
            if (index < 0)
                index = m_hyphenationLanguageCombo->findData(system.section(QLatin1Char('_'), 0, 0));
            index = qMax(0, index);
            m_settings.hyphenationLanguage = m_hyphenationLanguageCombo->itemData(index).toString();
        }
        m_hyphenationLanguageCombo->setCurrentIndex(index);
    }
    auto *hyphenRow = new QHBoxLayout;
    hyphenRow->addWidget(m_hyphenateCheck);
    hyphenRow->addWidget(m_hyphenationLanguageCombo, 1);

    auto *widowCheck = makeCheck(tr("Avoid widows and orphans"), &m_settings.widowOrphanControl,
                                 tr("Never leaves a paragraph's first or last line alone at the bottom or top of a "
                                    "page, and keeps headings and scene breaks with the text after them."));

    auto *sceneCombo = new QComboBox;
    sceneCombo->addItem(tr("Keep as written"), QString());
    for (const QString &mark : { QStringLiteral("* * *"), QStringLiteral("⁂"), QStringLiteral("❦"),
                                 QStringLiteral("~"), QStringLiteral("#") }) {
        sceneCombo->addItem(mark, mark);
    }
    sceneCombo->addItem(tr("Blank line"), QStringLiteral(" "));
    int sceneIndex = sceneCombo->findData(m_settings.sceneBreakMark);
    if (sceneIndex < 0) {
        sceneCombo->addItem(m_settings.sceneBreakMark, m_settings.sceneBreakMark);
        sceneIndex = sceneCombo->count() - 1;
    }
    sceneCombo->setCurrentIndex(sceneIndex);
    sceneCombo->setToolTip(tr("A paragraph that is only a scene-break mark (***, * * *, #, ---) is centered and "
                              "replaced with this."));

    auto *noIndentCheck = makeCheck(tr("No indent after headings and scene breaks"), &m_settings.noIndentAfterBreaks);

    auto *openingCombo = new QComboBox;
    for (auto opening : { BookSettings::PdfChapterOpening::Plain, BookSettings::PdfChapterOpening::DropCap,
                          BookSettings::PdfChapterOpening::SmallCaps }) {
        openingCombo->addItem(pdfChapterOpeningDisplayName(opening), static_cast<int>(opening));
    }
    openingCombo->setCurrentIndex(openingCombo->findData(static_cast<int>(m_settings.chapterOpening)));
    openingCombo->setToolTip(tr("How the first paragraph of each chapter, prologue, foreword and afterword opens."));

    m_dropCapLinesSpin = new QSpinBox;
    m_dropCapLinesSpin->setRange(2, 6);
    m_dropCapLinesSpin->setSuffix(tr(" lines"));
    m_dropCapLinesSpin->setValue(qBound(2, m_settings.dropCapLines, 6));
    auto *openingRow = new QHBoxLayout;
    openingRow->addWidget(openingCombo, 1);
    openingRow->addWidget(m_dropCapLinesSpin);

    auto *form = new QFormLayout(group);
    form->addRow(QString(), hyphenRow);
    form->addRow(QString(), widowCheck);
    form->addRow(tr("Scene breaks:"), sceneCombo);
    form->addRow(QString(), noIndentCheck);
    form->addRow(tr("Chapter opening:"), openingRow);

    connect(m_hyphenationLanguageCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        m_settings.hyphenationLanguage = m_hyphenationLanguageCombo->itemData(index).toString();
        persistSettings();
    });
    connect(sceneCombo, QOverload<int>::of(&QComboBox::activated), this, [this, sceneCombo](int index) {
        m_settings.sceneBreakMark = sceneCombo->itemData(index).toString();
        persistSettings();
    });
    connect(openingCombo, QOverload<int>::of(&QComboBox::activated), this, [this, openingCombo](int index) {
        m_settings.chapterOpening = static_cast<BookSettings::PdfChapterOpening>(openingCombo->itemData(index).toInt());
        persistSettings();
        refreshEnabledState();
    });
    connect(m_dropCapLinesSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        m_settings.dropCapLines = value;
        persistSettings();
    });

    return group;
}

QWidget *PdfExportPage::makePrintingGroup()
{
    auto *group = new QGroupBox(tr("Printing"));

    auto *x4Check = makeCheck(tr("PDF/X-4 (print standard)"), &m_settings.pdfX4,
                              tr("Writes the PDF/X-4 print-exchange format. Ask your printer which PDF version "
                                 "they want."));
    auto *grayscaleCheck = makeCheck(tr("Black-and-white interior"), &m_settings.grayscale,
                                     tr("Writes every color as grey, for books printed in black and white."));

    auto *minPagesSpin = new QSpinBox;
    minPagesSpin->setRange(0, 2000);
    minPagesSpin->setSpecialValueText(tr("Don't check"));
    minPagesSpin->setValue(m_settings.minimumPageCount);
    minPagesSpin->setToolTip(tr("The fewest pages your printer accepts for the chosen paper and binding."));

    auto *minDpiSpin = new QSpinBox;
    minDpiSpin->setRange(72, 1200);
    minDpiSpin->setSuffix(tr(" dpi"));
    minDpiSpin->setValue(m_settings.minimumImageDpi);

    auto *form = new QFormLayout(group);
    form->addRow(QString(), x4Check);
    form->addRow(QString(), grayscaleCheck);
    form->addRow(tr("Printer's minimum page count:"), minPagesSpin);
    form->addRow(tr("Minimum image resolution:"), minDpiSpin);
    form->addRow(QString(), makeNote(tr("\"Check for Printing\" compares the book against these and other "
                                        "common print-shop requirements.")));

    connect(minPagesSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        m_settings.minimumPageCount = value;
        persistSettings();
    });
    connect(minDpiSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        m_settings.minimumImageDpi = value;
        persistSettings();
    });

    return group;
}

QWidget *PdfExportPage::makeCoverGroup()
{
    auto *group = new QGroupBox(tr("Print Cover"));
    BookSettings::PdfCoverSettings &cover = m_settings.cover;

    auto makeImageButton = [](const QString &text) {
        auto *button = new QToolButton;
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setText(text);
        button->setIconSize(QSize(60, 85));
        button->setFixedSize(90, 115);
        return button;
    };
    m_frontImageButton = makeImageButton(tr("Front"));
    m_frontImageButton->setToolTip(tr("Front cover image. Without one, the book's own cover image is used; "
                                      "without that either, the title as text."));
    m_backImageButton = makeImageButton(tr("Back"));
    auto *clearFront = new QPushButton(tr("Clear"));
    auto *clearBack = new QPushButton(tr("Clear"));

    auto *imagesGrid = new QGridLayout;
    imagesGrid->addWidget(m_frontImageButton, 0, 0);
    imagesGrid->addWidget(m_backImageButton, 0, 1);
    imagesGrid->addWidget(clearFront, 1, 0);
    imagesGrid->addWidget(clearBack, 1, 1);

    auto *colorsRow = new QHBoxLayout;
    colorsRow->addWidget(new QLabel(tr("Background:")));
    colorsRow->addWidget(makeColorButton(&cover.backgroundColor));
    colorsRow->addWidget(new QLabel(tr("Text:")));
    colorsRow->addWidget(makeColorButton(&cover.textColor));
    colorsRow->addStretch();

    auto *backTextCheck = makeCheck(tr("Blurb on the back cover"), &cover.showBackText);
    auto *spineTextCheck = makeCheck(tr("Title and author on the spine"), &cover.showSpineText);
    m_spineDirectionCombo = new QComboBox;
    m_spineDirectionCombo->addItem(tr("Top to bottom"), true);
    m_spineDirectionCombo->addItem(tr("Bottom to top"), false);
    m_spineDirectionCombo->setCurrentIndex(cover.spineTopToBottom ? 0 : 1);
    auto *spineRow = new QHBoxLayout;
    spineRow->addWidget(spineTextCheck);
    spineRow->addWidget(m_spineDirectionCombo);
    spineRow->addStretch();

    auto *spineSpin = makeMmSpin(&cover.spineWidthMm, 100.0);
    spineSpin->setSpecialValueText(tr("From page count"));
    spineSpin->setToolTip(tr("Your printer's cover calculator gives the exact spine width for your page count "
                             "and paper; type it here."));
    auto *thicknessSpin = makeMmSpin(&cover.paperThicknessMm, 1.0, 3);
    thicknessSpin->setMinimum(0.01);
    thicknessSpin->setToolTip(tr("One sheet is two pages. About 0.1 mm for 80 g/m² paper; cream and bulky paper "
                                 "is thicker."));
    auto *minSpineSpin = makeMmSpin(&cover.minSpineTextWidthMm, 30.0);
    auto *coverBleedSpin = makeMmSpin(&cover.bleedMm, 10.0);
    auto *barcodeCheck = makeCheck(tr("Keep a white box for the barcode"), &cover.reserveBarcodeArea,
                                   tr("50 × 30 mm at the bottom of the back cover, near the spine."));
    auto *coverDpiSpin = new QSpinBox;
    coverDpiSpin->setRange(72, 1200);
    coverDpiSpin->setSuffix(tr(" dpi"));
    coverDpiSpin->setValue(cover.minimumImageDpi);

    auto *generateCoverButton = new QPushButton(tr("Generate Cover PDF..."));

    auto *form = new QFormLayout;
    form->addRow(tr("Colors:"), colorsRow);
    form->addRow(QString(), backTextCheck);
    form->addRow(QString(), spineRow);
    form->addRow(tr("Spine width:"), spineSpin);
    form->addRow(tr("Paper thickness per sheet:"), thicknessSpin);
    form->addRow(tr("Narrowest spine with text:"), minSpineSpin);
    form->addRow(tr("Cover bleed:"), coverBleedSpin);
    form->addRow(QString(), barcodeCheck);
    form->addRow(tr("Minimum image resolution:"), coverDpiSpin);

    auto *top = new QHBoxLayout;
    top->addLayout(imagesGrid);
    top->addLayout(form, 1);

    auto *layout = new QVBoxLayout(group);
    layout->addWidget(makeNote(tr("Back cover, spine and front cover on one sheet, the way print shops ask for "
                                  "it. Each side is the interior's page size.")));
    layout->addLayout(top);
    layout->addWidget(generateCoverButton, 0, Qt::AlignRight);

    auto pickImage = [this](QString *field, QToolButton *button) {
        const auto chosen = ImagePickerDialog::getImage(this, imagesRootDir(), *field);
        if (!chosen)
            return;
        *field = *chosen;
        persistSettings();
        refreshImageButton(button, *field);
    };
    connect(m_frontImageButton, &QToolButton::clicked, this,
            [this, pickImage] { pickImage(&m_settings.cover.frontImagePath, m_frontImageButton); });
    connect(m_backImageButton, &QToolButton::clicked, this,
            [this, pickImage] { pickImage(&m_settings.cover.backImagePath, m_backImageButton); });
    connect(clearFront, &QPushButton::clicked, this, [this] {
        m_settings.cover.frontImagePath.clear();
        persistSettings();
        refreshImageButton(m_frontImageButton, QString());
    });
    connect(clearBack, &QPushButton::clicked, this, [this] {
        m_settings.cover.backImagePath.clear();
        persistSettings();
        refreshImageButton(m_backImageButton, QString());
    });
    connect(m_spineDirectionCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        m_settings.cover.spineTopToBottom = m_spineDirectionCombo->itemData(index).toBool();
        persistSettings();
    });
    connect(coverDpiSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        m_settings.cover.minimumImageDpi = value;
        persistSettings();
    });
    connect(generateCoverButton, &QPushButton::clicked, this, &PdfExportPage::onGenerateCoverClicked);

    return group;
}

QWidget *PdfExportPage::makeStyleGroup(const QString &title, BookSettings::PdfTextStyle *style)
{
    auto *group = new QGroupBox(title);

    auto *fontCombo = new QFontComboBox;
    fontCombo->setCurrentFont(QFont(style->fontFamily.section(QLatin1Char(','), 0, 0).trimmed()));

    auto *sizeSpin = new QSpinBox;
    sizeSpin->setRange(6, 72);
    sizeSpin->setSuffix(tr(" pt"));
    sizeSpin->setValue(style->fontPointSize);

    auto *colorButton = makeColorButton(&style->color);

    auto *alignCombo = new QComboBox;
    alignCombo->addItem(tr("Left"), QStringLiteral("left"));
    alignCombo->addItem(tr("Center"), QStringLiteral("center"));
    alignCombo->addItem(tr("Right"), QStringLiteral("right"));
    alignCombo->addItem(tr("Justify"), QStringLiteral("justify"));
    alignCombo->setCurrentIndex(alignCombo->findData(style->textAlign));

    auto *boldCheck = makeCheck(tr("Bold"), &style->bold);
    auto *italicCheck = makeCheck(tr("Italic"), &style->italic);

    auto *boldItalicRow = new QHBoxLayout;
    boldItalicRow->addWidget(boldCheck);
    boldItalicRow->addWidget(italicCheck);
    boldItalicRow->addStretch();

    auto *form = new QFormLayout(group);
    form->addRow(tr("Font:"), fontCombo);
    form->addRow(tr("Size:"), sizeSpin);
    form->addRow(tr("Color:"), colorButton);
    form->addRow(tr("Align:"), alignCombo);
    form->addRow(QString(), boldItalicRow);

    connect(fontCombo, &QFontComboBox::currentFontChanged, this, [this, style](const QFont &font) {
        style->fontFamily = font.family();
        persistSettings();
    });
    connect(sizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, style](int value) {
        style->fontPointSize = value;
        persistSettings();
    });
    connect(alignCombo, QOverload<int>::of(&QComboBox::activated), this, [this, style, alignCombo](int index) {
        style->textAlign = alignCombo->itemData(index).toString();
        persistSettings();
    });

    return group;
}

// --- State -----------------------------------------------------------------

void PdfExportPage::persistSettings()
{
    m_session.settings().setPdf(m_settings);
    m_session.markDirty();
}

void PdfExportPage::refreshEnabledState()
{
    const bool print = m_settings.printFrontMatter;
    m_coverButton->setEnabled(!print);
    m_showCreationDateCheck->setEnabled(!print);
    m_frontMatterFields->setVisible(print);

    m_customSizeRow->setVisible(m_settings.pageFormat == QStringLiteral("Custom"));

    m_marginLeftLabel->setText(m_settings.mirrorMargins ? tr("Inside:") : tr("Left:"));
    m_marginRightLabel->setText(m_settings.mirrorMargins ? tr("Outside:") : tr("Right:"));

    const bool haveDictionaries = !m_hyphenationLanguageCombo->itemData(0).toString().isEmpty();
    m_hyphenateCheck->setEnabled(haveDictionaries || m_settings.hyphenate);
    m_hyphenationLanguageCombo->setEnabled(haveDictionaries && m_settings.hyphenate);

    m_dropCapLinesSpin->setVisible(m_settings.chapterOpening == BookSettings::PdfChapterOpening::DropCap);
    m_spineDirectionCombo->setEnabled(m_settings.cover.showSpineText);
}

QString PdfExportPage::imagesRootDir() const
{
    return m_session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kImagesDirName);
}

void PdfExportPage::refreshImageButton(QToolButton *button, const QString &path)
{
    if (path.isEmpty()) {
        button->setIcon(QIcon());
        return;
    }
    const QPixmap pixmap(imagesRootDir() + QLatin1Char('/') + path);
    button->setIcon(pixmap.isNull() ? QIcon() : QIcon(pixmap));
}

void PdfExportPage::refreshCoverButton()
{
    refreshImageButton(m_coverButton, m_settings.coverPath);
}

void PdfExportPage::onChangeCoverClicked()
{
    const auto chosen = ImagePickerDialog::getImage(this, imagesRootDir(), m_settings.coverPath);
    if (!chosen)
        return;

    m_settings.coverPath = *chosen;
    persistSettings();
    refreshCoverButton();
}

// --- Actions ---------------------------------------------------------------

std::unique_ptr<PdfLayout> PdfExportPage::buildLayout()
{
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto layout = std::make_unique<PdfLayout>(m_session.book(), m_settings, imagesRootDir());
    QString error;
    const bool ok = layout->build(&error);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::warning(this, tr("PDF Layout Failed"),
                             error.isEmpty() ? tr("The book could not be laid out with these settings.") : error);
        return nullptr;
    }
    return layout;
}

void PdfExportPage::onCheckClicked()
{
    const auto layout = buildLayout();
    if (!layout)
        return;
    QVector<PrintPreflight::Issue> issues = PrintPreflight::checkInterior(m_session.book(), m_settings, *layout);
    const QVector<PrintPreflight::Issue> coverIssues
        = PrintPreflight::checkCover(m_session.book(), m_settings, imagesRootDir(), layout->pageCount());
    for (const PrintPreflight::Issue &issue : coverIssues) {
        PrintPreflight::Issue prefixed = issue;
        prefixed.message = tr("Cover: %1").arg(issue.message);
        issues.append(prefixed);
    }
    PreflightDialog::showIssues(this, tr("Check for Printing (%n page(s))", nullptr, layout->pageCount()), issues);
}

void PdfExportPage::onPreviewClicked()
{
    auto layout = buildLayout();
    if (!layout)
        return;
    PdfPreviewDialog dialog(m_session.book(), m_settings, imagesRootDir(), std::move(layout), this);
    dialog.exec();
}

void PdfExportPage::onGenerateClicked()
{
    const auto layout = buildLayout();
    if (!layout)
        return;
    if (!PreflightDialog::confirmIssues(this, tr("Check for Printing"),
                                        PrintPreflight::checkInterior(m_session.book(), m_settings, *layout),
                                        tr("Generate Anyway"))) {
        return;
    }

    // Always re-prompts, every click -- never generates silently to a
    // remembered path (same reasoning as ExportPage).
    const QString defaultPath = m_settings.outputPath.isEmpty()
        ? m_session.book().title() + QStringLiteral(".pdf")
        : m_settings.outputPath;

    const QString path = QFileDialog::getSaveFileName(this, tr("Save PDF As"), defaultPath, tr("PDF Files (*.pdf)"));
    if (path.isEmpty())
        return;

    m_settings.outputPath = path;
    persistSettings();

    QProgressDialog progress(tr("Generating PDF..."), tr("Cancel"), 0, 1, this);
    progress.setWindowTitle(tr("Generating PDF"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setMinimumDuration(0);
    progress.setValue(0);

    bool userCancelled = false;
    QString errorMessage;
    const bool ok = PdfExporter::generate(*layout, m_session.book(), m_settings, path, &errorMessage,
        [&progress, &userCancelled](int done, int total) {
            progress.setMaximum(total);
            progress.setValue(done);
            QCoreApplication::processEvents();
            if (progress.wasCanceled()) {
                userCancelled = true;
                return false;
            }
            return true;
        });

    progress.close();

    if (ok) {
        m_lastSavedLabel->setText(tr("Last saved to: %1").arg(path));
        // Try to open the finished PDF with the OS default viewer, and only
        // bother the user with a dialog if *that* step fails.
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
            QMessageBox::information(this, tr("PDF Generated"),
                tr("The PDF file was generated successfully at:\n%1\n\n"
                   "However, it could not be opened automatically -- you may need to open it yourself.").arg(path));
        }
    } else if (userCancelled) {
        QMessageBox::information(this, tr("PDF Generation Cancelled"), tr("PDF generation was cancelled."));
    } else {
        QMessageBox::warning(this, tr("PDF Generation Failed"),
            errorMessage.isEmpty() ? tr("An unexpected error occurred while generating the PDF.") : errorMessage);
    }
}

void PdfExportPage::onGenerateCoverClicked()
{
    // The spine's width depends on the interior's page count.
    const auto layout = buildLayout();
    if (!layout)
        return;
    const int pages = layout->pageCount();
    if (!PreflightDialog::confirmIssues(this, tr("Check Cover for Printing"),
                                        PrintPreflight::checkCover(m_session.book(), m_settings, imagesRootDir(), pages),
                                        tr("Generate Anyway"))) {
        return;
    }

    const QString defaultPath = m_settings.cover.outputPath.isEmpty()
        ? tr("%1 - cover.pdf").arg(m_session.book().title())
        : m_settings.cover.outputPath;
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Cover PDF As"), defaultPath,
                                                      tr("PDF Files (*.pdf)"));
    if (path.isEmpty())
        return;

    m_settings.cover.outputPath = path;
    persistSettings();

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString errorMessage;
    const bool ok = PdfCoverExporter::generate(m_session.book(), m_settings, imagesRootDir(), pages, path, &errorMessage);
    QApplication::restoreOverrideCursor();

    if (ok) {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
            QMessageBox::information(this, tr("Cover PDF Generated"),
                tr("The cover PDF was generated at:\n%1").arg(path));
        }
    } else {
        QMessageBox::warning(this, tr("Cover PDF Generation Failed"),
            errorMessage.isEmpty() ? tr("An unexpected error occurred while generating the cover PDF.") : errorMessage);
    }
}
