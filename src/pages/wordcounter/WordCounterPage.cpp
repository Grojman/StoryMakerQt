#include "WordCounterPage.h"

#include "WordCountGoalDialog.h"
#include "WordCountGraph.h"
#include "WordCountStats.h"
#include "../../models/items/WordCountGoal.h"
#include "../../services/booksession/BookSession.h"
#include "../../services/booksettings/BookSettings.h"

#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QPushButton *makeToggleButton(const QString &text)
{
    auto *button = new QPushButton(text);
    button->setCheckable(true);
    return button;
}

QFrame *makeDivider()
{
    auto *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

}

WordCounterPage::WordCounterPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    // --- Toolbar: bucket granularity + metric toggles, and the
    // measurement-ratio settings button. ---
    m_dayButton = makeToggleButton(WordCountI18n::periodDisplayName(WordCountPeriod::Day));
    m_weekButton = makeToggleButton(WordCountI18n::periodDisplayName(WordCountPeriod::Week));
    m_monthButton = makeToggleButton(WordCountI18n::periodDisplayName(WordCountPeriod::Month));

    auto *settingsButton = new QToolButton;
    settingsButton->setText(tr("Measurement..."));
    settingsButton->setToolTip(tr("Edit the characters-per-word / characters-per-page averages"));

    auto *bucketRow = new QHBoxLayout;
    bucketRow->addWidget(m_dayButton);
    bucketRow->addWidget(m_weekButton);
    bucketRow->addWidget(m_monthButton);
    bucketRow->addStretch();
    bucketRow->addWidget(settingsButton);

    m_charactersButton = makeToggleButton(WordCountI18n::metricDisplayName(WordCountMetric::Characters));
    m_wordsButton = makeToggleButton(WordCountI18n::metricDisplayName(WordCountMetric::Words));
    m_pagesButton = makeToggleButton(WordCountI18n::metricDisplayName(WordCountMetric::Pages));

    auto *metricRow = new QHBoxLayout;
    metricRow->addWidget(m_charactersButton);
    metricRow->addWidget(m_wordsButton);
    metricRow->addWidget(m_pagesButton);
    metricRow->addStretch();

    m_rangeLabel = new QLabel;
    QFont rangeFont = m_rangeLabel->font();
    rangeFont.setBold(true);
    m_rangeLabel->setFont(rangeFont);

    m_graph = new WordCountGraph;

    auto *graphLayout = new QVBoxLayout;
    graphLayout->addLayout(bucketRow);
    graphLayout->addLayout(metricRow);
    graphLayout->addWidget(m_rangeLabel);
    graphLayout->addWidget(m_graph, 1);
    auto *graphPane = new QWidget;
    graphPane->setLayout(graphLayout);

    // --- Sidebar: today's running total + goal management. ---
    m_todayStatLabel = new QLabel;
    m_todayStatLabel->setWordWrap(true);

    auto *goalsHeaderLabel = new QLabel(tr("Goals"));
    QFont goalsFont = goalsHeaderLabel->font();
    goalsFont.setBold(true);
    goalsFont.setPointSize(goalsFont.pointSize() + 1);
    goalsHeaderLabel->setFont(goalsFont);

    auto *addGoalButton = new QPushButton(tr("Add Goal"));

    auto *goalsHeaderLayout = new QHBoxLayout;
    goalsHeaderLayout->addWidget(goalsHeaderLabel);
    goalsHeaderLayout->addStretch();
    goalsHeaderLayout->addWidget(addGoalButton);

    m_goalsList = new QListWidget;
    m_goalsList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_goalsList->setSelectionMode(QAbstractItemView::NoSelection);
    m_goalsList->setToolTip(tr("Right-click a goal to edit or delete it"));

    auto *sidebarLayout = new QVBoxLayout;
    sidebarLayout->addWidget(m_todayStatLabel);
    sidebarLayout->addWidget(makeDivider());
    sidebarLayout->addLayout(goalsHeaderLayout);
    sidebarLayout->addWidget(m_goalsList, 1);
    auto *sidebarPane = new QWidget;
    sidebarPane->setLayout(sidebarLayout);

    auto *splitter = new QSplitter;
    splitter->addWidget(graphPane);
    splitter->addWidget(sidebarPane);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    splitter->setSizes({ 640, 260 });

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(splitter);

    connect(m_dayButton, &QPushButton::clicked, this, [this] { setBucket(WordCountPeriod::Day); });
    connect(m_weekButton, &QPushButton::clicked, this, [this] { setBucket(WordCountPeriod::Week); });
    connect(m_monthButton, &QPushButton::clicked, this, [this] { setBucket(WordCountPeriod::Month); });

    connect(m_charactersButton, &QPushButton::clicked, this, [this] { setMetric(WordCountMetric::Characters); });
    connect(m_wordsButton, &QPushButton::clicked, this, [this] { setMetric(WordCountMetric::Words); });
    connect(m_pagesButton, &QPushButton::clicked, this, [this] { setMetric(WordCountMetric::Pages); });

    connect(settingsButton, &QToolButton::clicked, this, &WordCounterPage::onMeasurementSettingsClicked);
    connect(addGoalButton, &QPushButton::clicked, this, &WordCounterPage::onAddGoalClicked);
    connect(m_goalsList, &QListWidget::customContextMenuRequested, this, &WordCounterPage::onGoalContextMenuRequested);

    refreshPeriodButtons();
    refreshMetricButtons();
    refreshGraph();
    refreshGoalsList();
    refreshTodayStat();
}

