#include "LocationsPage.h"

#include "../../models/DataEntry.h"
#include "../../models/items/FieldTemplate.h"
#include "../../models/items/Location.h"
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

// Same "<bold label> / QTextEdit" section as CharactersPage's makeTextSection.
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

LocationsPage::LocationsPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    auto *addButton = new QToolButton;
    addButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));
    addButton->setToolTip(tr("Add Location"));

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
    // entries, then the single Description field. No state badge, no
    // "Create Review" -- see LocationsPage.h on why those are Chapter-only. ---
    m_imageButton = new QToolButton;
    m_imageButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_imageButton->setText(tr("Change Image"));
    m_imageButton->setIconSize(QSize(140, 160));
    m_imageButton->setFixedSize(160, 200);

    m_nameEdit = new QLineEdit;
    m_nameEdit->setPlaceholderText(tr("Location name"));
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

    auto *editorLayout = new QVBoxLayout;
    editorLayout->addLayout(headerLayout);
    editorLayout->addLayout(dataHeaderLayout);
    editorLayout->addWidget(m_dataContainer);
    editorLayout->addWidget(descriptionSection);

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

    connect(addButton, &QToolButton::clicked, this, &LocationsPage::onAddLocationClicked);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &LocationsPage::applyFilter);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &LocationsPage::onContextMenuRequested);
    connect(m_list, &QListWidget::currentItemChanged, this, &LocationsPage::onCurrentItemChanged);
    connect(m_nameEdit, &QLineEdit::textEdited, this, &LocationsPage::onNameEdited);
    connect(m_imageButton, &QToolButton::clicked, this, &LocationsPage::onChangeImageClicked);
    connect(m_newTagEdit, &QLineEdit::returnPressed, this, &LocationsPage::onNewTagEntered);
    connect(m_tagsList, &QListWidget::itemClicked, this, &LocationsPage::onTagClicked);
    connect(addDataButton, &QPushButton::clicked, this, &LocationsPage::onAddDataClicked);
    connect(m_templateCombo, QOverload<int>::of(&QComboBox::activated), this, &LocationsPage::onApplyTemplateSelected);
    connect(m_descriptionEdit, &QTextEdit::textChanged, this, &LocationsPage::onDescriptionChanged);

    refreshTemplateCombo();
    refreshList();
}

void LocationsPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refreshTemplateCombo();
}

void LocationsPage::refreshTemplateCombo()
{
    const QSignalBlocker blocker(m_templateCombo);
    m_templateCombo->clear();
    m_templateCombo->addItem(tr("Apply template..."), -1);
    for (const FieldTemplate &tmpl : m_session.book().locationTemplates())
        m_templateCombo->addItem(tmpl.name(), tmpl.id());
    m_templateCombo->setCurrentIndex(0);
}

void LocationsPage::onApplyTemplateSelected(int index)
{
    const int templateId = m_templateCombo->itemData(index).toInt();
    m_templateCombo->setCurrentIndex(0);
    if (templateId < 0)
        return;

    Location *location = findLocationById(m_editingId);
    if (!location)
        return;

    const FieldTemplate *tmpl = nullptr;
    for (const FieldTemplate &candidate : m_session.book().locationTemplates()) {
        if (candidate.id() == templateId) {
            tmpl = &candidate;
            break;
        }
    }
    if (!tmpl)
        return;

    QVector<DataEntry> entries = location->data();
    int newId = 0;
    for (const DataEntry &entry : entries)
        newId = std::max(newId, entry.id() + 1);

    for (const TemplateField &field : tmpl->fields())
        entries.append(DataEntry(newId++, field.key, field.defaultValue));

    location->setData(entries);
    m_session.markDirty();
    refreshData(location);
}

QString LocationsPage::imagesRootDir() const
{
    return m_session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kImagesDirName);
}

Location *LocationsPage::findLocationById(int id)
{
    QVector<Location> &locations = m_session.book().locations();
    for (Location &location : locations) {
        if (location.id() == id)
            return &location;
    }
    return nullptr;
}

