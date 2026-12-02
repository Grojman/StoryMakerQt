#include "BookContentPage.h"

#include "ReferencePanel.h"
#include "ReviewPanel.h"
#include "../../models/TimeValue.h"
#include "../../models/items/Chapter.h"
#include "../../models/items/Interstitial.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/manuscriptimport/ManuscriptImporter.h"
#include "../../services/thememanager/ThemeManager.h"
#include "../../widgets/EditorToolbar.h"
#include "../../widgets/FindReplaceBar.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <vector>

namespace {

// Small filled circle, the same shape used for the editor pane's state
// badge and for each row's/menu action's state icon, so state color reads
// consistently everywhere it appears.
QIcon stateColorIcon(const QColor &color, int diameter = 12)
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

constexpr int kChronologyValueRange = 999999;

void fillTimeUnitCombo(QComboBox *combo)
{
    for (auto unit : { TimeUnit::Seconds, TimeUnit::Minutes, TimeUnit::Hours, TimeUnit::Days,
                        TimeUnit::Weeks, TimeUnit::Months, TimeUnit::Years }) {
        combo->addItem(timeUnitDisplayName(unit), static_cast<int>(unit));
    }
}

}

BookContentPage::BookContentPage(BookSession &session, ThemeManager &themeManager, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_themeManager(themeManager)
{
    auto *addButton = new QToolButton;
    addButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));
    addButton->setToolTip(tr("Add"));
    addButton->setPopupMode(QToolButton::InstantPopup);

    auto *addMenu = new QMenu(addButton);
    QAction *addChapterAction = addMenu->addAction(tr("Chapter"));
    QAction *addInterstitialAction = addMenu->addAction(tr("Interstitial"));
    addMenu->addSeparator();
    QAction *importAction = addMenu->addAction(tr("Import from File..."));
    addButton->setMenu(addMenu);

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(addButton);

    m_list = new QListWidget;
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *listLayout = new QVBoxLayout;
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->addLayout(toolbarLayout);
    listLayout->addWidget(m_list, 1);
    m_listPane = new QWidget;
    m_listPane->setLayout(listLayout);

    // --- Editor pane: the default, always-visible way to change a
    // chapter/interstitial's content, distinct from the "Create Review"
    // diff workflow below. Header row: state badge, editable title, and a
    // "Create Review" button so that action isn't only reachable through
    // the list's context menu. ---
    m_editorStateBadge = new QLabel;
    m_editorStateBadge->setFixedSize(14, 14);
    m_editorStateBadge->setVisible(false);

    m_editorTitleEdit = new QLineEdit;
    m_editorTitleEdit->setPlaceholderText(tr("Select an item to edit"));
    m_editorTitleEdit->setFrame(false);
    m_editorTitleEdit->setEnabled(false);
    QFont editorTitleFont = m_editorTitleEdit->font();
    editorTitleFont.setBold(true);
    editorTitleFont.setPointSize(editorTitleFont.pointSize() + 4);
    m_editorTitleEdit->setFont(editorTitleFont);

    m_reviewButton = new QPushButton(tr("Create Review"));
    m_reviewButton->setEnabled(false);

    auto *titleRowLayout = new QHBoxLayout;
    titleRowLayout->addWidget(m_editorStateBadge);
    titleRowLayout->addWidget(m_editorTitleEdit, 1);
    titleRowLayout->addWidget(m_reviewButton);

    // --- Interstitial-only flags row: kind/title/page-break/TOC/page-
    // numbering (see Interstitial.h). Hidden entirely while a Chapter is
    // selected -- none of this applies to it. ---
    m_interstitialKindCombo = new QComboBox;
    for (auto kind : { Interstitial::Kind::Part, Interstitial::Kind::Dedication,
                        Interstitial::Kind::Epigraph, Interstitial::Kind::Prologue,
                        Interstitial::Kind::Foreword, Interstitial::Kind::Afterword,
                        Interstitial::Kind::Acknowledgments, Interstitial::Kind::Custom }) {
        m_interstitialKindCombo->addItem(interstitialKindDisplayName(kind), static_cast<int>(kind));
    }

    m_interstitialTitleEdit = new QLineEdit;

    auto *flagsForm = new QFormLayout;
    flagsForm->addRow(tr("Type:"), m_interstitialKindCombo);
    flagsForm->addRow(tr("Title:"), m_interstitialTitleEdit);

    m_pageBreakBeforeCheck = new QCheckBox(tr("Page break before"));
    m_pageBreakAfterCheck = new QCheckBox(tr("Page break after"));
    m_includeInTocCheck = new QCheckBox(tr("Include in table of contents"));
    m_includeInPageNumberingCheck = new QCheckBox(tr("Include in page numbering"));

    auto *flagsCheckboxRow = new QHBoxLayout;
    flagsCheckboxRow->addWidget(m_pageBreakBeforeCheck);
    flagsCheckboxRow->addWidget(m_pageBreakAfterCheck);
    flagsCheckboxRow->addWidget(m_includeInTocCheck);
    flagsCheckboxRow->addWidget(m_includeInPageNumberingCheck);
    flagsCheckboxRow->addStretch();

    auto *flagsLayout = new QVBoxLayout;
    flagsLayout->setContentsMargins(0, 0, 0, 0);
    flagsLayout->addLayout(flagsForm);
    flagsLayout->addLayout(flagsCheckboxRow);

    m_interstitialFlagsPanel = new QWidget;
    m_interstitialFlagsPanel->setLayout(flagsLayout);
    m_interstitialFlagsPanel->setVisible(false);

    // --- Chapter-only chronology panel: whether this chapter has a place
    // in the book's chronology at all, and if so, its duration/position
    // (see Chapter::includedInChronology()/duration()/position(), and
    // ChronologyPage, which only ever reads these). Hidden entirely while
    // an Interstitial is selected -- mirrors m_interstitialFlagsPanel. ---
    m_chronologyIncludedCheck = new QCheckBox(tr("Show this chapter on the chronology timeline"));

    m_chronologyDurationSpin = new QSpinBox;
    m_chronologyDurationSpin->setRange(0, kChronologyValueRange);
    m_chronologyDurationUnitCombo = new QComboBox;
    fillTimeUnitCombo(m_chronologyDurationUnitCombo);

    auto *durationRow = new QHBoxLayout;
    durationRow->addWidget(m_chronologyDurationSpin, 1);
    durationRow->addWidget(m_chronologyDurationUnitCombo);

    // Position may be negative -- "time 0" is just an arbitrary reference
    // point, not necessarily this chapter's actual start (see EventDialog's
    // identical note on ChronologyEvent::position()).
    m_chronologyPositionSpin = new QSpinBox;
    m_chronologyPositionSpin->setRange(-kChronologyValueRange, kChronologyValueRange);
    m_chronologyPositionUnitCombo = new QComboBox;
    fillTimeUnitCombo(m_chronologyPositionUnitCombo);

    auto *positionRow = new QHBoxLayout;
    positionRow->addWidget(m_chronologyPositionSpin, 1);
    positionRow->addWidget(m_chronologyPositionUnitCombo);

    auto *chronologyForm = new QFormLayout;
    chronologyForm->addRow(tr("Duration:"), durationRow);
    chronologyForm->addRow(tr("Position (from time 0):"), positionRow);

    m_chronologyFieldsRow = new QWidget;
    m_chronologyFieldsRow->setLayout(chronologyForm);

    auto *chronologyLayout = new QVBoxLayout;
    chronologyLayout->setContentsMargins(0, 0, 0, 0);
    chronologyLayout->addWidget(m_chronologyIncludedCheck);
    chronologyLayout->addWidget(m_chronologyFieldsRow);

    m_chronologyPanel = new QWidget;
    m_chronologyPanel->setLayout(chronologyLayout);
    m_chronologyPanel->setVisible(false);

    m_editor = new QTextEdit;
    m_editor->setEnabled(false);
    m_editor->setAcceptRichText(true);
    installRichTextShortcuts(m_editor);

    // Everything about the item other than its text, grouped so focus mode
    // can hide it in one go.
    m_headerPane = new QWidget;
    auto *headerLayout = new QVBoxLayout(m_headerPane);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->addLayout(titleRowLayout);
    headerLayout->addWidget(m_interstitialFlagsPanel);
    headerLayout->addWidget(m_chronologyPanel);

    auto *toolbar = new EditorToolbar(m_editor);
    toolbar->setEnabled(false);
    connect(this, &BookContentPage::editorAvailabilityChanged, toolbar, &QWidget::setEnabled);

    auto makeToolbarButton = [](const QString &text, const QString &toolTip, bool checkable) {
        auto *button = new QToolButton;
        button->setText(text);
        button->setToolTip(toolTip);
        button->setCheckable(checkable);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        return button;
    };
    QToolButton *findButton = makeToolbarButton(tr("Find"), tr("Find and replace in this chapter (Ctrl+F, Ctrl+H)"), false);
    m_referenceButton = makeToolbarButton(tr("Reference"),
        tr("Show the chapter's summary and notes, and your characters and locations, beside the text"), true);
    m_focusButton = makeToolbarButton(tr("Focus"), tr("Distraction-free writing (F11)"), true);
    toolbar->addTrailingWidget(findButton);
    toolbar->addTrailingWidget(m_referenceButton);
    toolbar->addTrailingWidget(m_focusButton);

    m_findBar = FindReplaceBar::installOn(m_editor);

    m_wordCountLabel = new QLabel;
    m_wordCountLabel->setAlignment(Qt::AlignRight);

    auto *editorLayout = new QVBoxLayout;
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->addWidget(m_headerPane);
    editorLayout->addWidget(toolbar);
    editorLayout->addWidget(m_editor, 1);
    editorLayout->addWidget(m_findBar);
    editorLayout->addWidget(m_wordCountLabel);
    auto *editorPane = new QWidget;
    editorPane->setLayout(editorLayout);

    m_referencePanel = new ReferencePanel(m_session);
    m_referencePanel->setVisible(false);

    auto *splitter = new QSplitter;
    splitter->addWidget(m_listPane);
    splitter->addWidget(editorPane);
    splitter->addWidget(m_referencePanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    splitter->setSizes({260, 640, 320});

    m_reviewPanel = new ReviewPanel;

    m_stack = new QStackedWidget;
    m_stack->addWidget(splitter);      // index 0: list + editor view
    m_stack->addWidget(m_reviewPanel); // index 1: review view

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(m_stack);

    connect(addChapterAction, &QAction::triggered, this, &BookContentPage::onAddChapterClicked);
    connect(addInterstitialAction, &QAction::triggered, this, &BookContentPage::onAddInterstitialClicked);
    connect(importAction, &QAction::triggered, this, &BookContentPage::onImportManuscriptClicked);
    connect(findButton, &QToolButton::clicked, this, [this] { m_findBar->open(true); });
    connect(m_referenceButton, &QToolButton::toggled, m_referencePanel, &QWidget::setVisible);
    connect(m_focusButton, &QToolButton::clicked, this, &BookContentPage::focusModeToggleRequested);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &BookContentPage::onContextMenuRequested);
    connect(m_list, &QListWidget::currentItemChanged, this, &BookContentPage::onCurrentItemChanged);
    // Qt's internal-move drag-and-drop is still unwinding its own bookkeeping
    // (selection/scroll state referencing the just-moved rows) at the exact
    // instant rowsMoved fires -- mutating Book::items() and emitting
    // markDirty()/changed() synchronously from inside that signal reliably
    // crashed the app. Deferring the actual resync to the next event-loop
    // turn lets Qt's drag machinery finish first.
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this] {
        QTimer::singleShot(0, this, &BookContentPage::onListReordered);
    });
    connect(m_editor, &QTextEdit::textChanged, this, &BookContentPage::onEditorTextChanged);
    connect(m_editorTitleEdit, &QLineEdit::textEdited, this, &BookContentPage::onTitleEdited);
    connect(m_reviewButton, &QPushButton::clicked, this, [this] { startReview(m_editingItemId); });
    connect(m_reviewPanel, &ReviewPanel::confirmed, this, &BookContentPage::onReviewConfirmed);
    connect(m_reviewPanel, &ReviewPanel::discarded, this, &BookContentPage::onReviewDiscarded);
    connect(&m_themeManager, &ThemeManager::themeChanged, this, &BookContentPage::refreshStateColors);

    connect(m_interstitialKindCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BookContentPage::onInterstitialKindChanged);
    connect(m_interstitialTitleEdit, &QLineEdit::textEdited, this, &BookContentPage::onInterstitialTitleEdited);

    connect(m_pageBreakBeforeCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (auto *interstitial = dynamic_cast<Interstitial *>(findItemById(m_editingItemId))) {
            interstitial->setPageBreakBefore(checked);
            m_session.markDirty();
        }
    });
    connect(m_pageBreakAfterCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (auto *interstitial = dynamic_cast<Interstitial *>(findItemById(m_editingItemId))) {
            interstitial->setPageBreakAfter(checked);
            m_session.markDirty();
        }
    });
    connect(m_includeInTocCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (auto *interstitial = dynamic_cast<Interstitial *>(findItemById(m_editingItemId))) {
            interstitial->setIncludeInTableOfContents(checked);
            m_session.markDirty();
        }
    });
    connect(m_includeInPageNumberingCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (auto *interstitial = dynamic_cast<Interstitial *>(findItemById(m_editingItemId))) {
            interstitial->setIncludeInPageNumbering(checked);
            m_session.markDirty();
        }
    });

    connect(m_chronologyIncludedCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_chronologyFieldsRow->setEnabled(checked);
        if (auto *chapter = dynamic_cast<Chapter *>(findItemById(m_editingItemId))) {
            chapter->setIncludedInChronology(checked);
            m_session.markDirty();
        }
    });
    connect(m_chronologyDurationSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &BookContentPage::applyChronologyFields);
    connect(m_chronologyDurationUnitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BookContentPage::applyChronologyFields);
    connect(m_chronologyPositionSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &BookContentPage::applyChronologyFields);
    connect(m_chronologyPositionUnitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BookContentPage::applyChronologyFields);

    refreshList();
}

