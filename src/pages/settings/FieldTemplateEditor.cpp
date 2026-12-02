#include "FieldTemplateEditor.h"

#include "../../models/items/FieldTemplate.h"
#include "../../services/booksession/BookSession.h"

#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QVBoxLayout>

#include <algorithm>

FieldTemplateEditor::FieldTemplateEditor(BookSession &session, Kind kind, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_kind(kind)
{
    auto *addTemplateButton = new QPushButton(tr("Add Template"));

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(addTemplateButton);

    m_list = new QListWidget;
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *listLayout = new QVBoxLayout;
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->addLayout(toolbarLayout);
    listLayout->addWidget(m_list, 1);
    auto *listPane = new QWidget;
    listPane->setLayout(listLayout);

    m_nameEdit = new QLineEdit;
    m_nameEdit->setPlaceholderText(tr("Template name"));
    QFont nameFont = m_nameEdit->font();
    nameFont.setBold(true);
    nameFont.setPointSize(nameFont.pointSize() + 2);
    m_nameEdit->setFont(nameFont);

    auto *addFieldButton = new QPushButton(tr("Add Field"));

    auto *fieldsLabel = new QLabel(tr("Fields"));
    QFont fieldsLabelFont = fieldsLabel->font();
    fieldsLabelFont.setBold(true);
    fieldsLabel->setFont(fieldsLabelFont);

    auto *fieldsHeaderLayout = new QHBoxLayout;
    fieldsHeaderLayout->addWidget(fieldsLabel);
    fieldsHeaderLayout->addStretch();
    fieldsHeaderLayout->addWidget(addFieldButton);

    auto *fieldsContainer = new QWidget;
    m_fieldsLayout = new QVBoxLayout(fieldsContainer);
    m_fieldsLayout->setContentsMargins(0, 0, 0, 0);

    auto *editorLayout = new QVBoxLayout;
    editorLayout->addWidget(m_nameEdit);
    editorLayout->addLayout(fieldsHeaderLayout);
    editorLayout->addWidget(fieldsContainer);
    editorLayout->addStretch();

    m_editorPane = new QWidget;
    m_editorPane->setLayout(editorLayout);
    m_editorPane->setEnabled(false);

    auto *splitter = new QSplitter;
    splitter->addWidget(listPane);
    splitter->addWidget(m_editorPane);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({ 200, 400 });

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(splitter);

    connect(addTemplateButton, &QPushButton::clicked, this, &FieldTemplateEditor::onAddTemplateClicked);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &FieldTemplateEditor::onContextMenuRequested);
    connect(m_list, &QListWidget::currentItemChanged, this, &FieldTemplateEditor::onCurrentItemChanged);
    connect(m_nameEdit, &QLineEdit::textEdited, this, &FieldTemplateEditor::onNameEdited);
    connect(addFieldButton, &QPushButton::clicked, this, &FieldTemplateEditor::onAddFieldClicked);

    refreshList();
}

QVector<FieldTemplate> &FieldTemplateEditor::templates()
{
    return m_kind == Kind::Character ? m_session.book().characterTemplates() : m_session.book().locationTemplates();
}

int FieldTemplateEditor::allocateId() const
{
    return m_kind == Kind::Character ? m_session.allocateCharacterTemplateId() : m_session.allocateLocationTemplateId();
}

FieldTemplate *FieldTemplateEditor::findById(int id)
{
    for (FieldTemplate &tmpl : templates()) {
        if (tmpl.id() == id)
            return &tmpl;
    }
    return nullptr;
}

void FieldTemplateEditor::refreshList()
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();

    QListWidgetItem *itemToReselect = nullptr;
    for (const FieldTemplate &tmpl : templates()) {
        auto *item = new QListWidgetItem(tmpl.name().isEmpty() ? tr("(Untitled template)") : tmpl.name());
        item->setData(Qt::UserRole, tmpl.id());
        m_list->addItem(item);
        if (tmpl.id() == m_editingId)
            itemToReselect = item;
    }

    if (itemToReselect)
        m_list->setCurrentItem(itemToReselect);
    else if (m_list->count() > 0)
        m_list->setCurrentRow(0);
    else
        loadEditorFor(nullptr);
}