void LocationsPage::updateListItemText(QListWidgetItem *listItem, const Location *location)
{
    listItem->setText(location->name());
    listItem->setToolTip(location->tags().join(QStringLiteral(", ")));
}

void LocationsPage::refreshList()
{
    m_list->clear();

    QListWidgetItem *itemToReselect = nullptr;
    for (const Location &location : m_session.book().locations()) {
        auto *listItem = new QListWidgetItem;
        listItem->setData(Qt::UserRole, location.id());
        updateListItemText(listItem, &location);
        m_list->addItem(listItem);

        if (location.id() == m_editingId)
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

void LocationsPage::applyFilter()
{
    // Hides rows rather than rebuilding the list, so the row being edited
    // stays selected (and stays visible) while the filter narrows around it.
    const QString needle = m_filterEdit->text().trimmed();
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *listItem = m_list->item(row);
        const Location *element = findLocationById(listItem->data(Qt::UserRole).toInt());

        bool matches = needle.isEmpty() || !element || element->id() == m_editingId;
        if (!matches) {
            matches = element->name().contains(needle, Qt::CaseInsensitive);
            for (const QString &tag : element->tags())
                matches = matches || tag.contains(needle, Qt::CaseInsensitive);
        }
        listItem->setHidden(!matches);
    }
}

void LocationsPage::selectById(int id)
{
    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->item(row)->data(Qt::UserRole).toInt() == id) {
            m_list->item(row)->setHidden(false);
            m_list->setCurrentRow(row);
            return;
        }
    }
}

void LocationsPage::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)
    loadEditorFor(current ? findLocationById(current->data(Qt::UserRole).toInt()) : nullptr);
}

void LocationsPage::refreshImageButton(const Location *location)
{
    if (!location || location->imagePath().isEmpty()) {
        m_imageButton->setIcon(QIcon());
        return;
    }

    const QPixmap pixmap(imagesRootDir() + QLatin1Char('/') + location->imagePath());
    m_imageButton->setIcon(pixmap.isNull() ? QIcon() : QIcon(pixmap));
}

void LocationsPage::refreshTags(const Location *location)
{
    m_tagsList->clear();
    for (const QString &tag : location->tags()) {
        auto *item = new QListWidgetItem(QStringLiteral("# %1").arg(tag));
        item->setData(Qt::UserRole, tag);
        m_tagsList->addItem(item);
    }
}

void LocationsPage::addDataRow(int locationId, int entryId, const QString &key, const QString &value)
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

    auto writeBack = [this, locationId, entryId, keyEdit, valueEdit] {
        Location *location = findLocationById(locationId);
        if (!location)
            return;

        QVector<DataEntry> entries = location->data();
        for (DataEntry &entry : entries) {
            if (entry.id() == entryId) {
                entry.setKey(keyEdit->text());
                entry.setValue(valueEdit->text());
                break;
            }
        }
        location->setData(entries);
        m_session.markDirty();
    };
    connect(keyEdit, &QLineEdit::editingFinished, this, writeBack);
    connect(valueEdit, &QLineEdit::editingFinished, this, writeBack);

    connect(removeButton, &QPushButton::clicked, this, [this, locationId, entryId, row] {
        if (Location *location = findLocationById(locationId)) {
            QVector<DataEntry> entries = location->data();
            entries.erase(std::remove_if(entries.begin(), entries.end(),
                                          [entryId](const DataEntry &entry) { return entry.id() == entryId; }),
                          entries.end());
            location->setData(entries);
            m_session.markDirty();
        }
        m_dataLayout->removeWidget(row);
        row->deleteLater();
    });

    m_dataLayout->addWidget(row);
}