void BookContentPage::updateListItemText(QListWidgetItem *listItem, BookItem *item)
{
    listItem->setText(item->name());

    if (auto *chapter = dynamic_cast<Chapter *>(item)) {
        listItem->setIcon(stateColorIcon(chapterStateColor(chapter->state(), m_themeManager.current())));
        listItem->setToolTip(chapterStateDisplayName(chapter->state()));
    } else {
        listItem->setIcon(QIcon());
        listItem->setToolTip(QString());
    }
}

void BookContentPage::refreshList()
{
    m_list->clear();

    QListWidgetItem *itemToReselect = nullptr;
    for (const auto &itemPtr : m_session.book().items()) {
        BookItem *item = itemPtr.get();

        auto *listItem = new QListWidgetItem;
        listItem->setData(Qt::UserRole, item->id());
        updateListItemText(listItem, item);
        m_list->addItem(listItem);

        if (item->id() == m_editingItemId)
            itemToReselect = listItem;
    }

    if (itemToReselect)
        m_list->setCurrentItem(itemToReselect);
    else if (m_list->count() > 0)
        m_list->setCurrentRow(0);
    else
        loadEditorFor(nullptr);
}

void BookContentPage::refreshStateColors()
{
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *listItem = m_list->item(row);
        if (BookItem *item = findItemById(listItem->data(Qt::UserRole).toInt()))
            updateListItemText(listItem, item);
    }

    if (auto *chapter = dynamic_cast<Chapter *>(findItemById(m_editingItemId)))
        m_editorStateBadge->setStyleSheet(
            QStringLiteral("border-radius: 7px; background-color: %1;")
                .arg(chapterStateColor(chapter->state(), m_themeManager.current()).name()));
}

