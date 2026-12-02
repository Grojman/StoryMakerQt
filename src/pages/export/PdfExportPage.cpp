#include "PdfExportPage.h"

#include "../../services/bookfileservice/BookFileService.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/pdfexporter/PdfExporter.h"
#include "../../widgets/ImagePickerDialog.h"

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
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSize>
#include <QSpinBox>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

PdfExportPage::PdfExportPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_settings(session.settings().pdf())
{
    auto *scrollContent = new QWidget;
    auto *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->addWidget(makeMetadataGroup());
    scrollLayout->addWidget(makeLayoutGroup());

    auto *stylesRow = new QHBoxLayout;
    stylesRow->addWidget(makeStyleGroup(tr("Title Page"), &m_settings.titleStyle));
    stylesRow->addWidget(makeStyleGroup(tr("Chapter Headings"), &m_settings.headingStyle));
    stylesRow->addWidget(makeStyleGroup(tr("Body Text"), &m_settings.bodyStyle));
    scrollLayout->addLayout(stylesRow);
    scrollLayout->addStretch();

    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(scrollContent);

    m_lastSavedLabel = new QLabel;
    m_lastSavedLabel->setWordWrap(true);

    auto *generateButton = new QPushButton(tr("Generate PDF..."));
    QFont generateFont = generateButton->font();
    generateFont.setBold(true);
    generateButton->setFont(generateFont);

    auto *bottomLayout = new QHBoxLayout;
    bottomLayout->addWidget(m_lastSavedLabel, 1);
    bottomLayout->addWidget(generateButton);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(scrollArea, 1);
    mainLayout->addLayout(bottomLayout);

    connect(generateButton, &QPushButton::clicked, this, &PdfExportPage::onGenerateClicked);

    refreshCoverButton();

    m_lastSavedLabel->setText(m_settings.outputPath.isEmpty()
        ? tr("Not exported yet.")
        : tr("Last saved to: %1").arg(m_settings.outputPath));
}

QWidget *PdfExportPage::makeMetadataGroup()
{
    auto *group = new QGroupBox(tr("Cover"));

    m_coverButton = new QToolButton;
    m_coverButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_coverButton->setText(tr("Change Cover"));
    m_coverButton->setIconSize(QSize(70, 100));
    m_coverButton->setFixedSize(90, 130);

    m_showCreationDateCheck = new QCheckBox(tr("Show creation date on cover"));
    m_showCreationDateCheck->setChecked(m_settings.showCreationDate);

    m_appendIndexCheck = new QCheckBox(tr("Include a table of contents"));
    m_appendIndexCheck->setChecked(m_settings.appendIndex);

    m_pageNumberStyleCombo = new QComboBox;
    for (auto style : { BookSettings::PdfPageNumberStyle::None, BookSettings::PdfPageNumberStyle::Number,
                         BookSettings::PdfPageNumberStyle::PageOfTotal, BookSettings::PdfPageNumberStyle::Dashed }) {
        m_pageNumberStyleCombo->addItem(pdfPageNumberStyleDisplayName(style), static_cast<int>(style));
    }
    m_pageNumberStyleCombo->setCurrentIndex(m_pageNumberStyleCombo->findData(static_cast<int>(m_settings.pageNumberStyle)));

    auto *note = new QLabel(tr("Title, author, and description come from Book Info under Settings."));
    note->setWordWrap(true);
    QFont noteFont = note->font();
    noteFont.setItalic(true);
    note->setFont(noteFont);

    auto *form = new QFormLayout;
    form->addRow(QString(), m_showCreationDateCheck);
    form->addRow(QString(), m_appendIndexCheck);
    form->addRow(tr("Page numbers:"), m_pageNumberStyleCombo);
    form->addRow(QString(), note);

    auto *layout = new QHBoxLayout(group);
    layout->addWidget(m_coverButton);
    layout->addLayout(form, 1);

    connect(m_coverButton, &QToolButton::clicked, this, &PdfExportPage::onChangeCoverClicked);
    connect(m_showCreationDateCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_settings.showCreationDate = checked;
        persistSettings();
    });
    connect(m_appendIndexCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_settings.appendIndex = checked;
        persistSettings();
    });
    connect(m_pageNumberStyleCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        m_settings.pageNumberStyle = static_cast<BookSettings::PdfPageNumberStyle>(m_pageNumberStyleCombo->itemData(index).toInt());
        persistSettings();
    });

    return group;
}

