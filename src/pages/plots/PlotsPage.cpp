#include "PlotsPage.h"

#include "../../models/items/Character.h"
#include "../../models/items/Subplot.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/thememanager/ThemeManager.h"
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
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Small filled circle for a status combo/list icon -- same shape
// BookContentPage's stateColorIcon() uses for Chapter::State, duplicated
// here rather than shared since it is a two-line helper with no state of
// its own (same call as NoteItem.cpp/TimelineWidget.cpp duplicating their
// own small color helpers).
QIcon statusColorIcon(const QColor &color, int diameter = 12)
{
    QPixmap pixmap(diameter, diameter);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(0, 0, diameter, diameter);

    return QIcon(pixmap);
}

void fillStatusCombo(QComboBox *combo)
{
    for (auto status : { Subplot::Status::Planned, Subplot::Status::InProgress,
                          Subplot::Status::Resolved, Subplot::Status::Abandoned }) {
        combo->addItem(subplotStatusDisplayName(status), static_cast<int>(status));
    }
}

QFrame *makeDivider()
{
    auto *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

}

PlotsPage::PlotsPage(BookSession &session, ThemeManager &themeManager, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_themeManager(themeManager)
{
    // --- Main plot: fixed header section, always present, no delete/add
    // affordance -- see the class doc comment on why this is a Book
    // singleton rather than subplots()[0]. ---
    auto *mainPlotLabel = new QLabel(tr("Main Plot"));
    QFont mainPlotFont = mainPlotLabel->font();
    mainPlotFont.setBold(true);
    mainPlotFont.setPointSize(mainPlotFont.pointSize() + 1);
    mainPlotLabel->setFont(mainPlotFont);

    m_mainPlotStatusCombo = new QComboBox;
    fillStatusCombo(m_mainPlotStatusCombo);

    auto *mainPlotHeaderLayout = new QHBoxLayout;
    mainPlotHeaderLayout->addWidget(mainPlotLabel);
    mainPlotHeaderLayout->addStretch();
    mainPlotHeaderLayout->addWidget(m_mainPlotStatusCombo);

    m_mainPlotEditor = new QTextEdit;
    m_mainPlotEditor->setAcceptRichText(true);
    m_mainPlotEditor->setMinimumHeight(120);
    m_mainPlotEditor->setMaximumHeight(200);
    m_mainPlotEditor->setPlaceholderText(
        tr("What is the story's central throughline? What does the protagonist want, and what stands in the way?"));
    installRichTextShortcuts(m_mainPlotEditor);

    // --- Subplots: list + editor pane, same split as CharactersPage. ---
    auto *subplotsLabel = new QLabel(tr("Subplots"));
    QFont subplotsFont = subplotsLabel->font();
    subplotsFont.setBold(true);
    subplotsFont.setPointSize(subplotsFont.pointSize() + 1);
    subplotsLabel->setFont(subplotsFont);

    auto *addButton = new QToolButton;
    addButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));
    addButton->setToolTip(tr("Add Subplot"));

    auto *subplotsHeaderLayout = new QHBoxLayout;
    subplotsHeaderLayout->addWidget(subplotsLabel);
    subplotsHeaderLayout->addStretch();
    subplotsHeaderLayout->addWidget(addButton);

    m_list = new QListWidget;
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *listLayout = new QVBoxLayout;
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->addWidget(m_list);
    auto *listPane = new QWidget;
    listPane->setLayout(listLayout);

    m_titleEdit = new QLineEdit;
    m_titleEdit->setPlaceholderText(tr("Subplot name"));
    QFont titleFont = m_titleEdit->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 4);
    m_titleEdit->setFont(titleFont);

    m_statusCombo = new QComboBox;
    fillStatusCombo(m_statusCombo);

    auto *editorHeaderLayout = new QHBoxLayout;
    editorHeaderLayout->addWidget(m_titleEdit, 1);
    editorHeaderLayout->addWidget(m_statusCombo);

    auto *charactersLabel = new QLabel(tr("Characters involved"));
    QFont charactersFont = charactersLabel->font();
    charactersFont.setBold(true);
    charactersLabel->setFont(charactersFont);

    m_linkedCharactersList = new QListWidget;
    m_linkedCharactersList->setViewMode(QListWidget::IconMode);
    m_linkedCharactersList->setResizeMode(QListWidget::Adjust);
    m_linkedCharactersList->setWrapping(true);
    m_linkedCharactersList->setMovement(QListWidget::Static);
    m_linkedCharactersList->setSelectionMode(QAbstractItemView::NoSelection);
    m_linkedCharactersList->setMaximumHeight(70);
    m_linkedCharactersList->setToolTip(tr("Click a character to unlink it from this subplot"));

    m_addCharacterCombo = new QComboBox;

    auto *charactersLayout = new QVBoxLayout;
    charactersLayout->setContentsMargins(0, 0, 0, 0);
    charactersLayout->addWidget(charactersLabel);
    charactersLayout->addWidget(m_linkedCharactersList);
    charactersLayout->addWidget(m_addCharacterCombo);

    m_summaryEdit = new QTextEdit;
    m_summaryEdit->setAcceptRichText(true);
    m_summaryEdit->setMinimumHeight(120);
    m_summaryEdit->setPlaceholderText(tr("What happens in this thread? How does it resolve?"));
    installRichTextShortcuts(m_summaryEdit);

    auto *editorLayout = new QVBoxLayout;
    editorLayout->addLayout(editorHeaderLayout);
    editorLayout->addLayout(charactersLayout);
    editorLayout->addWidget(m_summaryEdit, 1);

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
    splitter->setSizes({ 220, 640 });

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(mainPlotHeaderLayout);
    mainLayout->addWidget(m_mainPlotEditor);
    mainLayout->addWidget(makeDivider());
    mainLayout->addLayout(subplotsHeaderLayout);
    mainLayout->addWidget(splitter, 1);

    connect(addButton, &QToolButton::clicked, this, &PlotsPage::onAddSubplotClicked);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &PlotsPage::onContextMenuRequested);
    connect(m_list, &QListWidget::currentItemChanged, this, &PlotsPage::onCurrentItemChanged);
    connect(m_titleEdit, &QLineEdit::textEdited, this, &PlotsPage::onTitleEdited);
    connect(m_summaryEdit, &QTextEdit::textChanged, this, &PlotsPage::onSummaryChanged);
    connect(m_statusCombo, QOverload<int>::of(&QComboBox::activated), this, &PlotsPage::onStatusChanged);
    connect(m_addCharacterCombo, QOverload<int>::of(&QComboBox::activated), this, &PlotsPage::onAddLinkedCharacter);
    connect(m_linkedCharactersList, &QListWidget::itemClicked, this, &PlotsPage::onLinkedCharacterChipClicked);
    connect(m_mainPlotEditor, &QTextEdit::textChanged, this, &PlotsPage::onMainPlotSummaryChanged);
    connect(m_mainPlotStatusCombo, QOverload<int>::of(&QComboBox::activated), this, &PlotsPage::onMainPlotStatusChanged);
    connect(&m_themeManager, &ThemeManager::themeChanged, this, &PlotsPage::refreshThemeColors);

    const QSignalBlocker mainPlotEditorBlocker(m_mainPlotEditor);
    const QSignalBlocker mainPlotStatusBlocker(m_mainPlotStatusCombo);
    m_mainPlotEditor->setMarkdown(escapeMarkdownAngleBracketHazard(m_session.book().mainPlotSummary()));
    m_mainPlotStatusCombo->setCurrentIndex(
        m_mainPlotStatusCombo->findData(static_cast<int>(m_session.book().mainPlotStatus())));

    refreshList();
}