void FieldTemplateEditor::loadEditorFor(FieldTemplate *tmpl)
{
    const QSignalBlocker nameBlocker(m_nameEdit);

    if (!tmpl) {
        m_editingId = -1;
        m_nameEdit->clear();
        while (QLayoutItem *item = m_fieldsLayout->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        m_editorPane->setEnabled(false);
        return;
    }

    m_editingId = tmpl->id();
    m_nameEdit->setText(tmpl->name());
    m_editorPane->setEnabled(true);
    refreshFields(tmpl);
}

void FieldTemplateEditor::refreshFields(const FieldTemplate *tmpl)
{
    while (QLayoutItem *item = m_fieldsLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    for (const TemplateField &field : tmpl->fields())
        addFieldRow(field.key, field.defaultValue);
}

void FieldTemplateEditor::addFieldRow(const QString &key, const QString &defaultValue)
{
    auto *row = new QWidget;
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);

    auto *keyEdit = new QLineEdit(key);
    keyEdit->setPlaceholderText(tr("Field name"));
    auto *valueEdit = new QLineEdit(defaultValue);
    valueEdit->setPlaceholderText(tr("Default value"));
    auto *removeButton = new QPushButton(tr("Remove"));

    rowLayout->addWidget(keyEdit, 1);
    rowLayout->addWidget(valueEdit, 1);
    rowLayout->addWidget(removeButton);

    connect(keyEdit, &QLineEdit::editingFinished, this, [this] { commitFieldRows(); });
    connect(valueEdit, &QLineEdit::editingFinished, this, [this] { commitFieldRows(); });
    connect(removeButton, &QPushButton::clicked, this, [this, row] {
        m_fieldsLayout->removeWidget(row);
        row->deleteLater();
        commitFieldRows();
    });

    m_fieldsLayout->addWidget(row);
}

void FieldTemplateEditor::commitFieldRows()
{
    FieldTemplate *tmpl = findById(m_editingId);
    if (!tmpl)
        return;

    QVector<TemplateField> fields;
    for (int i = 0; i < m_fieldsLayout->count(); ++i) {
        QWidget *row = m_fieldsLayout->itemAt(i)->widget();
        if (!row)
            continue;
        const auto edits = row->findChildren<QLineEdit *>();
        if (edits.size() == 2)
            fields.append({ edits[0]->text(), edits[1]->text() });
    }

    tmpl->setFields(fields);
    m_session.markDirty();
}

void FieldTemplateEditor::onAddFieldClicked()
{
    if (m_editingId == -1)
        return;
    addFieldRow(QString(), QString());
    commitFieldRows();
}

void FieldTemplateEditor::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)
    loadEditorFor(current ? findById(current->data(Qt::UserRole).toInt()) : nullptr);
}

void FieldTemplateEditor::onNameEdited(const QString &text)
{
    FieldTemplate *tmpl = findById(m_editingId);
    if (!tmpl)
        return;

    tmpl->setName(text);
    m_session.markDirty();

    if (QListWidgetItem *item = m_list->currentItem())
        item->setText(text.isEmpty() ? tr("(Untitled template)") : text);
}

void FieldTemplateEditor::onAddTemplateClicked()
{
    const int id = allocateId();
    templates().append(FieldTemplate(id, tr("New Template")));
    m_editingId = id;
    m_session.markDirty();
    refreshList();
}

void FieldTemplateEditor::onContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *item = m_list->itemAt(pos);
    if (!item)
        return;

    const int id = item->data(Qt::UserRole).toInt();
    FieldTemplate *tmpl = findById(id);
    if (!tmpl)
        return;

    QMenu menu(this);
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_list->mapToGlobal(pos));
    if (chosen != deleteAction)
        return;

    if (QMessageBox::question(this, tr("Delete Template"),
            tr("Delete \"%1\"? This cannot be undone.").arg(tmpl->name())) != QMessageBox::Yes) {
        return;
    }

    auto &list = templates();
    list.erase(std::remove_if(list.begin(), list.end(),
                               [id](const FieldTemplate &t) { return t.id() == id; }),
               list.end());
    m_session.markDirty();
    refreshList();
}

QVector<SettingsSearchEntry> FieldTemplateEditor::searchEntries() const
{
    const QString kindLabel = m_kind == Kind::Character ? tr("character") : tr("location");
    return {
        { tr("%1 field templates").arg(kindLabel), m_list },
    };
}