void WordCounterPage::setBucket(WordCountPeriod bucket)
{
    m_bucket = bucket;
    refreshPeriodButtons();
    refreshGraph();
    refreshGoalsList(); // goal rows are bolded when they match the current bucket
}

void WordCounterPage::setMetric(WordCountMetric metric)
{
    m_metric = metric;
    refreshMetricButtons();
    refreshGraph();
    refreshTodayStat();
}

void WordCounterPage::refreshPeriodButtons()
{
    m_dayButton->setChecked(m_bucket == WordCountPeriod::Day);
    m_weekButton->setChecked(m_bucket == WordCountPeriod::Week);
    m_monthButton->setChecked(m_bucket == WordCountPeriod::Month);
}

void WordCounterPage::refreshMetricButtons()
{
    m_charactersButton->setChecked(m_metric == WordCountMetric::Characters);
    m_wordsButton->setChecked(m_metric == WordCountMetric::Words);
    m_pagesButton->setChecked(m_metric == WordCountMetric::Pages);
}

void WordCounterPage::refreshTodayStat()
{
    const int chars = WordCountStats::charactersOn(m_session.book().wordCountHistory(), QDate::currentDate());
    const auto ratios = m_session.settings().wordCount();
    double value = WordCountStats::convert(chars, WordCountMetric::Characters, m_metric,
                                             ratios.charsPerWord, ratios.charsPerPage);
    if (m_metric == WordCountMetric::Words) {
        if (const auto words = WordCountStats::wordsOn(m_session.book().wordCountHistory(), QDate::currentDate()))
            value = *words;
    }

    m_todayStatLabel->setText(tr("%1 %2 written today")
        .arg(qRound(value))
        .arg(WordCountI18n::metricUnitLabel(m_metric)));
}

void WordCounterPage::refreshGraph()
{
    m_rangeLabel->setText(WordCountStats::rangeLabel(m_bucket));

    const auto ratios = m_session.settings().wordCount();
    const auto statsPoints = WordCountStats::buildPoints(m_session.book().wordCountHistory(), m_bucket);

    QVector<WordCountGraphPoint> graphPoints;
    graphPoints.reserve(statsPoints.size());
    for (const WordCountStatsPoint &point : statsPoints) {
        WordCountGraphPoint graphPoint;
        graphPoint.label = point.label;
        if (point.characters) {
            graphPoint.value = WordCountStats::convert(*point.characters, WordCountMetric::Characters, m_metric,
                                                         ratios.charsPerWord, ratios.charsPerPage);
            // Counted, not estimated, wherever the history allows it.
            if (m_metric == WordCountMetric::Words && point.words)
                graphPoint.value = *point.words;
        }
        graphPoints.append(graphPoint);
    }

    QVector<WordCountGraphLine> goalLines;
    for (const WordCountGoal &goal : m_session.book().wordCountGoals()) {
        if (goal.period() != m_bucket)
            continue;

        WordCountGraphLine line;
        line.value = WordCountStats::convert(goal.amount(), goal.metric(), m_metric,
                                              ratios.charsPerWord, ratios.charsPerPage);
        line.label = tr("%1 %2/%3").arg(goal.amount())
            .arg(WordCountI18n::metricUnitLabel(goal.metric()))
            .arg(WordCountI18n::periodDisplayName(goal.period()).toLower());
        goalLines.append(line);
    }

    m_graph->setData(graphPoints, goalLines, WordCountI18n::metricUnitLabel(m_metric));
}