void BookContentPage::onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)
    loadEditorFor(current ? findItemById(current->data(Qt::UserRole).toInt()) : nullptr);
}

void BookContentPage::loadEditorFor(BookItem *item)
{
    const QSignalBlocker editorBlocker(m_editor);
    const QSignalBlocker titleBlocker(m_editorTitleEdit);
    const QSignalBlocker kindBlocker(m_interstitialKindCombo);
    const QSignalBlocker interstitialTitleBlocker(m_interstitialTitleEdit);
    const QSignalBlocker pageBreakBeforeBlocker(m_pageBreakBeforeCheck);
    const QSignalBlocker pageBreakAfterBlocker(m_pageBreakAfterCheck);
    const QSignalBlocker tocBlocker(m_includeInTocCheck);
    const QSignalBlocker pageNumberingBlocker(m_includeInPageNumberingCheck);
    const QSignalBlocker chronologyIncludedBlocker(m_chronologyIncludedCheck);
    const QSignalBlocker chronologyDurationBlocker(m_chronologyDurationSpin);
    const QSignalBlocker chronologyDurationUnitBlocker(m_chronologyDurationUnitCombo);
    const QSignalBlocker chronologyPositionBlocker(m_chronologyPositionSpin);
    const QSignalBlocker chronologyPositionUnitBlocker(m_chronologyPositionUnitCombo);

    if (!item) {
        m_editingItemId = -1;
        m_editorTitleEdit->clear();
        m_editorTitleEdit->setEnabled(false);
        m_editorStateBadge->setVisible(false);
        m_interstitialFlagsPanel->setVisible(false);
        m_chronologyPanel->setVisible(false);
        m_reviewButton->setEnabled(false);
        m_editor->clear();
        m_editor->setEnabled(false);
        m_referencePanel->setItem(-1);
        emit editorAvailabilityChanged(false);
        updateWordCountLabel();
        return;
    }

    m_editingItemId = item->id();
    m_editorTitleEdit->setText(item->name());
    m_editorTitleEdit->setEnabled(true);
    m_reviewButton->setEnabled(true);
    m_editor->setEnabled(true);
    m_editor->setMarkdown(escapeMarkdownAngleBracketHazard(item->reviewContent()));
    m_referencePanel->setItem(item->id());
    emit editorAvailabilityChanged(true);
    updateWordCountLabel();

    if (auto *chapter = dynamic_cast<Chapter *>(item)) {
        m_editorStateBadge->setStyleSheet(
            QStringLiteral("border-radius: 7px; background-color: %1;")
                .arg(chapterStateColor(chapter->state(), m_themeManager.current()).name()));
        m_editorStateBadge->setToolTip(chapterStateDisplayName(chapter->state()));
        m_editorStateBadge->setVisible(true);
        m_interstitialFlagsPanel->setVisible(false);

        m_chronologyIncludedCheck->setChecked(chapter->includedInChronology());
        m_chronologyFieldsRow->setEnabled(chapter->includedInChronology());
        m_chronologyDurationSpin->setValue(chapter->duration().value());
        m_chronologyDurationUnitCombo->setCurrentIndex(
            m_chronologyDurationUnitCombo->findData(static_cast<int>(chapter->duration().unit())));
        m_chronologyPositionSpin->setValue(chapter->position().value());
        m_chronologyPositionUnitCombo->setCurrentIndex(
            m_chronologyPositionUnitCombo->findData(static_cast<int>(chapter->position().unit())));
        m_chronologyPanel->setVisible(true);
    } else if (auto *interstitial = dynamic_cast<Interstitial *>(item)) {
        m_editorStateBadge->setVisible(false);
        m_chronologyPanel->setVisible(false);

        m_interstitialKindCombo->setCurrentIndex(
            m_interstitialKindCombo->findData(static_cast<int>(interstitial->kind())));

        const bool isPart = interstitial->kind() == Interstitial::Kind::Part;
        m_interstitialTitleEdit->setText(interstitial->title());
        m_interstitialTitleEdit->setEnabled(!isPart);
        m_interstitialTitleEdit->setPlaceholderText(
            isPart ? tr("Computed automatically for Parts") : QString());

        m_pageBreakBeforeCheck->setChecked(interstitial->pageBreakBefore());
        m_pageBreakAfterCheck->setChecked(interstitial->pageBreakAfter());
        m_includeInTocCheck->setChecked(interstitial->includeInTableOfContents());
        m_includeInPageNumberingCheck->setChecked(interstitial->includeInPageNumbering());

        m_interstitialFlagsPanel->setVisible(true);
    } else {
        m_editorStateBadge->setVisible(false);
        m_interstitialFlagsPanel->setVisible(false);
        m_chronologyPanel->setVisible(false);
    }
}