void LocationsPage::refreshData(const Location *location)
{
    while (QLayoutItem *item = m_dataLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    for (const DataEntry &entry : location->data())
        addDataRow(location->id(), entry.id(), entry.key(), entry.value());
}

void LocationsPage::loadEditorFor(Location *location)
{
    const QSignalBlocker nameBlocker(m_nameEdit);
    const QSignalBlocker descriptionBlocker(m_descriptionEdit);

    if (!location) {
        m_editingId = -1;
        m_nameEdit->clear();
        m_tagsList->clear();
        while (QLayoutItem *item = m_dataLayout->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        m_descriptionEdit->clear();
        refreshImageButton(nullptr);
        m_editorPane->setEnabled(false);
        return;
    }

    m_editorPane->setEnabled(true);
    m_editingId = location->id();
    m_nameEdit->setText(location->name());
    refreshTags(location);
    refreshData(location);
    m_descriptionEdit->setMarkdown(escapeMarkdownAngleBracketHazard(location->description()));
    refreshImageButton(location);
}

void LocationsPage::onNameEdited(const QString &text)
{
    Location *location = findLocationById(m_editingId);
    if (!location)
        return;

    location->setName(text);
    m_session.markDirty();

    if (QListWidgetItem *listItem = m_list->currentItem())
        updateListItemText(listItem, location);
}

void LocationsPage::onChangeImageClicked()
{
    Location *location = findLocationById(m_editingId);
    if (!location)
        return;

    const auto chosen = ImagePickerDialog::getImage(this, imagesRootDir(), location->imagePath());
    if (!chosen)
        return;

    location->setImagePath(*chosen);
    m_session.markDirty();
    refreshImageButton(location);
}

void LocationsPage::onNewTagEntered()
{
    Location *location = findLocationById(m_editingId);
    const QString tag = m_newTagEdit->text().trimmed();
    if (!location || tag.isEmpty() || location->tags().contains(tag))
        return;

    QStringList tags = location->tags();
    tags.append(tag);
    location->setTags(tags);
    m_session.markDirty();

    m_newTagEdit->clear();
    refreshTags(location);
}

void LocationsPage::onTagClicked(QListWidgetItem *item)
{
    Location *location = findLocationById(m_editingId);
    if (!location)
        return;

    QStringList tags = location->tags();
    tags.removeAll(item->data(Qt::UserRole).toString());
    location->setTags(tags);
    m_session.markDirty();

    refreshTags(location);
}

void LocationsPage::onAddDataClicked()
{
    Location *location = findLocationById(m_editingId);
    if (!location)
        return;

    int newId = 0;
    for (const DataEntry &entry : location->data())
        newId = std::max(newId, entry.id() + 1);

    QVector<DataEntry> entries = location->data();
    entries.append(DataEntry(newId, QString(), QString()));
    location->setData(entries);
    m_session.markDirty();

    refreshData(location);
}

void LocationsPage::onDescriptionChanged()
{
    Location *location = findLocationById(m_editingId);
    if (!location)
        return;
    location->setDescription(escapeMarkdownAngleBracketHazard(m_descriptionEdit->toMarkdown()));
    m_session.markDirty();
}

void LocationsPage::onAddLocationClicked()
{
    const int id = m_session.allocateLocationId();
    m_session.book().locations().append(Location(id, tr("New Location")));
    m_editingId = id;
    m_session.markDirty();
    refreshList();
}

void LocationsPage::onContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *listItem = m_list->itemAt(pos);
    if (!listItem)
        return;

    const int id = listItem->data(Qt::UserRole).toInt();
    Location *location = findLocationById(id);
    if (!location)
        return;

    QMenu menu(this);
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_list->mapToGlobal(pos));
    if (chosen != deleteAction)
        return;

    const auto confirmed = QMessageBox::question(this, tr("Delete"),
        tr("Delete \"%1\"? This cannot be undone.").arg(location->name()));
    if (confirmed != QMessageBox::Yes)
        return;

    auto &locations = m_session.book().locations();
    locations.erase(std::remove_if(locations.begin(), locations.end(),
                                    [id](const Location &l) { return l.id() == id; }),
                     locations.end());
    m_session.markDirty();
    refreshList();
}