void WordCounterPage::refreshGoalsList()
{
    m_goalsList->clear();

    for (const WordCountGoal &goal : m_session.book().wordCountGoals()) {
        auto *item = new QListWidgetItem(tr("Write %1 %2 per %3")
            .arg(goal.amount())
            .arg(WordCountI18n::metricUnitLabel(goal.metric()))
            .arg(WordCountI18n::periodDisplayName(goal.period())));
        item->setData(Qt::UserRole, goal.id());

        if (goal.period() == m_bucket) {
            QFont font = item->font();
            font.setBold(true);
            item->setFont(font);
            item->setToolTip(tr("Shown on the graph"));
        }

        m_goalsList->addItem(item);
    }
}

void WordCounterPage::onAddGoalClicked()
{
    const auto result = WordCountGoalDialog::getGoal(this, tr("New Goal"), WordCountGoalDialog::Result{});
    if (!result)
        return;

    WordCountGoal goal(m_session.allocateWordCountGoalId(), result->metric, result->amount, result->period);
    m_session.book().wordCountGoals().append(goal);
    m_session.markDirty();

    refreshGoalsList();
    refreshGraph();
}

void WordCounterPage::onGoalContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *listItem = m_goalsList->itemAt(pos);
    if (!listItem)
        return;

    const int id = listItem->data(Qt::UserRole).toInt();
    QVector<WordCountGoal> &goals = m_session.book().wordCountGoals();
    const auto it = std::find_if(goals.begin(), goals.end(),
                                  [id](const WordCountGoal &g) { return g.id() == id; });
    if (it == goals.end())
        return;

    QMenu menu(this);
    QAction *editAction = menu.addAction(tr("Edit"));
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(m_goalsList->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == editAction) {
        WordCountGoalDialog::Result initial;
        initial.metric = it->metric();
        initial.amount = it->amount();
        initial.period = it->period();

        const auto result = WordCountGoalDialog::getGoal(this, tr("Edit Goal"), initial);
        if (!result)
            return;

        WordCountGoal *goal = &(*std::find_if(goals.begin(), goals.end(),
                                               [id](const WordCountGoal &g) { return g.id() == id; }));
        goal->setMetric(result->metric);
        goal->setAmount(result->amount);
        goal->setPeriod(result->period);
        m_session.markDirty();

        refreshGoalsList();
        refreshGraph();
    } else if (chosen == deleteAction) {
        if (QMessageBox::question(this, tr("Delete Goal"), tr("Delete this goal? This cannot be undone."))
            != QMessageBox::Yes) {
            return;
        }

        goals.erase(std::remove_if(goals.begin(), goals.end(),
                                    [id](const WordCountGoal &g) { return g.id() == id; }),
                    goals.end());
        m_session.markDirty();

        refreshGoalsList();
        refreshGraph();
    }
}

void WordCounterPage::onMeasurementSettingsClicked()
{
    const auto current = m_session.settings().wordCount();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Measurement Settings"));

    auto *note = new QLabel(tr("Only characters are ever actually counted. Words and pages are always estimated "
                                "from that exact count using the averages below -- adjust them to match your own "
                                "writing style or language."));
    note->setWordWrap(true);

    auto *charsPerWordSpin = new QDoubleSpinBox;
    charsPerWordSpin->setRange(1.0, 50.0);
    charsPerWordSpin->setDecimals(1);
    charsPerWordSpin->setValue(current.charsPerWord);

    auto *charsPerPageSpin = new QDoubleSpinBox;
    charsPerPageSpin->setRange(100.0, 10000.0);
    charsPerPageSpin->setDecimals(0);
    charsPerPageSpin->setValue(current.charsPerPage);

    auto *form = new QFormLayout;
    form->addRow(tr("Characters per word:"), charsPerWordSpin);
    form->addRow(tr("Characters per page:"), charsPerPageSpin);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(note);
    layout->addLayout(form);
    layout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;

    BookSettings::WordCountSettings updated;
    updated.charsPerWord = charsPerWordSpin->value();
    updated.charsPerPage = charsPerPageSpin->value();
    m_session.settings().setWordCount(updated);
    // settings.ini is written immediately (see BookSettings), but that only
    // updates this session's working copy -- still needs a real Save to
    // reach the .bkf, same as every other page's edits.
    m_session.markDirty();

    refreshGraph();
    refreshTodayStat();
}