void BookContentPage::applyChronologyFields()
{
    auto *chapter = dynamic_cast<Chapter *>(findItemById(m_editingItemId));
    if (!chapter)
        return;

    chapter->setDuration(TimeValue(m_chronologyDurationSpin->value(),
        static_cast<TimeUnit>(m_chronologyDurationUnitCombo->currentData().toInt())));
    chapter->setPosition(TimeValue(m_chronologyPositionSpin->value(),
        static_cast<TimeUnit>(m_chronologyPositionUnitCombo->currentData().toInt())));
    m_session.markDirty();
}

void BookContentPage::onEditorTextChanged()
{
    BookItem *item = findItemById(m_editingItemId);
    if (!item)
        return;

    item->setReviewContent(escapeMarkdownAngleBracketHazard(m_editor->toMarkdown()));
    m_session.markDirty();
    m_session.recordWordCountSample();
    updateWordCountLabel();
}

void BookContentPage::updateWordCountLabel()
{
    if (m_editingItemId == -1) {
        m_wordCountLabel->clear();
        return;
    }

    const QLocale locale;
    m_wordCountLabel->setText(tr("%1 words here  -  %2 words in the book")
        .arg(locale.toString(m_session.wordCountOf(m_editingItemId)),
             locale.toString(m_session.totalWordCount())));
}

