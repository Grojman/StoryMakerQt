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
class Location;

// Locations tab: Book::locations() as a list on the left, a form on the
// right editing the selected Location's fields directly. A deliberate,
// near-exact copy of CharactersPage (see its own doc comment) -- Location is
// a plain BookElement like Character (see BookItem.h), no review workflow/
// state, same image-picker/tags/data pattern. The only real difference is
// content shape: Location has a single Description field where Character
// has three (Description/Personality/Objectives) -- everything else,
// including reusing ImagePickerDialog unchanged, stays identical on purpose.
class LocationsPage : public QWidget
{
    Q_OBJECT

public:
    explicit LocationsPage(BookSession &session, QWidget *parent = nullptr);

    // Selects the entry with this id -- how a book-wide search result lands
    // here.
    void selectById(int id);

protected:
    // See CharactersPage::showEvent()'s identical reasoning -- re-derives
    // m_templateCombo, which SettingsPage's Templates category can change
    // while this page sits idle in the background.
    void showEvent(QShowEvent *event) override;

private slots:
    void onAddLocationClicked();
    void onContextMenuRequested(const QPoint &pos);
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onNameEdited(const QString &text);
    void onChangeImageClicked();
    void onNewTagEntered();
    void onTagClicked(QListWidgetItem *item);
    void onAddDataClicked();
    void onApplyTemplateSelected(int index);
    void onDescriptionChanged();

private:
    void refreshList();
    Location *findLocationById(int id);
    void updateListItemText(QListWidgetItem *listItem, const Location *location);
    void loadEditorFor(Location *location);
    void refreshTags(const Location *location);
    void refreshData(const Location *location);
    void addDataRow(int locationId, int entryId, const QString &key, const QString &value);
    void refreshTemplateCombo();
    QString imagesRootDir() const;
    void refreshImageButton(const Location *location);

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

    // Id of the location currently loaded into the editor pane, -1 if none.
    // Never resolved into a stored Location* -- see CharactersPage.h's
    // m_editingId for why (QVector reallocation on add/remove).
    int m_editingId = -1;
};
