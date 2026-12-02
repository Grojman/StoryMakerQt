#pragma once

#include "SettingsSearchEntry.h"

#include <QVector>
#include <QWidget>

class QCheckBox;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QSpinBox;
class QStackedWidget;

class AppearancePanel;
class AppSettings;
class BookInfoPanel;
class BookSession;
class LanguageManager;
class ThemeManager;

// Settings tab: everything that customizes the program itself (as opposed
// to book content), organized as a simple category list on the left --
// Appearance, Fonts, Language, Autosave, Templates, Book Info -- with the selected
// category's panel on the right (a deliberately plain, "System Preferences"
// -style shell, per the request that drove this page's design: menus
// should stay simple even though what is inside them is not), plus a
// search box above both that can jump straight to any individual setting
// across every category without the user having to guess which one it
// lives in. EPUB export used to be a category here (ExportPanel) but grew
// into its own top-level tab -- see ExportPage/GroupID::ExportEpub -- so it no
// longer appears in this list.
//
// Fonts and Autosave are small enough (two/three widgets each) to build
// inline here as private helper methods rather than earning their own
// *Panel class/file the way Appearance/Templates/Book Info did -- see
// makeFontsPanel()/makeAutosavePanel(). Templates itself is just a
// QTabWidget wrapping two FieldTemplateEditor instances (Character/
// Location), also built inline (see makeTemplatesPanel()).
//
// The search index (m_searchIndex) is built once at construction from
// every panel's own searchEntries() -- see SettingsSearchEntry.h. Typing
// in the search box filters a results list live; picking a result switches
// to that entry's category and focuses its widget.
class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPage(BookSession &session, AppSettings &appSettings, ThemeManager &themeManager,
                           LanguageManager &languageManager, QWidget *parent = nullptr);

signals:
    // Emitted when the user picks a new language and confirms restarting
    // right away in the follow-up prompt -- bubbled up through BookWorkspace
    // to MainWindow::restartApplication(), the only thing with enough
    // context (the open book's path, the save/discard/cancel prompt) to
    // actually relaunch. See makeLanguagePanel().
    void restartRequested();

private slots:
    void onCategoryChanged(int row);
    void onSearchTextChanged(const QString &text);
    void onSearchResultActivated(QListWidgetItem *item);

private:
    // SettingsSearchEntry plus which category (m_stack index) it belongs
    // to -- panels themselves have no notion of that, only SettingsPage
    // does, once it has assembled them all via addCategory().
    struct IndexedSearchEntry
    {
        SettingsSearchEntry entry;
        int categoryIndex = 0;
    };

    QWidget *makeFontsPanel();
    QWidget *makeLanguagePanel(LanguageManager &languageManager);
    QWidget *makeAutosavePanel();
    QWidget *makeTemplatesPanel();
    // Adds `panel` as a new category: a row in m_categoryList labeled
    // `label`, a page in m_stack, and (if `panel` has one -- Fonts/
    // Autosave don't) its searchEntries() folded into m_searchIndex.
    void addCategory(const QString &label, QWidget *panel, QVector<SettingsSearchEntry> entries = {});

    BookSession &m_session;
    AppSettings &m_appSettings;

    QLineEdit *m_searchEdit = nullptr;
    QListWidget *m_searchResults = nullptr;

    QListWidget *m_categoryList = nullptr;
    QStackedWidget *m_stack = nullptr;

    QVector<IndexedSearchEntry> m_searchIndex;
};