void BookContentPage::revealItem(int itemId, const QString &searchText)
{
    if (m_reviewingItemId != -1)
        return; // a review is on screen -- finishing or discarding it is the writer's call

    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->item(row)->data(Qt::UserRole).toInt() == itemId) {
            m_list->setCurrentRow(row);
            break;
        }
    }
    if (m_editingItemId == itemId && !searchText.isEmpty())
        m_findBar->findText(searchText);
}

void BookContentPage::setFocusMode(bool enabled)
{
    m_focusMode = enabled;
    m_listPane->setVisible(!enabled);
    m_headerPane->setVisible(!enabled);
    m_referencePanel->setVisible(!enabled && m_referenceButton->isChecked());
    m_referenceButton->setEnabled(!enabled);
    m_focusButton->setChecked(enabled);
    if (enabled)
        m_editor->setFocus();
}

void BookContentPage::onImportManuscriptClicked()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Import Manuscript"), QString(),
                                                      ManuscriptImporter::fileDialogFilter());
    if (path.isEmpty())
        return;

    const ManuscriptImporter::Result result = ManuscriptImporter::importFile(path);
    if (!result.ok) {
        QMessageBox::warning(this, tr("Import Manuscript"), result.errorMessage);
        return;
    }
    if (result.chapters.isEmpty()) {
        QMessageBox::information(this, tr("Import Manuscript"), tr("That file has no text to import."));
        return;
    }

    // Appended after the current selection, in file order -- the same place
    // a single new chapter would go (see addItem()).
    auto &items = m_session.book().items();
    auto insertAt = std::find_if(items.begin(), items.end(),
        [this](const auto &p) { return p->id() == m_editingItemId; });
    size_t index = insertAt == items.end() ? items.size() : static_cast<size_t>(insertAt - items.begin()) + 1;

    int firstNewId = -1;
    for (const ManuscriptImporter::ImportedChapter &imported : result.chapters) {
        auto chapter = std::make_unique<Chapter>(m_session.allocateItemId(), imported.title);
        chapter->setContent(escapeMarkdownAngleBracketHazard(imported.markdown));
        if (firstNewId == -1)
            firstNewId = chapter->id();
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(index++), std::move(chapter));
    }

    m_editingItemId = firstNewId;
    m_session.book().renumberParts();
    m_session.markDirty();
    m_session.recordWordCountSample();
    refreshList();

    QMessageBox::information(this, tr("Import Manuscript"),
        tr("%n chapter(s) imported.", nullptr, static_cast<int>(result.chapters.size())));
}