QWidget *PdfExportPage::makeLayoutGroup()
{
    auto *group = new QGroupBox(tr("Page Setup"));

    m_pageFormatCombo = new QComboBox;
    for (const QString &format : { QStringLiteral("A4"), QStringLiteral("Letter"), QStringLiteral("Legal"),
                                    QStringLiteral("A3"), QStringLiteral("A5"), QStringLiteral("B5"), QStringLiteral("Tabloid") }) {
        m_pageFormatCombo->addItem(format);
    }
    m_pageFormatCombo->setCurrentText(m_settings.pageFormat);

    m_horizontalCheck = new QCheckBox(tr("Landscape orientation"));
    m_horizontalCheck->setChecked(m_settings.horizontal);

    auto *pageRow = new QHBoxLayout;
    pageRow->addWidget(new QLabel(tr("Page size:")));
    pageRow->addWidget(m_pageFormatCombo);
    pageRow->addWidget(m_horizontalCheck);
    pageRow->addStretch();

    auto makeMarginSpin = [this](double initial, auto onChanged) {
        auto *spin = new QDoubleSpinBox;
        spin->setRange(0.0, 200.0);
        spin->setSuffix(tr(" pt"));
        spin->setValue(initial);
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, onChanged);
        return spin;
    };

    m_marginTopSpin = makeMarginSpin(m_settings.margins.topPoints, [this](double value) {
        m_settings.margins.topPoints = value;
        persistSettings();
    });
    m_marginBottomSpin = makeMarginSpin(m_settings.margins.bottomPoints, [this](double value) {
        m_settings.margins.bottomPoints = value;
        persistSettings();
    });
    m_marginLeftSpin = makeMarginSpin(m_settings.margins.leftPoints, [this](double value) {
        m_settings.margins.leftPoints = value;
        persistSettings();
    });
    m_marginRightSpin = makeMarginSpin(m_settings.margins.rightPoints, [this](double value) {
        m_settings.margins.rightPoints = value;
        persistSettings();
    });

    auto *marginsGrid = new QGridLayout;
    marginsGrid->addWidget(new QLabel(tr("Top:")), 0, 0);
    marginsGrid->addWidget(m_marginTopSpin, 0, 1);
    marginsGrid->addWidget(new QLabel(tr("Bottom:")), 0, 2);
    marginsGrid->addWidget(m_marginBottomSpin, 0, 3);
    marginsGrid->addWidget(new QLabel(tr("Left:")), 1, 0);
    marginsGrid->addWidget(m_marginLeftSpin, 1, 1);
    marginsGrid->addWidget(new QLabel(tr("Right:")), 1, 2);
    marginsGrid->addWidget(m_marginRightSpin, 1, 3);

    m_firstLineIndentSpin = new QDoubleSpinBox;
    m_firstLineIndentSpin->setRange(0.0, 72.0);
    m_firstLineIndentSpin->setSuffix(tr(" pt"));
    m_firstLineIndentSpin->setValue(m_settings.firstLineIndentPoints);

    m_paragraphSpacingSpin = new QDoubleSpinBox;
    m_paragraphSpacingSpin->setRange(0.0, 72.0);
    m_paragraphSpacingSpin->setSuffix(tr(" pt"));
    m_paragraphSpacingSpin->setValue(m_settings.paragraphSpacingPoints);

    auto *spacingForm = new QFormLayout;
    spacingForm->addRow(tr("First-line indent:"), m_firstLineIndentSpin);
    spacingForm->addRow(tr("Space between paragraphs:"), m_paragraphSpacingSpin);

    auto *layout = new QVBoxLayout(group);
    layout->addLayout(pageRow);
    layout->addWidget(new QLabel(tr("Margins:")));
    layout->addLayout(marginsGrid);
    layout->addLayout(spacingForm);

    connect(m_pageFormatCombo, &QComboBox::currentTextChanged, this, [this](const QString &text) {
        m_settings.pageFormat = text;
        persistSettings();
    });
    connect(m_horizontalCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_settings.horizontal = checked;
        persistSettings();
    });
    connect(m_firstLineIndentSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.firstLineIndentPoints = value;
        persistSettings();
    });
    connect(m_paragraphSpacingSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.paragraphSpacingPoints = value;
        persistSettings();
    });

    return group;
}

