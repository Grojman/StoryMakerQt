#pragma once

#include "SettingsSearchEntry.h"

#include <QVector>
#include <QWidget>

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QVBoxLayout;

class BookSession;
class FieldTemplate;

// One half of Settings > Templates: a named list of key/default-value
// pairs (see FieldTemplate) the author defines once here and then applies,
// from CharactersPage or LocationsPage, to instantly add all of them as
// new custom fields on whichever character/location is being edited there.
// Kind selects which of Book::characterTemplates()/locationTemplates()
// this instance manages -- the two are edited identically (same list +
// name + field-rows editor layout as CharactersPage's own "Details"
// section, reused here for the same key/value shape), so one class covers
// both rather than duplicating this UI twice.
class FieldTemplateEditor : public QWidget
{
    Q_OBJECT

public:
    enum class Kind { Character, Location };

    explicit FieldTemplateEditor(BookSession &session, Kind kind, QWidget *parent = nullptr);

    QVector<SettingsSearchEntry> searchEntries() const;

private slots:
    void onAddTemplateClicked();
    void onContextMenuRequested(const QPoint &pos);
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onNameEdited(const QString &text);
    void onAddFieldClicked();

private:
    QVector<FieldTemplate> &templates();
    int allocateId() const;
    void refreshList();
    FieldTemplate *findById(int id);
    void loadEditorFor(FieldTemplate *tmpl);
    void refreshFields(const FieldTemplate *tmpl);
    void addFieldRow(const QString &key, const QString &defaultValue);
    // Rebuilds the currently-edited template's whole fields() list by
    // reading every row currently in m_fieldsLayout, in order -- simpler
    // and more robust than tracking each row's index through adds/removes
    // individually (see TemplateField's own doc comment on why it has no
    // id to key an incremental update off of).
    void commitFieldRows();

    BookSession &m_session;
    Kind m_kind;

    QListWidget *m_list = nullptr;
    QWidget *m_editorPane = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QVBoxLayout *m_fieldsLayout = nullptr;

    // Id of the template currently loaded into the editor pane, -1 if
    // none. Never resolved into a stored FieldTemplate*, same reallocation
    // hazard as every other *Page's m_editingId (see CharactersPage.h).
    int m_editingId = -1;
};
