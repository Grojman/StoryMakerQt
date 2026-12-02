#pragma once

#include <QWidget>

class BookSession;
class ChronologyEvent;
class ThemeManager;
class TimelineWidget;

// Chronology tab: two horizontal timelines stacked vertically, both built by
// TimelineWidget (see its own docs for the layout/overlap rules) --
//
//  - a read-only one showing every Chapter that has opted into the
//    chronology (Chapter::includedInChronology(), edited from
//    BookContentPage, not here -- see that page's chronology panel), using
//    the chapter's own duration()/position() and its title as the bar label;
//  - an editable one showing Book::chronology()'s custom ChronologyEvents,
//    each addable/editable via EventDialog and removable via its bar's
//    context menu.
//
// Neither timeline recomputes continuously: TimelineWidget only re-lays-out
// when given new entries or resized, and this page only re-derives those
// entries in refreshChapterTimeline()/refreshEventsTimeline() -- called
// after any relevant edit, and once more from showEvent() so a chapter's
// duration/position edited elsewhere (BookContentPage) is reflected the next
// time this page is actually shown, without polling in the background.
class ChronologyPage : public QWidget
{
    Q_OBJECT

public:
    explicit ChronologyPage(BookSession &session, ThemeManager &themeManager, QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onAddEventClicked();
    void onEventEditRequested(int id);
    void onEventDeleteRequested(int id);
    void refreshBarColors();

private:
    void refreshChapterTimeline();
    void refreshEventsTimeline();
    ChronologyEvent *findEventById(int id);

    BookSession &m_session;
    ThemeManager &m_themeManager;

    TimelineWidget *m_chapterTimeline = nullptr;
    TimelineWidget *m_eventsTimeline = nullptr;
};
