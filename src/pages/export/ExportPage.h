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

// Export tab: everything BookSettings::EpubSettings has, end to end --
// cover image, book-level metadata (language/publisher/ISBN/rights;
// title/author/description come from Book itself, see Book Info under
// Settings, not duplicated here), page layout (margins, line height,
// paragraph spacing, first-line indent, table of contents on/off), and
// font/size/color/alignment for the title page, chapter headings, and body
// text -- plus the "Generate EPUB" action itself (EpubExporter::
// generate()).
//
// Originally a category inside SettingsPage (ExportPanel); promoted to its
// own top-level tab once it grew into a full settings-plus-generation
// workflow in its own right, with its own icon (assets/icons/export.svg,
// the first icon this app has needed that didn't already exist for some
// other section) -- see GroupID::ExportEpub.
//
// Every settings control here writes straight through to BookSettings on
// change, same immediate-persist behavior as the rest of this app; there
// is no separate "Save Settings" step. "Generate EPUB" is different: it
// always re-prompts for a save location via QFileDialog on every click --
// nothing here is ever generated silently to a remembered path -- and
// shows a modal progress dialog while EpubExporter::generate() runs,
// wired to that class's cancellation-aware progress callback so the
// author can back out of a long export instead of just waiting it out.
// Every way the process can end -- success, cancellation, or an actual
// failure -- gets its own explicit dialog; nothing fails silently.
class ExportPage : public QWidget
{
    Q_OBJECT

public:
    explicit ExportPage(BookSession &session, QWidget *parent = nullptr);

private slots:
    void onChangeCoverClicked();
    void onGenerateClicked();
    void onExportWordClicked();

private:
    QWidget *makeMetadataGroup();
    QWidget *makeLayoutGroup();
    // Builds one titled group of font/size/color/align/bold/italic
    // controls bound to *style (a member of m_settings), persisting the
    // whole EpubSettings on every change -- shared by the title/heading/
    // body sections since they're identical apart from which style they
    // edit.
    QWidget *makeStyleGroup(const QString &title, BookSettings::EpubTextStyle *style);
    void persistSettings();
    void refreshCoverButton();
    QString imagesRootDir() const;

    BookSession &m_session;
    BookSettings::EpubSettings m_settings;

    QToolButton *m_coverButton = nullptr;
    QLineEdit *m_languageEdit = nullptr;
    QLineEdit *m_publisherEdit = nullptr;
    QLineEdit *m_isbnEdit = nullptr;
    QLineEdit *m_rightsEdit = nullptr;
    QCheckBox *m_appendIndexCheck = nullptr;

    QDoubleSpinBox *m_marginTopSpin = nullptr;
    QDoubleSpinBox *m_marginBottomSpin = nullptr;
    QDoubleSpinBox *m_marginLeftSpin = nullptr;
    QDoubleSpinBox *m_marginRightSpin = nullptr;
    QDoubleSpinBox *m_lineHeightSpin = nullptr;
    QDoubleSpinBox *m_paragraphSpacingSpin = nullptr;
    QDoubleSpinBox *m_firstLineIndentSpin = nullptr;

    QLabel *m_lastSavedLabel = nullptr;
};
