#pragma once

#include "../../services/booksettings/BookSettings.h"

#include <QWidget>

#include <memory>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QSpinBox;
class QToolButton;

class BookSession;
class PdfLayout;

// PDF export tab: everything BookSettings::PdfSettings has, plus the
// actions that use it -- "Check for Printing" (PrintPreflight), "Preview"
// (PdfPreviewDialog), "Generate PDF" (PdfExporter) and, in the Print Cover
// group, "Generate Cover PDF" (PdfCoverExporter).
//
// Settings write straight through on every change, and Generate always
// re-prompts for a save location -- the same design as ExportPage (the
// EPUB tab). Before writing either PDF, the matching PrintPreflight check
// runs and, if it finds a likely problem, offers to stop. On success, the
// interior PDF is opened with the OS's default viewer
// (QDesktopServices::openUrl()), and the user is told only if that step
// fails.
//
// Sizes a print shop states in millimetres (page size, margins, bleed,
// spine) are edited in millimetres; margins are still stored in points
// (PdfMargins), so existing books keep their values. Indent and paragraph
// spacing stay in points, the usual typographic unit.
class PdfExportPage : public QWidget
{
    Q_OBJECT

public:
    explicit PdfExportPage(BookSession &session, QWidget *parent = nullptr);

private slots:
    void onChangeCoverClicked();
    void onCheckClicked();
    void onPreviewClicked();
    void onGenerateClicked();
    void onGenerateCoverClicked();

private:
    QWidget *makeFrontMatterGroup();
    QWidget *makePageSetupGroup();
    QWidget *makeNumberingGroup();
    QWidget *makeTypographyGroup();
    QWidget *makePrintingGroup();
    QWidget *makeCoverGroup();
    // Builds one titled group of font/size/color/align/bold/italic
    // controls bound to *style (a member of m_settings), persisting the
    // whole PdfSettings on every change -- shared by the title/heading/
    // body sections, same idiom as ExportPage::makeStyleGroup().
    QWidget *makeStyleGroup(const QString &title, BookSettings::PdfTextStyle *style);

    // Small factories for controls bound to a field of m_settings.
    QCheckBox *makeCheck(const QString &text, bool *field, const QString &toolTip = QString());
    QDoubleSpinBox *makeMmSpin(double *field, double maximum, int decimals = 1);
    QToolButton *makeColorButton(QString *field);

    void persistSettings();
    void refreshEnabledState();
    void refreshCoverButton();
    void refreshImageButton(QToolButton *button, const QString &path);
    QString imagesRootDir() const;

    // Lays the book out with the current settings, with a wait cursor;
    // null (after telling the user why) if the settings leave no room.
    std::unique_ptr<PdfLayout> buildLayout();

    BookSession &m_session;
    BookSettings::PdfSettings m_settings;

    QToolButton *m_coverButton = nullptr;
    QCheckBox *m_showCreationDateCheck = nullptr;
    QGroupBox *m_frontMatterFields = nullptr;

    QWidget *m_customSizeRow = nullptr;
    QLabel *m_marginLeftLabel = nullptr;
    QLabel *m_marginRightLabel = nullptr;

    QComboBox *m_hyphenationLanguageCombo = nullptr;
    QCheckBox *m_hyphenateCheck = nullptr;
    QSpinBox *m_dropCapLinesSpin = nullptr;

    QToolButton *m_frontImageButton = nullptr;
    QToolButton *m_backImageButton = nullptr;
    QComboBox *m_spineDirectionCombo = nullptr;

    QLabel *m_lastSavedLabel = nullptr;
};
