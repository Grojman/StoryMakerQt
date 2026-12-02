#include "SearchDialog.h"

#include "../NavPages.h"
#include "../workbench/WorkbenchStorage.h"
#include "../../models/TextStats.h"
#include "../../models/items/Chapter.h"
#include "../../models/items/Character.h"
#include "../../models/items/ChronologyEvent.h"
#include "../../models/items/Location.h"
#include "../../models/items/Note.h"
#include "../../models/items/Subplot.h"
#include "../../services/booksession/BookSession.h"

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QVBoxLayout>

namespace {

constexpr int kPageRole = Qt::UserRole;
constexpr int kIdRole = Qt::UserRole + 1;
constexpr int kMaxHits = 300;
constexpr int kSnippetContext = 45;

QString pageLabel(GroupID id)
{
    for (const NavPageInfo &page : NavPages::all()) {
        if (page.id == id)
            return page.label;
    }
    return QString();
}

// The text around the first match, on one line.
QString snippetAround(const QString &text, const QString &needle)
{
    const int at = text.indexOf(needle, 0, Qt::CaseInsensitive);
    if (at < 0)
        return QString();

    const int start = qMax(0, at - kSnippetContext);
    const int end = qMin(text.size(), at + needle.size() + kSnippetContext);
    QString snippet = text.mid(start, end - start).simplified();
    if (start > 0)
        snippet.prepend(QStringLiteral("…"));
    if (end < text.size())
        snippet.append(QStringLiteral("…"));
    return snippet;
}

}

std::optional<SearchDialog::Hit> SearchDialog::search(BookSession &session, QWidget *parent)
{
    SearchDialog dialog(session, parent);
    dialog.exec();
    return dialog.m_chosen;
}

SearchDialog::SearchDialog(BookSession &session, QWidget *parent)
    : QDialog(parent)
    , m_session(session)
{
    setWindowTitle(tr("Search the Book"));

    m_edit = new QLineEdit;
    m_edit->setPlaceholderText(tr("Search chapters, characters, locations, notes, plots..."));
    m_edit->setClearButtonEnabled(true);

    m_results = new QListWidget;
    m_results->setWordWrap(true);
    m_statusLabel = new QLabel;

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_edit);
    layout->addWidget(m_results, 1);
    layout->addWidget(m_statusLabel);

    connect(m_edit, &QLineEdit::textChanged, this, &SearchDialog::runSearch);
    connect(m_edit, &QLineEdit::returnPressed, this, [this] {
        if (m_results->count() > 0) {
            m_results->setCurrentRow(qMax(0, m_results->currentRow()));
            emit m_results->itemActivated(m_results->currentItem());
        }
    });
    connect(m_results, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (!item)
            return;
        Hit hit;
        hit.page = static_cast<GroupID>(item->data(kPageRole).toInt());
        hit.id = item->data(kIdRole).toInt();
        hit.searchText = m_edit->text().trimmed();
        m_chosen = hit;
        accept();
    });
    connect(m_results, &QListWidget::itemClicked, m_results, &QListWidget::itemActivated);

    resize(620, 480);
    runSearch();
}

void SearchDialog::addHit(GroupID page, int id, const QString &where, const QString &text, const QString &needle)
{
    if (m_results->count() >= kMaxHits || !text.contains(needle, Qt::CaseInsensitive))
        return;

    auto *item = new QListWidgetItem(QStringLiteral("%1  ›  %2\n%3")
        .arg(pageLabel(page), where, snippetAround(text, needle)));
    item->setData(kPageRole, static_cast<int>(page));
    item->setData(kIdRole, id);
    m_results->addItem(item);
}

void SearchDialog::searchWorkbench(const QString &dirPath, const QString &needle)
{
    const WorkbenchStorage storage(m_session.fileSession().contentDir + QLatin1Char('/')
                                   + QLatin1String(BookFileService::kWorkbenchDirName));
    for (const WorkbenchStorage::Entry &entry : storage.entries(dirPath.isEmpty() ? storage.rootDir() : dirPath)) {
        if (entry.isFolder) {
            searchWorkbench(entry.path, needle);
            continue;
        }
        addHit(GroupID::Workbench, -1, entry.title, entry.title, needle);
        addHit(GroupID::Workbench, -1, entry.title,
               TextStats::plainTextFromMarkdown(storage.readContent(entry.path)), needle);
    }
}

void SearchDialog::runSearch()
{
    m_results->clear();

    const QString needle = m_edit->text().trimmed();
    if (needle.size() < 2) {
        m_statusLabel->setText(tr("Type at least two characters."));
        return;
    }

    const Book &book = m_session.book();
    auto plain = [](const QString &markdown) { return TextStats::plainTextFromMarkdown(markdown); };

    for (const auto &item : book.items()) {
        addHit(GroupID::Chapters, item->id(), item->name(), item->name(), needle);
        addHit(GroupID::Chapters, item->id(), item->name(), plain(item->reviewContent()), needle);
        if (const auto *chapter = dynamic_cast<const Chapter *>(item.get())) {
            addHit(GroupID::Chapters, item->id(), tr("%1 (summary)").arg(item->name()), plain(chapter->summary()), needle);
            addHit(GroupID::Chapters, item->id(), tr("%1 (notes)").arg(item->name()), plain(chapter->notes()), needle);
        }
    }

    auto detailsText = [](const QVector<DataEntry> &data) {
        QString text;
        for (const DataEntry &entry : data)
            text += entry.key() + QStringLiteral(": ") + entry.value() + QLatin1Char('\n');
        return text;
    };

    for (const Character &character : book.characters()) {
        const QString all = character.name() + QLatin1Char('\n') + character.tags().join(QStringLiteral(", "))
            + QLatin1Char('\n') + plain(character.description()) + QLatin1Char('\n') + plain(character.personality())
            + QLatin1Char('\n') + plain(character.objectives()) + QLatin1Char('\n') + detailsText(character.data());
        addHit(GroupID::Characters, character.id(), character.name(), all, needle);
    }
    for (const Location &location : book.locations()) {
        const QString all = location.name() + QLatin1Char('\n') + location.tags().join(QStringLiteral(", "))
            + QLatin1Char('\n') + plain(location.description()) + QLatin1Char('\n') + detailsText(location.data());
        addHit(GroupID::Locations, location.id(), location.name(), all, needle);
    }
    for (const Note &note : book.notes())
        addHit(GroupID::Notes, -1, tr("Note"), note.name(), needle);
    for (const ChronologyEvent &event : book.chronology())
        addHit(GroupID::Chronology, -1, event.name(), event.name(), needle);

    addHit(GroupID::Plots, -1, tr("Main plot"), plain(book.mainPlotSummary()), needle);
    for (const Subplot &subplot : book.subplots()) {
        addHit(GroupID::Plots, subplot.id(), subplot.name(),
               subplot.name() + QLatin1Char('\n') + plain(subplot.summary()), needle);
    }

    searchWorkbench(QString(), needle);

    if (m_results->count() == 0)
        m_statusLabel->setText(tr("Nothing found."));
    else if (m_results->count() >= kMaxHits)
        m_statusLabel->setText(tr("Showing the first %1 results. Refine the search to narrow it down.").arg(kMaxHits));
    else
        m_statusLabel->setText(tr("%n result(s). Press Enter or click one to go there.", nullptr, m_results->count()));
}
