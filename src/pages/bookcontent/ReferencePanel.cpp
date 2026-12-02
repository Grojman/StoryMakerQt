#include "ReferencePanel.h"

#include "../../models/items/Chapter.h"
#include "../../models/items/Character.h"
#include "../../models/items/Location.h"
#include "../../services/booksession/BookSession.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTextEdit>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kSearchTextRole = Qt::UserRole + 1;

Chapter *chapterById(BookSession &session, int id)
{
    for (auto &item : session.book().items()) {
        if (item->id() == id)
            return dynamic_cast<Chapter *>(item.get());
    }
    return nullptr;
}

// "## Heading\n\nbody" for a non-empty rich-text field, nothing otherwise.
QString section(const QString &heading, const QString &markdown)
{
    if (markdown.trimmed().isEmpty())
        return QString();
    return QStringLiteral("\n\n### %1\n\n%2").arg(heading, markdown);
}

QString detailsList(const QVector<DataEntry> &data)
{
    QString out;
    for (const DataEntry &entry : data) {
        if (entry.key().isEmpty() && entry.value().isEmpty())
            continue;
        out += QStringLiteral("- **%1:** %2\n").arg(entry.key(), entry.value());
    }
    return out;
}

}

ReferencePanel::ReferencePanel(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    // --- Chapter tab ---
    m_summaryEdit = new QTextEdit;
    m_summaryEdit->setPlaceholderText(tr("What happens in this chapter"));
    installRichTextShortcuts(m_summaryEdit);

    m_notesEdit = new QTextEdit;
    m_notesEdit->setPlaceholderText(tr("Reminders, things to fix, ideas"));
    installRichTextShortcuts(m_notesEdit);

    auto *chapterFields = new QWidget;
    auto *chapterLayout = new QVBoxLayout(chapterFields);
    chapterLayout->addWidget(new QLabel(tr("Summary")));
    chapterLayout->addWidget(m_summaryEdit, 1);
    chapterLayout->addWidget(new QLabel(tr("Notes")));
    chapterLayout->addWidget(m_notesEdit, 1);

    auto *noChapterLabel = new QLabel(tr("Select a chapter to see its summary and notes."));
    noChapterLabel->setAlignment(Qt::AlignCenter);
    noChapterLabel->setWordWrap(true);

    m_chapterStack = new QStackedWidget;
    m_chapterStack->addWidget(noChapterLabel); // index 0
    m_chapterStack->addWidget(chapterFields);  // index 1

    m_tabs = new QTabWidget;
    m_tabs->addTab(m_chapterStack, tr("Chapter"));
    m_tabs->addTab(makeElementTab(Kind::Characters, m_characters), tr("Characters"));
    m_tabs->addTab(makeElementTab(Kind::Locations, m_locations), tr("Locations"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tabs);

    connect(m_summaryEdit, &QTextEdit::textChanged, this, [this] {
        if (Chapter *chapter = chapterById(m_session, m_itemId)) {
            chapter->setSummary(escapeMarkdownAngleBracketHazard(m_summaryEdit->toMarkdown()));
            m_session.markDirty();
        }
    });
    connect(m_notesEdit, &QTextEdit::textChanged, this, [this] {
        if (Chapter *chapter = chapterById(m_session, m_itemId)) {
            chapter->setNotes(escapeMarkdownAngleBracketHazard(m_notesEdit->toMarkdown()));
            m_session.markDirty();
        }
    });
}

QWidget *ReferencePanel::makeElementTab(Kind kind, ElementTab &tab)
{
    tab.filterEdit = new QLineEdit;
    tab.filterEdit->setPlaceholderText(tr("Filter by name or tag"));
    tab.filterEdit->setClearButtonEnabled(true);

    tab.list = new QListWidget;
    tab.details = new QTextBrowser;
    tab.details->setOpenLinks(false);

    auto *splitter = new QSplitter(Qt::Vertical);
    splitter->addWidget(tab.list);
    splitter->addWidget(tab.details);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);

    auto *widget = new QWidget;
    auto *layout = new QVBoxLayout(widget);
    layout->addWidget(tab.filterEdit);
    layout->addWidget(splitter, 1);

    connect(tab.filterEdit, &QLineEdit::textChanged, this, [this, &tab] { applyFilter(tab); });
    connect(tab.list, &QListWidget::currentRowChanged, this, [this, kind, &tab] { showDetails(kind, tab); });
    return widget;
}

void ReferencePanel::setItem(int itemId)
{
    m_itemId = itemId;
    loadChapterFields();
    if (isVisible())
        refresh();
}

void ReferencePanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    loadChapterFields();
    refresh();
}

