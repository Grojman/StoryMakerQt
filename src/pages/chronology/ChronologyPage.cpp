#include "ChronologyPage.h"

#include "EventDialog.h"
#include "TimelineWidget.h"
#include "../../models/items/Chapter.h"
#include "../../models/items/ChronologyEvent.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/thememanager/ThemeManager.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QLabel *makeSectionLabel(const QString &text)
{
    auto *label = new QLabel(text);
    QFont font = label->font();
    font.setBold(true);
    font.setPointSize(font.pointSize() + 1);
    label->setFont(font);
    return label;
}

TimelineWidget *makeTimeline(bool editable, QWidget *parent, QVBoxLayout *intoLayout)
{
    auto *timeline = new TimelineWidget(editable);

    auto *scrollArea = new QScrollArea(parent);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setMaximumHeight(260);
    scrollArea->setWidget(timeline);

    intoLayout->addWidget(scrollArea);
    return timeline;
}

}

ChronologyPage::ChronologyPage(BookSession &session, ThemeManager &themeManager, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_themeManager(themeManager)
{
    auto *addEventButton = new QPushButton(tr("Add Event"));

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(makeSectionLabel(tr("Chapters")));
    m_chapterTimeline = makeTimeline(/*editable=*/false, this, mainLayout);
    m_chapterTimeline->setEmptyText(
        tr("No chapters are placed in the chronology yet -- set a chapter's duration and position from the "
           "Book Content page to add it here."));

    auto *eventsHeaderLayout = new QHBoxLayout;
    eventsHeaderLayout->addWidget(makeSectionLabel(tr("Events")));
    eventsHeaderLayout->addStretch();
    eventsHeaderLayout->addWidget(addEventButton);
    mainLayout->addLayout(eventsHeaderLayout);

    m_eventsTimeline = makeTimeline(/*editable=*/true, this, mainLayout);
    m_eventsTimeline->setEmptyText(tr("No events yet -- click \"Add Event\" to place one on the timeline."));

    mainLayout->addStretch();

    connect(addEventButton, &QPushButton::clicked, this, &ChronologyPage::onAddEventClicked);
    connect(m_eventsTimeline, &TimelineWidget::editRequested, this, &ChronologyPage::onEventEditRequested);
    connect(m_eventsTimeline, &TimelineWidget::deleteRequested, this, &ChronologyPage::onEventDeleteRequested);
    connect(&m_themeManager, &ThemeManager::themeChanged, this, &ChronologyPage::refreshBarColors);

    refreshBarColors();
    refreshChapterTimeline();
    refreshEventsTimeline();
}

void ChronologyPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // A chapter's duration/position may have changed on BookContentPage
    // since this page was last shown -- re-derive its timeline now rather
    // than keeping it continuously in sync in the background.
    refreshChapterTimeline();
}

void ChronologyPage::refreshBarColors()
{
    const Theme &theme = m_themeManager.current();
    m_chapterTimeline->setBarColor(theme.accents.primary);
    m_eventsTimeline->setBarColor(theme.accents.info);
}

void ChronologyPage::refreshChapterTimeline()
{
    QVector<TimelineEntry> entries;
    for (const auto &itemPtr : m_session.book().items()) {
        auto *chapter = dynamic_cast<Chapter *>(itemPtr.get());
        if (!chapter || !chapter->includedInChronology())
            continue;

        TimelineEntry entry;
        entry.id = chapter->id();
        entry.title = chapter->name();
        entry.duration = chapter->duration();
        entry.position = chapter->position();
        entries.append(entry);
    }
    m_chapterTimeline->setEntries(std::move(entries));
}

void ChronologyPage::refreshEventsTimeline()
{
    QVector<TimelineEntry> entries;
    for (const ChronologyEvent &event : m_session.book().chronology()) {
        TimelineEntry entry;
        entry.id = event.id();
        entry.title = event.name();
        entry.duration = event.duration();
        entry.position = event.position();
        entries.append(entry);
    }
    m_eventsTimeline->setEntries(std::move(entries));
}

ChronologyEvent *ChronologyPage::findEventById(int id)
{
    QVector<ChronologyEvent> &events = m_session.book().chronology();
    for (ChronologyEvent &event : events) {
        if (event.id() == id)
            return &event;
    }
    return nullptr;
}

void ChronologyPage::onAddEventClicked()
{
    const auto result = EventDialog::getEvent(this, tr("New Event"));
    if (!result)
        return;

    ChronologyEvent event(m_session.allocateChronologyId(), result->name);
    event.setDuration(result->duration);
    event.setPosition(result->position);
    m_session.book().chronology().append(event);
    m_session.markDirty();

    refreshEventsTimeline();
}

void ChronologyPage::onEventEditRequested(int id)
{
    ChronologyEvent *event = findEventById(id);
    if (!event)
        return;

    EventDialog::Result initial;
    initial.name = event->name();
    initial.duration = event->duration();
    initial.position = event->position();

    const auto result = EventDialog::getEvent(this, tr("Edit Event"), initial);
    if (!result)
        return;

    event = findEventById(id);
    if (!event)
        return;

    event->setName(result->name);
    event->setDuration(result->duration);
    event->setPosition(result->position);
    m_session.markDirty();

    refreshEventsTimeline();
}

void ChronologyPage::onEventDeleteRequested(int id)
{
    ChronologyEvent *event = findEventById(id);
    if (!event)
        return;

    const auto confirmed = QMessageBox::question(this, tr("Delete Event"),
        tr("Delete \"%1\"? This cannot be undone.").arg(event->name()));
    if (confirmed != QMessageBox::Yes)
        return;

    QVector<ChronologyEvent> &events = m_session.book().chronology();
    events.erase(std::remove_if(events.begin(), events.end(),
                                 [id](const ChronologyEvent &e) { return e.id() == id; }),
                 events.end());
    m_session.markDirty();

    refreshEventsTimeline();
}