void PlotsPage::selectById(int id)
{
    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->item(row)->data(Qt::UserRole).toInt() == id) {
            m_list->setCurrentRow(row);
            return;
        }
    }
}

Subplot *PlotsPage::findSubplotById(int id)
{
    QVector<Subplot> &subplots = m_session.book().subplots();
    for (Subplot &subplot : subplots) {
        if (subplot.id() == id)
            return &subplot;
    }
    return nullptr;
}

QString PlotsPage::characterName(int characterId) const
{
    for (const Character &character : m_session.book().characters()) {
        if (character.id() == characterId)
            return character.name();
    }
    return QString();
}

void PlotsPage::updateListItemText(QListWidgetItem *listItem, const Subplot *subplot)
{
    listItem->setText(subplot->name().isEmpty() ? tr("(Untitled subplot)") : subplot->name());
    listItem->setIcon(statusColorIcon(subplotStatusColor(subplot->status(), m_themeManager.current())));
    listItem->setToolTip(subplotStatusDisplayName(subplot->status()));
}

void PlotsPage::refreshList()
{
    m_list->clear();

    QListWidgetItem *itemToReselect = nullptr;
    for (const Subplot &subplot : m_session.book().subplots()) {
        auto *listItem = new QListWidgetItem;
        listItem->setData(Qt::UserRole, subplot.id());
        updateListItemText(listItem, &subplot);
        m_list->addItem(listItem);

        if (subplot.id() == m_editingId)
            itemToReselect = listItem;
    }

    if (itemToReselect)
        m_list->setCurrentItem(itemToReselect);
    else if (m_list->count() > 0)
        m_list->setCurrentRow(0);
    else
        loadEditorFor(nullptr);
}

