#include "CharactersPage.h"

#include "../../models/DataEntry.h"
#include "../../models/items/Character.h"
#include "../../models/items/FieldTemplate.h"
#include "../../services/bookfileservice/BookFileService.h"
#include "../../services/booksession/BookSession.h"
#include "../../widgets/ImagePickerDialog.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QComboBox>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSize>
#include <QSplitter>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Builds one "<bold label> / QTextEdit" section, shared by the Description/
// Personality/Objectives fields -- same rich-text-via-markdown editing
// surface as BookContentPage's chapter content editor (see docs/decisions.md).
QWidget *makeTextSection(const QString &title, QTextEdit *&editorOut)
{
    auto *label = new QLabel(title);
    QFont font = label->font();
    font.setBold(true);
    label->setFont(font);

    editorOut = new QTextEdit;
    editorOut->setAcceptRichText(true);
    editorOut->setMinimumHeight(120);
    installRichTextShortcuts(editorOut);

    auto *layout = new QVBoxLayout;
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(label);
    layout->addWidget(editorOut);

    auto *section = new QWidget;
    section->setLayout(layout);
    return section;
}

}

CharactersPage::CharactersPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    auto *addButton = new QToolButton;
    addButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));
    addButton->setToolTip(tr("Add Character"));

    m_filterEdit = new QLineEdit;
    m_filterEdit->setPlaceholderText(tr("Filter by name or tag"));
    m_filterEdit->setClearButtonEnabled(true);

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->addWidget(m_filterEdit, 1);
    toolbarLayout->addWidget(addButton);

    m_list = new QListWidget;
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *listLayout = new QVBoxLayout;
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->addLayout(toolbarLayout);
    listLayout->addWidget(m_list, 1);
    auto *listPane = new QWidget;
    listPane->setLayout(listLayout);

    // --- Editor pane: image + name + tags header, key/value "Details"
    // entries, then the three prose fields. No state badge, no "Create
    // Review" -- see CharactersPage.h on why those are Chapter-only. ---
    m_imageButton = new QToolButton;
    m_imageButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_imageButton->setText(tr("Change Image"));
    m_imageButton->setIconSize(QSize(140, 160));
    m_imageButton->setFixedSize(160, 200);

    m_nameEdit = new QLineEdit;
    m_nameEdit->setPlaceholderText(tr("Character name"));
    QFont nameFont = m_nameEdit->font();
    nameFont.setBold(true);
    nameFont.setPointSize(nameFont.pointSize() + 4);
    m_nameEdit->setFont(nameFont);

    m_tagsList = new QListWidget;
    m_tagsList->setViewMode(QListWidget::IconMode);
    m_tagsList->setResizeMode(QListWidget::Adjust);
    m_tagsList->setWrapping(true);
    m_tagsList->setMovement(QListWidget::Static);
    m_tagsList->setSelectionMode(QAbstractItemView::NoSelection);
    m_tagsList->setMaximumHeight(90);
    m_tagsList->setToolTip(tr("Click a tag to remove it"));

    m_newTagEdit = new QLineEdit;
    m_newTagEdit->setPlaceholderText(tr("Add tag and press Enter"));

    auto *tagsLayout = new QVBoxLayout;
    tagsLayout->setContentsMargins(0, 0, 0, 0);
    tagsLayout->addWidget(m_tagsList);
    tagsLayout->addWidget(m_newTagEdit);

    auto *headerRightLayout = new QVBoxLayout;
    headerRightLayout->addWidget(m_nameEdit);
    headerRightLayout->addLayout(tagsLayout);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->addWidget(m_imageButton);
    headerLayout->addLayout(headerRightLayout, 1);

    auto *dataLabel = new QLabel(tr("Details"));
    QFont sectionFont = dataLabel->font();
    sectionFont.setBold(true);
    dataLabel->setFont(sectionFont);

    auto *addDataButton = new QPushButton(tr("Add Field"));

    m_templateCombo = new QComboBox;
    m_templateCombo->setToolTip(tr("Apply a field template (set up in Settings > Templates)"));

    auto *dataHeaderLayout = new QHBoxLayout;
    dataHeaderLayout->addWidget(dataLabel);
    dataHeaderLayout->addStretch();
    dataHeaderLayout->addWidget(m_templateCombo);
    dataHeaderLayout->addWidget(addDataButton);

    m_dataContainer = new QWidget;
    m_dataLayout = new QVBoxLayout(m_dataContainer);
    m_dataLayout->setContentsMargins(0, 0, 0, 0);

    QWidget *descriptionSection = makeTextSection(tr("Description"), m_descriptionEdit);
    QWidget *personalitySection = makeTextSection(tr("Personality"), m_personalityEdit);
    QWidget *objectivesSection = makeTextSection(tr("Objectives"), m_objectivesEdit);

    auto *editorLayout = new QVBoxLayout;
    editorLayout->addLayout(headerLayout);
    editorLayout->addLayout(dataHeaderLayout);
    editorLayout->addWidget(m_dataContainer);
    editorLayout->addWidget(descriptionSection);
    editorLayout->addWidget(personalitySection);
    editorLayout->addWidget(objectivesSection);

    m_editorPane = new QWidget;
    m_editorPane->setLayout(editorLayout);
    m_editorPane->setEnabled(false);

    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(m_editorPane);

    auto *splitter = new QSplitter;
    splitter->addWidget(listPane);
    splitter->addWidget(scrollArea);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({260, 640});

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(splitter);

    connect(addButton, &QToolButton::clicked, this, &CharactersPage::onAddCharacterClicked);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &CharactersPage::applyFilter);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &CharactersPage::onContextMenuRequested);
    connect(m_list, &QListWidget::currentItemChanged, this, &CharactersPage::onCurrentItemChanged);
    connect(m_nameEdit, &QLineEdit::textEdited, this, &CharactersPage::onNameEdited);
    connect(m_imageButton, &QToolButton::clicked, this, &CharactersPage::onChangeImageClicked);
    connect(m_newTagEdit, &QLineEdit::returnPressed, this, &CharactersPage::onNewTagEntered);
    connect(m_tagsList, &QListWidget::itemClicked, this, &CharactersPage::onTagClicked);
    connect(addDataButton, &QPushButton::clicked, this, &CharactersPage::onAddDataClicked);
    connect(m_templateCombo, QOverload<int>::of(&QComboBox::activated), this, &CharactersPage::onApplyTemplateSelected);
    connect(m_descriptionEdit, &QTextEdit::textChanged, this, &CharactersPage::onDescriptionChanged);
    connect(m_personalityEdit, &QTextEdit::textChanged, this, &CharactersPage::onPersonalityChanged);
    connect(m_objectivesEdit, &QTextEdit::textChanged, this, &CharactersPage::onObjectivesChanged);

    refreshTemplateCombo();
    refreshList();
}

void CharactersPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refreshTemplateCombo();
}

void CharactersPage::refreshTemplateCombo()
{
    const QSignalBlocker blocker(m_templateCombo);
    m_templateCombo->clear();
    m_templateCombo->addItem(tr("Apply template..."), -1);
    for (const FieldTemplate &tmpl : m_session.book().characterTemplates())
        m_templateCombo->addItem(tmpl.name(), tmpl.id());
    m_templateCombo->setCurrentIndex(0);
}

void CharactersPage::onApplyTemplateSelected(int index)
{
    const int templateId = m_templateCombo->itemData(index).toInt();
    m_templateCombo->setCurrentIndex(0);
    if (templateId < 0)
        return;

    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;

    const FieldTemplate *tmpl = nullptr;
    for (const FieldTemplate &candidate : m_session.book().characterTemplates()) {
        if (candidate.id() == templateId) {
            tmpl = &candidate;
            break;
        }
    }
    if (!tmpl)
        return;

    QVector<DataEntry> entries = character->data();
    int newId = 0;
    for (const DataEntry &entry : entries)
        newId = std::max(newId, entry.id() + 1);

    for (const TemplateField &field : tmpl->fields())
        entries.append(DataEntry(newId++, field.key, field.defaultValue));

    character->setData(entries);
    m_session.markDirty();
    refreshData(character);
}

QString CharactersPage::imagesRootDir() const
{
    return m_session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kImagesDirName);
}

Character *CharactersPage::findCharacterById(int id)
{
    QVector<Character> &characters = m_session.book().characters();
    for (Character &character : characters) {
        if (character.id() == id)
            return &character;
    }
    return nullptr;
}

void CharactersPage::updateListItemText(QListWidgetItem *listItem, const Character *character)
{
    listItem->setText(character->name());
    listItem->setToolTip(character->tags().join(QStringLiteral(", ")));
}

