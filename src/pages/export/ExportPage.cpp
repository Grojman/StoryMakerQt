#include "ExportPage.h"

#include "../../services/bookfileservice/BookFileService.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/docxexporter/DocxExporter.h"
#include "../../services/epubexporter/EpubExporter.h"
#include "../../widgets/ImagePickerDialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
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
#include <QUuid>
#include <QVBoxLayout>

ExportPage::ExportPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_settings(session.settings().epub())
{
    // A book's EPUB identity (dc:identifier) needs to stay stable across
    // exports -- see BookSettings::EpubSettings::identifierUuid's own doc
    // comment -- so one is minted here, once, the first time this page is
    // ever opened for a book that doesn't have one yet, rather than
    // leaving that to EpubExporter (which only has a same-call fallback,
    // not persistence).
    if (m_settings.isbn.isEmpty() && m_settings.identifierUuid.isEmpty()) {
        m_settings.identifierUuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
        persistSettings();
    }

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

    auto *generateButton = new QPushButton(tr("Generate EPUB..."));
    QFont generateFont = generateButton->font();
    generateFont.setBold(true);
    generateButton->setFont(generateFont);

    // A manuscript for an agent or editor rather than a finished book: none
    // of this page's settings apply to it (see DocxExporter), so it is just
    // a button.
    auto *wordButton = new QPushButton(tr("Export Word Manuscript..."));
    wordButton->setToolTip(tr("A .docx in standard manuscript format, for sending to agents and editors"));

    auto *bottomLayout = new QHBoxLayout;
    bottomLayout->addWidget(m_lastSavedLabel, 1);
    bottomLayout->addWidget(wordButton);
    bottomLayout->addWidget(generateButton);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(scrollArea, 1);
    mainLayout->addLayout(bottomLayout);

    connect(generateButton, &QPushButton::clicked, this, &ExportPage::onGenerateClicked);
    connect(wordButton, &QPushButton::clicked, this, &ExportPage::onExportWordClicked);

    refreshCoverButton();

    m_lastSavedLabel->setText(m_settings.outputPath.isEmpty()
        ? tr("Not exported yet.")
        : tr("Last saved to: %1").arg(m_settings.outputPath));
}

QWidget *ExportPage::makeMetadataGroup()
{
    auto *group = new QGroupBox(tr("Cover && Metadata"));

    m_coverButton = new QToolButton;
    m_coverButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_coverButton->setText(tr("Change Cover"));
    m_coverButton->setIconSize(QSize(70, 100));
    m_coverButton->setFixedSize(90, 130);

    m_languageEdit = new QLineEdit(m_settings.language);
    m_languageEdit->setPlaceholderText(tr("e.g. en, es"));
    m_languageEdit->setMaximumWidth(80);

    m_publisherEdit = new QLineEdit(m_settings.publisher);
    m_isbnEdit = new QLineEdit(m_settings.isbn);
    m_isbnEdit->setPlaceholderText(tr("Optional -- a UUID is used if left blank"));
    m_rightsEdit = new QLineEdit(m_settings.rights);
    m_rightsEdit->setPlaceholderText(tr("e.g. © 2026 Jane Doe. All rights reserved."));

    m_appendIndexCheck = new QCheckBox(tr("Include a table of contents"));
    m_appendIndexCheck->setChecked(m_settings.appendIndex);

    auto *note = new QLabel(tr("Title, author, and description come from Book Info under Settings."));
    note->setWordWrap(true);
    QFont noteFont = note->font();
    noteFont.setItalic(true);
    note->setFont(noteFont);

    auto *form = new QFormLayout;
    form->addRow(tr("Language:"), m_languageEdit);
    form->addRow(tr("Publisher:"), m_publisherEdit);
    form->addRow(tr("ISBN:"), m_isbnEdit);
    form->addRow(tr("Rights:"), m_rightsEdit);
    form->addRow(QString(), m_appendIndexCheck);
    form->addRow(QString(), note);

    auto *layout = new QHBoxLayout(group);
    layout->addWidget(m_coverButton);
    layout->addLayout(form, 1);

    connect(m_coverButton, &QToolButton::clicked, this, &ExportPage::onChangeCoverClicked);
    connect(m_languageEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        m_settings.language = text;
        persistSettings();
    });
    connect(m_publisherEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        m_settings.publisher = text;
        persistSettings();
    });
    connect(m_isbnEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        m_settings.isbn = text;
        persistSettings();
    });
    connect(m_rightsEdit, &QLineEdit::textEdited, this, [this](const QString &text) {
        m_settings.rights = text;
        persistSettings();
    });
    connect(m_appendIndexCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_settings.appendIndex = checked;
        persistSettings();
    });

    return group;
}