void BookContentPage::onTitleEdited(const QString &text)
{
    BookItem *item = findItemById(m_editingItemId);
    if (!item)
        return;

    item->setName(text);
    m_session.markDirty();

    if (QListWidgetItem *listItem = m_list->currentItem())
        updateListItemText(listItem, item);
}

void BookContentPage::onInterstitialKindChanged(int index)
{
    auto *interstitial = dynamic_cast<Interstitial *>(findItemById(m_editingItemId));
    if (!interstitial)
        return;

    const auto kind = static_cast<Interstitial::Kind>(m_interstitialKindCombo->itemData(index).toInt());
    interstitial->setKind(kind);
    // Part numbering and (for Part) title(), plus Kind::Part's content()
    // clear, are side effects only Book/loadEditorFor know how to redo --
    // see Interstitial::setKind()'s and Book::renumberParts()'s own docs.
    m_session.book().renumberParts();
    m_session.markDirty();

    loadEditorFor(interstitial);
    if (QListWidgetItem *listItem = m_list->currentItem())
        updateListItemText(listItem, interstitial);
}

void BookContentPage::onInterstitialTitleEdited(const QString &text)
{
    auto *interstitial = dynamic_cast<Interstitial *>(findItemById(m_editingItemId));
    if (!interstitial)
        return;

    interstitial->setTitle(text);
    m_session.markDirty();
}