void PlotsPage::refreshThemeColors()
{
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *listItem = m_list->item(row);
        if (Subplot *subplot = findSubplotById(listItem->data(Qt::UserRole).toInt()))
            updateListItemText(listItem, subplot);
    }
}

void PlotsPage::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)
    loadEditorFor(current ? findSubplotById(current->data(Qt::UserRole).toInt()) : nullptr);
}

void PlotsPage::refreshLinkedCharacters(Subplot *subplot)
{
    m_linkedCharactersList->clear();
    m_addCharacterCombo->clear();

    if (!subplot)
        return;

    QVector<int> linkedIds = subplot->linkedCharacterIds();
    QVector<int> resolvedIds;
    bool droppedStaleId = false;

    for (int characterId : linkedIds) {
        const QString name = characterName(characterId);
        if (name.isEmpty()) {
            droppedStaleId = true; // that character no longer exists
            continue;
        }

        resolvedIds.append(characterId);
        auto *chip = new QListWidgetItem(QStringLiteral("# %1").arg(name));
        chip->setData(Qt::UserRole, characterId);
        m_linkedCharactersList->addItem(chip);
    }

    if (droppedStaleId) {
        subplot->setLinkedCharacterIds(resolvedIds);
        m_session.markDirty();
    }

    m_addCharacterCombo->addItem(tr("Link a character..."), -1);
    for (const Character &character : m_session.book().characters()) {
        if (!resolvedIds.contains(character.id()))
            m_addCharacterCombo->addItem(character.name(), character.id());
    }
    m_addCharacterCombo->setCurrentIndex(0);
}

void PlotsPage::loadEditorFor(Subplot *subplot)
{
    const QSignalBlocker titleBlocker(m_titleEdit);
    const QSignalBlocker statusBlocker(m_statusCombo);
    const QSignalBlocker summaryBlocker(m_summaryEdit);
    const QSignalBlocker addCharacterBlocker(m_addCharacterCombo);

    if (!subplot) {
        m_editingId = -1;
        m_titleEdit->clear();
        m_summaryEdit->clear();
        m_linkedCharactersList->clear();
        m_addCharacterCombo->clear();
        m_editorPane->setEnabled(false);
        return;
    }

    m_editorPane->setEnabled(true);
    m_editingId = subplot->id();
    m_titleEdit->setText(subplot->name());
    m_statusCombo->setCurrentIndex(m_statusCombo->findData(static_cast<int>(subplot->status())));
    m_summaryEdit->setMarkdown(escapeMarkdownAngleBracketHazard(subplot->summary()));
    refreshLinkedCharacters(subplot);
}