void CharactersPage::refreshList()
{
    m_list->clear();

    QListWidgetItem *itemToReselect = nullptr;
    for (const Character &character : m_session.book().characters()) {
        auto *listItem = new QListWidgetItem;
        listItem->setData(Qt::UserRole, character.id());
        updateListItemText(listItem, &character);
        m_list->addItem(listItem);

        if (character.id() == m_editingId)
            itemToReselect = listItem;
    }

    if (itemToReselect)
        m_list->setCurrentItem(itemToReselect);
    else if (m_list->count() > 0)
        m_list->setCurrentRow(0);
    else
        loadEditorFor(nullptr);

    applyFilter();
}

void CharactersPage::applyFilter()
{
    // Hides rows rather than rebuilding the list, so the row being edited
    // stays selected (and stays visible) while the filter narrows around it.
    const QString needle = m_filterEdit->text().trimmed();
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *listItem = m_list->item(row);
        const Character *element = findCharacterById(listItem->data(Qt::UserRole).toInt());

        bool matches = needle.isEmpty() || !element || element->id() == m_editingId;
        if (!matches) {
            matches = element->name().contains(needle, Qt::CaseInsensitive);
            for (const QString &tag : element->tags())
                matches = matches || tag.contains(needle, Qt::CaseInsensitive);
        }
        listItem->setHidden(!matches);
    }
}

void CharactersPage::selectById(int id)
{
    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->item(row)->data(Qt::UserRole).toInt() == id) {
            m_list->item(row)->setHidden(false);
            m_list->setCurrentRow(row);
            return;
        }
    }
}

void CharactersPage::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)
    loadEditorFor(current ? findCharacterById(current->data(Qt::UserRole).toInt()) : nullptr);
}

void CharactersPage::refreshImageButton(const Character *character)
{
    if (!character || character->imagePath().isEmpty()) {
        m_imageButton->setIcon(QIcon());
        return;
    }

    const QPixmap pixmap(imagesRootDir() + QLatin1Char('/') + character->imagePath());
    m_imageButton->setIcon(pixmap.isNull() ? QIcon() : QIcon(pixmap));
}

void CharactersPage::refreshTags(const Character *character)
{
    m_tagsList->clear();
    for (const QString &tag : character->tags()) {
        auto *item = new QListWidgetItem(QStringLiteral("# %1").arg(tag));
        item->setData(Qt::UserRole, tag);
        m_tagsList->addItem(item);
    }
}

void CharactersPage::addDataRow(int characterId, int entryId, const QString &key, const QString &value)
{
    auto *row = new QWidget;
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);

    auto *keyEdit = new QLineEdit(key);
    keyEdit->setPlaceholderText(tr("Field"));
    auto *valueEdit = new QLineEdit(value);
    valueEdit->setPlaceholderText(tr("Value"));
    auto *removeButton = new QPushButton(tr("Remove"));

    rowLayout->addWidget(keyEdit, 1);
    rowLayout->addWidget(valueEdit, 2);
    rowLayout->addWidget(removeButton);

    auto writeBack = [this, characterId, entryId, keyEdit, valueEdit] {
        Character *character = findCharacterById(characterId);
        if (!character)
            return;

        QVector<DataEntry> entries = character->data();
        for (DataEntry &entry : entries) {
            if (entry.id() == entryId) {
                entry.setKey(keyEdit->text());
                entry.setValue(valueEdit->text());
                break;
            }
        }
        character->setData(entries);
        m_session.markDirty();
    };
    connect(keyEdit, &QLineEdit::editingFinished, this, writeBack);
    connect(valueEdit, &QLineEdit::editingFinished, this, writeBack);

    connect(removeButton, &QPushButton::clicked, this, [this, characterId, entryId, row] {
        if (Character *character = findCharacterById(characterId)) {
            QVector<DataEntry> entries = character->data();
            entries.erase(std::remove_if(entries.begin(), entries.end(),
                                          [entryId](const DataEntry &entry) { return entry.id() == entryId; }),
                          entries.end());
            character->setData(entries);
            m_session.markDirty();
        }
        m_dataLayout->removeWidget(row);
        row->deleteLater();
    });

    m_dataLayout->addWidget(row);
}