QWidget *ExportPage::makeLayoutGroup()
{
    auto *group = new QGroupBox(tr("Page Layout"));

    auto makeMarginSpin = [this](double initial, auto onChanged) {
        auto *spin = new QDoubleSpinBox;
        spin->setRange(0.0, 40.0);
        spin->setSuffix(QStringLiteral("%"));
        spin->setValue(initial);
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, onChanged);
        return spin;
    };

    m_marginTopSpin = makeMarginSpin(m_settings.margins.topPercent, [this](double value) {
        m_settings.margins.topPercent = value;
        persistSettings();
    });
    m_marginBottomSpin = makeMarginSpin(m_settings.margins.bottomPercent, [this](double value) {
        m_settings.margins.bottomPercent = value;
        persistSettings();
    });
    m_marginLeftSpin = makeMarginSpin(m_settings.margins.leftPercent, [this](double value) {
        m_settings.margins.leftPercent = value;
        persistSettings();
    });
    m_marginRightSpin = makeMarginSpin(m_settings.margins.rightPercent, [this](double value) {
        m_settings.margins.rightPercent = value;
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

    m_lineHeightSpin = new QDoubleSpinBox;
    m_lineHeightSpin->setRange(1.0, 3.0);
    m_lineHeightSpin->setSingleStep(0.1);
    m_lineHeightSpin->setValue(m_settings.lineHeight);

    m_paragraphSpacingSpin = new QDoubleSpinBox;
    m_paragraphSpacingSpin->setRange(0.0, 3.0);
    m_paragraphSpacingSpin->setSingleStep(0.25);
    m_paragraphSpacingSpin->setSuffix(tr(" em"));
    m_paragraphSpacingSpin->setValue(m_settings.paragraphSpacingEm);

    m_firstLineIndentSpin = new QDoubleSpinBox;
    m_firstLineIndentSpin->setRange(0.0, 6.0);
    m_firstLineIndentSpin->setSingleStep(0.25);
    m_firstLineIndentSpin->setSuffix(tr(" em"));
    m_firstLineIndentSpin->setValue(m_settings.firstLineIndentEm);

    auto *spacingForm = new QFormLayout;
    spacingForm->addRow(tr("Line spacing:"), m_lineHeightSpin);
    spacingForm->addRow(tr("Space between paragraphs:"), m_paragraphSpacingSpin);
    spacingForm->addRow(tr("First-line indent:"), m_firstLineIndentSpin);

    auto *layout = new QVBoxLayout(group);
    layout->addWidget(new QLabel(tr("Margins (page padding):")));
    layout->addLayout(marginsGrid);
    layout->addLayout(spacingForm);

    connect(m_lineHeightSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.lineHeight = value;
        persistSettings();
    });
    connect(m_paragraphSpacingSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.paragraphSpacingEm = value;
        persistSettings();
    });
    connect(m_firstLineIndentSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_settings.firstLineIndentEm = value;
        persistSettings();
    });

    return group;
}

QWidget *ExportPage::makeStyleGroup(const QString &title, BookSettings::EpubTextStyle *style)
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

void ExportPage::persistSettings()
{
    m_session.settings().setEpub(m_settings);
    m_session.markDirty();
}

QString ExportPage::imagesRootDir() const
{
    return m_session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kImagesDirName);
}

void ExportPage::refreshCoverButton()
{
    if (m_settings.coverPath.isEmpty()) {
        m_coverButton->setIcon(QIcon());
        return;
    }

    const QPixmap pixmap(imagesRootDir() + QLatin1Char('/') + m_settings.coverPath);
    m_coverButton->setIcon(pixmap.isNull() ? QIcon() : QIcon(pixmap));
}

void ExportPage::onChangeCoverClicked()
{
    const auto chosen = ImagePickerDialog::getImage(this, imagesRootDir(), m_settings.coverPath);
    if (!chosen)
        return;

    m_settings.coverPath = *chosen;
    persistSettings();
    refreshCoverButton();
}

void ExportPage::onExportWordClicked()
{
    // Next to wherever the EPUB last went, if anywhere; always re-prompts,
    // same as onGenerateClicked().
    const QString baseName = m_session.book().title() + QStringLiteral(".docx");
    const QString defaultPath = m_settings.outputPath.isEmpty()
        ? baseName
        : QFileInfo(m_settings.outputPath).absolutePath() + QLatin1Char('/') + baseName;

    QString path = QFileDialog::getSaveFileName(this, tr("Save Word Manuscript As"), defaultPath,
                                                tr("Word Documents (*.docx)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".docx"), Qt::CaseInsensitive))
        path += QStringLiteral(".docx");

    QString errorMessage;
    if (DocxExporter::generate(m_session.book(), m_session.totalWordCount(), path, &errorMessage)) {
        QMessageBox::information(this, tr("Word Manuscript Exported"),
            tr("The Word manuscript was saved at:\n%1").arg(path));
    } else {
        QMessageBox::warning(this, tr("Word Export Failed"),
            errorMessage.isEmpty() ? tr("An unexpected error occurred while writing the Word document.") : errorMessage);
    }
}

void ExportPage::onGenerateClicked()
{
    // Always re-prompts, every click -- never generates silently to a
    // remembered path (see class doc comment). m_settings.outputPath is
    // only ever used as this dialog's own starting suggestion.
    const QString defaultPath = m_settings.outputPath.isEmpty()
        ? m_session.book().title() + QStringLiteral(".epub")
        : m_settings.outputPath;

    const QString path = QFileDialog::getSaveFileName(this, tr("Save EPUB As"), defaultPath, tr("EPUB Files (*.epub)"));
    if (path.isEmpty())
        return;

    m_settings.outputPath = path;
    persistSettings();

    QProgressDialog progress(tr("Generating EPUB..."), tr("Cancel"), 0, 1, this);
    progress.setWindowTitle(tr("Generating EPUB"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setMinimumDuration(0);
    progress.setValue(0);

    bool userCancelled = false;
    QString errorMessage;
    const bool ok = EpubExporter::generate(m_session.book(), m_settings, imagesRootDir(), path, &errorMessage,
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
        QMessageBox::information(this, tr("EPUB Generated"),
            tr("The EPUB file was generated successfully at:\n%1").arg(path));
    } else if (userCancelled) {
        QMessageBox::information(this, tr("EPUB Generation Cancelled"), tr("EPUB generation was cancelled."));
    } else {
        QMessageBox::warning(this, tr("EPUB Generation Failed"),
            errorMessage.isEmpty() ? tr("An unexpected error occurred while generating the EPUB.") : errorMessage);
    }
}