BookItem *BookContentPage::findItemById(int id)
{
    for (auto &itemPtr : m_session.book().items()) {
        if (itemPtr->id() == id)
            return itemPtr.get();
    }
    return nullptr;
}

void BookContentPage::addItem(std::unique_ptr<BookItem> item)
{
    auto &items = m_session.book().items();

    // Insert right after whatever's currently selected/being edited, so new
    // items land where the user is looking rather than always at the end;
    // falls back to appending when nothing is selected (e.g. an empty list).
    auto currentIt = std::find_if(items.begin(), items.end(),
        [this](const auto &p) { return p->id() == m_editingItemId; });

    m_editingItemId = item->id();
    if (currentIt != items.end())
        items.insert(currentIt + 1, std::move(item));
    else
        items.push_back(std::move(item));

    m_session.book().renumberParts();
    m_session.markDirty();
    refreshList();
}

void BookContentPage::onAddChapterClicked()
{
    addItem(std::make_unique<Chapter>(m_session.allocateItemId(), tr("New Chapter")));
}

void BookContentPage::onAddInterstitialClicked()
{
    addItem(std::make_unique<Interstitial>(m_session.allocateItemId(), tr("New Interstitial")));
}

void BookContentPage::onListReordered()
{
    // Simplest correct approach: rather than reconstructing the move from
    // QAbstractItemModel::rowsMoved's (source, destination) parameters --
    // whose exact semantics are easy to get subtly wrong -- just read the
    // list's current visual order back out (each row still carries its
    // item's id in Qt::UserRole, untouched by the drag) and rebuild
    // Book::items() to match it exactly.
    std::vector<std::unique_ptr<BookItem>> reordered;
    reordered.reserve(static_cast<size_t>(m_list->count()));

    auto &items = m_session.book().items();
    for (int row = 0; row < m_list->count(); ++row) {
        const int id = m_list->item(row)->data(Qt::UserRole).toInt();
        auto it = std::find_if(items.begin(), items.end(),
                                [id](const auto &p) { return p->id() == id; });
        if (it != items.end())
            reordered.push_back(std::move(*it));
    }

    items = std::move(reordered);
    m_session.book().renumberParts();
    m_session.markDirty();
}