void CharactersPage::refreshData(const Character *character)
{
    while (QLayoutItem *item = m_dataLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    for (const DataEntry &entry : character->data())
        addDataRow(character->id(), entry.id(), entry.key(), entry.value());
}

void CharactersPage::loadEditorFor(Character *character)
{
    const QSignalBlocker nameBlocker(m_nameEdit);
    const QSignalBlocker descriptionBlocker(m_descriptionEdit);
    const QSignalBlocker personalityBlocker(m_personalityEdit);
    const QSignalBlocker objectivesBlocker(m_objectivesEdit);

    if (!character) {
        m_editingId = -1;
        m_nameEdit->clear();
        m_tagsList->clear();
        while (QLayoutItem *item = m_dataLayout->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        m_descriptionEdit->clear();
        m_personalityEdit->clear();
        m_objectivesEdit->clear();
        refreshImageButton(nullptr);
        m_editorPane->setEnabled(false);
        return;
    }

    m_editorPane->setEnabled(true);
    m_editingId = character->id();
    m_nameEdit->setText(character->name());
    refreshTags(character);
    refreshData(character);
    m_descriptionEdit->setMarkdown(escapeMarkdownAngleBracketHazard(character->description()));
    m_personalityEdit->setMarkdown(escapeMarkdownAngleBracketHazard(character->personality()));
    m_objectivesEdit->setMarkdown(escapeMarkdownAngleBracketHazard(character->objectives()));
    refreshImageButton(character);
}

void CharactersPage::onNameEdited(const QString &text)
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;

    character->setName(text);
    m_session.markDirty();

    if (QListWidgetItem *listItem = m_list->currentItem())
        updateListItemText(listItem, character);
}

void CharactersPage::onChangeImageClicked()
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;

    const auto chosen = ImagePickerDialog::getImage(this, imagesRootDir(), character->imagePath());
    if (!chosen)
        return;

    character->setImagePath(*chosen);
    m_session.markDirty();
    refreshImageButton(character);
}

void CharactersPage::onNewTagEntered()
{
    Character *character = findCharacterById(m_editingId);
    const QString tag = m_newTagEdit->text().trimmed();
    if (!character || tag.isEmpty() || character->tags().contains(tag))
        return;

    QStringList tags = character->tags();
    tags.append(tag);
    character->setTags(tags);
    m_session.markDirty();

    m_newTagEdit->clear();
    refreshTags(character);
}

void CharactersPage::onTagClicked(QListWidgetItem *item)
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;

    QStringList tags = character->tags();
    tags.removeAll(item->data(Qt::UserRole).toString());
    character->setTags(tags);
    m_session.markDirty();

    refreshTags(character);
}

void CharactersPage::onAddDataClicked()
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;

    int newId = 0;
    for (const DataEntry &entry : character->data())
        newId = std::max(newId, entry.id() + 1);

    QVector<DataEntry> entries = character->data();
    entries.append(DataEntry(newId, QString(), QString()));
    character->setData(entries);
    m_session.markDirty();

    refreshData(character);
}

void CharactersPage::onDescriptionChanged()
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;
    character->setDescription(escapeMarkdownAngleBracketHazard(m_descriptionEdit->toMarkdown()));
    m_session.markDirty();
}

void CharactersPage::onPersonalityChanged()
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;
    character->setPersonality(escapeMarkdownAngleBracketHazard(m_personalityEdit->toMarkdown()));
    m_session.markDirty();
}

void CharactersPage::onObjectivesChanged()
{
    Character *character = findCharacterById(m_editingId);
    if (!character)
        return;
    character->setObjectives(escapeMarkdownAngleBracketHazard(m_objectivesEdit->toMarkdown()));
    m_session.markDirty();
}

void CharactersPage::onAddCharacterClicked()
{
    const int id = m_session.allocateCharacterId();
    m_session.book().characters().append(Character(id, tr("New Character")));
    m_editingId = id;
    m_session.markDirty();
    refreshList();
}

void CharactersPage::onContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *listItem = m_list->itemAt(pos);
    if (!listItem)
        return;

    const int id = listItem->data(Qt::UserRole).toInt();
    Character *character = findCharacterById(id);
    if (!character)
        return;

    QMenu menu(this);
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_list->mapToGlobal(pos));
    if (chosen != deleteAction)
        return;

    const auto confirmed = QMessageBox::question(this, tr("Delete"),
        tr("Delete \"%1\"? This cannot be undone.").arg(character->name()));
    if (confirmed != QMessageBox::Yes)
        return;

    auto &characters = m_session.book().characters();
    characters.erase(std::remove_if(characters.begin(), characters.end(),
                                     [id](const Character &c) { return c.id() == id; }),
                      characters.end());
    m_session.markDirty();
    refreshList();
}
