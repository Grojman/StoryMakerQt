#pragma once

#include "../../services/booksettings/BookSettings.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QToolButton;

class BookSession;

// PDF export tab: everything BookSettings::PdfSettings has -- cover image,
// page setup (format/orientation/margins), first-line indent, paragraph
// spacing, table of contents on/off, footer page-number style, and font/
// size/color/alignment for the title page, chapter headings, and body text
// -- plus the "Generate PDF" action (PdfExporter::generate()).
//
// Almost identical in structure to ExportPage (the EPUB tab) -- same
// "settings write straight through on change, Generate always re-prompts
// for a save location" design -- with two differences specific to a fixed-
// page-size, non-reflowable format: page format/orientation/margins are
// real controls here (meaningless for EPUB), and there is no line-height
// control (EPUB's CSS line-height has no PdfSettings equivalent -- Qt's
// text layout uses the font's own natural line spacing). The other
// difference is behavioral, not a settings one: on success, this page
// tries to open the generated PDF with the OS's default viewer
// (QDesktopServices::openUrl()) and tells the user if that specific step
// fails, separately from a generation failure -- EPUB readers are not
// assumed to have one universal "just open it" association the way PDF
// viewers are, so ExportPage does not do this.
class PdfExportPage : public QWidget
{
    Q_OBJECT

public:
    explicit PdfExportPage(BookSession &session, QWidget *parent = nullptr);

private slots:
    void onChangeCoverClicked();
    void onGenerateClicked();

private:
    QWidget *makeMetadataGroup();
    QWidget *makeLayoutGroup();
    // Builds one titled group of font/size/color/align/bold/italic
    // controls bound to *style (a member of m_settings), persisting the
    // whole PdfSettings on every change -- shared by the title/heading/
    // body sections, same idiom as ExportPage::makeStyleGroup().
    QWidget *makeStyleGroup(const QString &title, BookSettings::PdfTextStyle *style);
    void persistSettings();
    void refreshCoverButton();
    QString imagesRootDir() const;

    BookSession &m_session;
    BookSettings::PdfSettings m_settings;

    QToolButton *m_coverButton = nullptr;
    QCheckBox *m_showCreationDateCheck = nullptr;
    QCheckBox *m_appendIndexCheck = nullptr;
    QComboBox *m_pageNumberStyleCombo = nullptr;

    QComboBox *m_pageFormatCombo = nullptr;
    QCheckBox *m_horizontalCheck = nullptr;
    QDoubleSpinBox *m_marginTopSpin = nullptr;
    QDoubleSpinBox *m_marginBottomSpin = nullptr;
    QDoubleSpinBox *m_marginLeftSpin = nullptr;
    QDoubleSpinBox *m_marginRightSpin = nullptr;
    QDoubleSpinBox *m_firstLineIndentSpin = nullptr;
    QDoubleSpinBox *m_paragraphSpacingSpin = nullptr;

    QLabel *m_lastSavedLabel = nullptr;
};