void BookContentPage::onContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *listItem = m_list->itemAt(pos);
    if (!listItem)
        return;

    const int id = listItem->data(Qt::UserRole).toInt();
    BookItem *item = findItemById(id);
    if (!item)
        return;

    QMenu menu(this);
    QAction *reviewAction = menu.addAction(tr("Create Review"));

    QMenu *stateMenu = nullptr;
    QList<QAction *> stateActions;
    if (auto *chapter = dynamic_cast<Chapter *>(item)) {
        stateMenu = menu.addMenu(tr("Change State"));
        for (auto state : { Chapter::State::NotStarted, Chapter::State::Started,
                             Chapter::State::PendingRevision, Chapter::State::Finished }) {
            QAction *action = stateMenu->addAction(
                stateColorIcon(chapterStateColor(state, m_themeManager.current())),
                chapterStateDisplayName(state));
            action->setData(static_cast<int>(state));
            action->setCheckable(true);
            action->setChecked(chapter->state() == state);
            stateActions.append(action);
        }
    }

    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_list->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == reviewAction) {
        startReview(id);
        return;
    }

    if (chosen == deleteAction) {
        const auto confirmed = QMessageBox::question(this, tr("Delete"),
            tr("Delete \"%1\"? This cannot be undone.").arg(item->name()));
        if (confirmed != QMessageBox::Yes)
            return;

        auto &items = m_session.book().items();
        items.erase(std::remove_if(items.begin(), items.end(),
                                    [id](const auto &p) { return p->id() == id; }),
                    items.end());
        m_session.book().renumberParts();
        m_session.markDirty();
        refreshList();
        return;
    }

    if (stateActions.contains(chosen)) {
        auto *chapter = dynamic_cast<Chapter *>(item);
        chapter->setState(static_cast<Chapter::State>(chosen->data().toInt()));
        m_session.markDirty();
        refreshList();
    }
}

void BookContentPage::startReview(int itemId)
{
    if (m_reviewingItemId != -1) {
        QMessageBox::information(this, tr("Review in Progress"),
            tr("Confirm or discard the current review before starting another."));
        return;
    }

    BookItem *item = findItemById(itemId);
    if (!item)
        return;

    m_reviewingItemId = itemId;
    m_reviewPanel->startReview(item->name(), item->reviewContent());
    m_stack->setCurrentWidget(m_reviewPanel);
}

void BookContentPage::onReviewConfirmed(const QString &draftContent)
{
    if (BookItem *item = findItemById(m_reviewingItemId)) {
        item->setReviewContent(draftContent);
        m_session.markDirty();
        m_session.recordWordCountSample();
    }
    m_reviewingItemId = -1;
    m_stack->setCurrentIndex(0);
    refreshList();
}

void BookContentPage::onReviewDiscarded()
{
    m_reviewingItemId = -1;
    m_stack->setCurrentIndex(0);
}