QWidget *PdfExportPage::makeStyleGroup(const QString &title, BookSettings::PdfTextStyle *style)
{
    auto *group = new QGroupBox(title);

    auto *fontCombo = new QFontComboBox;
    fontCombo->setCurrentFont(QFont(style->fontFamily));

    auto *sizeSpin = new QSpinBox;
    sizeSpin->setRange(6, 72);
    sizeSpin->setSuffix(tr(" pt"));
    sizeSpin->setValue(style->fontPointSize);

    auto *colorButton = new QToolButton;
    colorButton->setFixedSize(40, 24);
    auto refreshColorButton = [colorButton, style] {
        colorButton->setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid palette(mid);").arg(style->color));
    };
    refreshColorButton();

    auto *alignCombo = new QComboBox;
    alignCombo->addItem(tr("Left"), QStringLiteral("left"));
    alignCombo->addItem(tr("Center"), QStringLiteral("center"));
    alignCombo->addItem(tr("Right"), QStringLiteral("right"));
    alignCombo->addItem(tr("Justify"), QStringLiteral("justify"));
    alignCombo->setCurrentIndex(alignCombo->findData(style->textAlign));

    auto *boldCheck = new QCheckBox(tr("Bold"));
    boldCheck->setChecked(style->bold);
    auto *italicCheck = new QCheckBox(tr("Italic"));
    italicCheck->setChecked(style->italic);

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
    connect(colorButton, &QToolButton::clicked, this, [this, style, refreshColorButton] {
        const QColor chosen = QColorDialog::getColor(QColor(style->color), this, tr("Choose Color"));
        if (chosen.isValid()) {
            style->color = chosen.name();
            refreshColorButton();
            persistSettings();
        }
    });
    connect(alignCombo, QOverload<int>::of(&QComboBox::activated), this, [this, style, alignCombo](int index) {
        style->textAlign = alignCombo->itemData(index).toString();
        persistSettings();
    });
    connect(boldCheck, &QCheckBox::toggled, this, [this, style](bool checked) {
        style->bold = checked;
        persistSettings();
    });
    connect(italicCheck, &QCheckBox::toggled, this, [this, style](bool checked) {
        style->italic = checked;
        persistSettings();
    });

    return group;
}

void PdfExportPage::persistSettings()
{
    m_session.settings().setPdf(m_settings);
    m_session.markDirty();
}

QString PdfExportPage::imagesRootDir() const
{
    return m_session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kImagesDirName);
}

void PdfExportPage::refreshCoverButton()
{
    if (m_settings.coverPath.isEmpty()) {
        m_coverButton->setIcon(QIcon());
        return;
    }

    const QPixmap pixmap(imagesRootDir() + QLatin1Char('/') + m_settings.coverPath);
    m_coverButton->setIcon(pixmap.isNull() ? QIcon() : QIcon(pixmap));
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

void PdfExportPage::onGenerateClicked()
{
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
    const bool ok = PdfExporter::generate(m_session.book(), m_settings, imagesRootDir(), path, &errorMessage,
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
        // Mirrors the C# app's behavior exactly: try to open the finished
        // PDF with the OS default viewer, and only bother the user with a
        // dialog if *that* specific step fails -- generation itself
        // already succeeded, so there is nothing else to confirm if the
        // viewer opens.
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