void ReferencePanel::loadChapterFields()
{
    const QSignalBlocker summaryBlocker(m_summaryEdit);
    const QSignalBlocker notesBlocker(m_notesEdit);

    if (Chapter *chapter = chapterById(m_session, m_itemId)) {
        m_summaryEdit->setMarkdown(escapeMarkdownAngleBracketHazard(chapter->summary()));
        m_notesEdit->setMarkdown(escapeMarkdownAngleBracketHazard(chapter->notes()));
        m_chapterStack->setCurrentIndex(1);
    } else {
        m_summaryEdit->clear();
        m_notesEdit->clear();
        m_chapterStack->setCurrentIndex(0);
    }
}

void ReferencePanel::refresh()
{
    refreshElementTab(Kind::Characters, m_characters);
    refreshElementTab(Kind::Locations, m_locations);
}

void ReferencePanel::refreshElementTab(Kind kind, ElementTab &tab)
{
    QString content;
    for (const auto &item : m_session.book().items()) {
        if (item->id() == m_itemId)
            content = item->reviewContent();
    }

    const int previousId = tab.list->currentItem() ? tab.list->currentItem()->data(Qt::UserRole).toInt() : -1;

    struct Entry
    {
        int id;
        QString name;
        QStringList tags;
        bool mentioned;
    };
    QVector<Entry> entries;
    auto add = [&](int id, const QString &name, const QStringList &tags) {
        const bool mentioned = !name.trimmed().isEmpty() && content.contains(name.trimmed(), Qt::CaseInsensitive);
        entries.append({ id, name, tags, mentioned });
    };
    if (kind == Kind::Characters) {
        for (const Character &character : m_session.book().characters())
            add(character.id(), character.name(), character.tags());
    } else {
        for (const Location &location : m_session.book().locations())
            add(location.id(), location.name(), location.tags());
    }

    // Mentioned in this chapter first; book order within each group.
    std::stable_sort(entries.begin(), entries.end(),
                     [](const Entry &a, const Entry &b) { return a.mentioned && !b.mentioned; });

    const QSignalBlocker blocker(tab.list);
    tab.list->clear();
    QListWidgetItem *toSelect = nullptr;
    for (const Entry &entry : entries) {
        const QString name = entry.name.isEmpty() ? tr("(Unnamed)") : entry.name;
        auto *listItem = new QListWidgetItem(name);
        listItem->setData(Qt::UserRole, entry.id);
        listItem->setData(kSearchTextRole, name + QLatin1Char(' ') + entry.tags.join(QLatin1Char(' ')));
        if (entry.mentioned) {
            QFont font = listItem->font();
            font.setBold(true);
            listItem->setFont(font);
            listItem->setToolTip(tr("Mentioned in this chapter"));
        }
        tab.list->addItem(listItem);
        if (entry.id == previousId)
            toSelect = listItem;
    }

    applyFilter(tab);
    if (toSelect)
        tab.list->setCurrentItem(toSelect);
    showDetails(kind, tab);
}

void ReferencePanel::applyFilter(ElementTab &tab)
{
    const QString needle = tab.filterEdit->text().trimmed();
    for (int row = 0; row < tab.list->count(); ++row) {
        QListWidgetItem *item = tab.list->item(row);
        item->setHidden(!needle.isEmpty()
                        && !item->data(kSearchTextRole).toString().contains(needle, Qt::CaseInsensitive));
    }
}

void ReferencePanel::showDetails(Kind kind, ElementTab &tab)
{
    QListWidgetItem *current = tab.list->currentItem();
    if (!current) {
        tab.details->setPlainText(kind == Kind::Characters
            ? tr("Select a character to see their sheet here.")
            : tr("Select a location to see its sheet here."));
        return;
    }
    const int id = current->data(Qt::UserRole).toInt();

    QString markdown;
    if (kind == Kind::Characters) {
        for (const Character &character : m_session.book().characters()) {
            if (character.id() != id)
                continue;
            markdown = QStringLiteral("## %1").arg(character.name());
            if (!character.tags().isEmpty())
                markdown += QStringLiteral("\n\n*%1*").arg(character.tags().join(QStringLiteral(", ")));
            markdown += section(tr("Description"), character.description());
            markdown += section(tr("Personality"), character.personality());
            markdown += section(tr("Objectives"), character.objectives());
            markdown += section(tr("Details"), detailsList(character.data()));
        }
    } else {
        for (const Location &location : m_session.book().locations()) {
            if (location.id() != id)
                continue;
            markdown = QStringLiteral("## %1").arg(location.name());
            if (!location.tags().isEmpty())
                markdown += QStringLiteral("\n\n*%1*").arg(location.tags().join(QStringLiteral(", ")));
            markdown += section(tr("Description"), location.description());
            markdown += section(tr("Details"), detailsList(location.data()));
        }
    }
    tab.details->setMarkdown(escapeMarkdownAngleBracketHazard(markdown));
}
