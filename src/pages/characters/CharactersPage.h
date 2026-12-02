#pragma once

#include <QWidget>

class QComboBox;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QToolButton;
class QTextEdit;
class QVBoxLayout;

class BookSession;
class Character;

// Characters tab: Book::characters() as a list on the left (add/delete,
// mirroring BookContentPage's list), a form on the right editing the
// selected Character's fields directly. Unlike Chapter/Interstitial,
// Character is a plain BookElement (see BookItem.h) -- no per-file storage,
// no review workflow/state, so this page has neither a "Create Review"
// action nor a state badge; every field just writes straight into the
// in-memory Character and calls BookSession::markDirty(), same as
// BookContentPage's non-review edits.
//
// The image button opens ImagePickerDialog against the book's shared images
// folder (BookFileService::kImagesDirName) and stores the path it returns
// via Character::setImagePath().
class CharactersPage : public QWidget
{
    Q_OBJECT

public:
    explicit CharactersPage(BookSession &session, QWidget *parent = nullptr);

    // Selects the entry with this id -- how a book-wide search result lands
    // here.
    void selectById(int id);

protected:
    // Refreshes m_templateCombo -- SettingsPage's Templates category can
    // add/rename/delete character templates while this page sits idle in
    // the background (it is constructed once and never torn down between
    // navigations), so its list needs re-deriving each time this page
    // becomes visible again, same reasoning as ChronologyPage's showEvent().
    void showEvent(QShowEvent *event) override;

private slots:
    void onAddCharacterClicked();
    void onContextMenuRequested(const QPoint &pos);
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onNameEdited(const QString &text);
    void onChangeImageClicked();
    void onNewTagEntered();
    void onTagClicked(QListWidgetItem *item);
    void onAddDataClicked();
    void onApplyTemplateSelected(int index);
    void onDescriptionChanged();
    void onPersonalityChanged();
    void onObjectivesChanged();

private:
    void refreshList();
    Character *findCharacterById(int id);
    void updateListItemText(QListWidgetItem *listItem, const Character *character);
    // Points the whole editor pane at character (or clears/disables it for
    // nullptr). Blocks every editor-side widget's signals while loading so
    // this never itself counts as a user edit -- same discipline as
    // BookContentPage::loadEditorFor().
    void loadEditorFor(Character *character);
    void refreshTags(const Character *character);
    void refreshData(const Character *character);
    // One key/value/delete row in the data-entries list, wired to write
    // back into character->data() (via id, looked up fresh -- see
    // CharactersPage.h's discussion of why m_editingId is never cached as
    // a raw pointer) on every edit.
    void addDataRow(int characterId, int entryId, const QString &key, const QString &value);
    void refreshTemplateCombo();
    QString imagesRootDir() const;
    void refreshImageButton(const Character *character);

    BookSession &m_session;

    QListWidget *m_list = nullptr;
    // Narrows m_list to entries whose name or any tag contains the text.
    QLineEdit *m_filterEdit = nullptr;
    void applyFilter();
    QWidget *m_editorPane = nullptr;

    QToolButton *m_imageButton = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QListWidget *m_tagsList = nullptr;
    QLineEdit *m_newTagEdit = nullptr;

    QWidget *m_dataContainer = nullptr;
    QVBoxLayout *m_dataLayout = nullptr;
    QComboBox *m_templateCombo = nullptr;

    QTextEdit *m_descriptionEdit = nullptr;
    QTextEdit *m_personalityEdit = nullptr;
    QTextEdit *m_objectivesEdit = nullptr;

    // Id of the character currently loaded into the editor pane, -1 if none.
    // Never resolved into a stored Character* -- Book::characters() is a
    // QVector, so adding/removing entries can reallocate and invalidate any
    // pointer held across such a call. Every slot re-resolves via
    // findCharacterById(m_editingId) instead.
    int m_editingId = -1;
};