void PlotsPage::onTitleEdited(const QString &text)
{
    Subplot *subplot = findSubplotById(m_editingId);
    if (!subplot)
        return;

    subplot->setName(text);
    m_session.markDirty();

    if (QListWidgetItem *listItem = m_list->currentItem())
        updateListItemText(listItem, subplot);
}

void PlotsPage::onSummaryChanged()
{
    Subplot *subplot = findSubplotById(m_editingId);
    if (!subplot)
        return;
    subplot->setSummary(escapeMarkdownAngleBracketHazard(m_summaryEdit->toMarkdown()));
    m_session.markDirty();
}

void PlotsPage::onStatusChanged(int index)
{
    Subplot *subplot = findSubplotById(m_editingId);
    if (!subplot)
        return;

    subplot->setStatus(static_cast<Subplot::Status>(m_statusCombo->itemData(index).toInt()));
    m_session.markDirty();

    if (QListWidgetItem *listItem = m_list->currentItem())
        updateListItemText(listItem, subplot);
}

void PlotsPage::onMainPlotSummaryChanged()
{
    m_session.book().setMainPlotSummary(escapeMarkdownAngleBracketHazard(m_mainPlotEditor->toMarkdown()));
    m_session.markDirty();
}

void PlotsPage::onMainPlotStatusChanged(int index)
{
    m_session.book().setMainPlotStatus(static_cast<Subplot::Status>(m_mainPlotStatusCombo->itemData(index).toInt()));
    m_session.markDirty();
}

void PlotsPage::onAddLinkedCharacter(int index)
{
    const int characterId = m_addCharacterCombo->itemData(index).toInt();
    if (characterId < 0)
        return;

    Subplot *subplot = findSubplotById(m_editingId);
    if (!subplot)
        return;

    QVector<int> linked = subplot->linkedCharacterIds();
    if (!linked.contains(characterId)) {
        linked.append(characterId);
        subplot->setLinkedCharacterIds(linked);
        m_session.markDirty();
    }

    refreshLinkedCharacters(subplot);
}

void PlotsPage::onLinkedCharacterChipClicked(QListWidgetItem *item)
{
    Subplot *subplot = findSubplotById(m_editingId);
    if (!subplot)
        return;

    QVector<int> linked = subplot->linkedCharacterIds();
    linked.removeAll(item->data(Qt::UserRole).toInt());
    subplot->setLinkedCharacterIds(linked);
    m_session.markDirty();

    refreshLinkedCharacters(subplot);
}

void PlotsPage::onAddSubplotClicked()
{
    const int id = m_session.allocateSubplotId();
    m_session.book().subplots().append(Subplot(id, tr("New Subplot")));
    m_editingId = id;
    m_session.markDirty();
    refreshList();
}

void PlotsPage::onContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *listItem = m_list->itemAt(pos);
    if (!listItem)
        return;

    const int id = listItem->data(Qt::UserRole).toInt();
    Subplot *subplot = findSubplotById(id);
    if (!subplot)
        return;

    QMenu menu(this);
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_list->mapToGlobal(pos));
    if (chosen != deleteAction)
        return;

    const auto confirmed = QMessageBox::question(this, tr("Delete"),
        tr("Delete \"%1\"? This cannot be undone.").arg(subplot->name()));
    if (confirmed != QMessageBox::Yes)
        return;

    auto &subplots = m_session.book().subplots();
    subplots.erase(std::remove_if(subplots.begin(), subplots.end(),
                                   [id](const Subplot &s) { return s.id() == id; }),
                   subplots.end());
    m_session.markDirty();
    refreshList();
}
