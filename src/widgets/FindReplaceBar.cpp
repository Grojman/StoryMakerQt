#include "FindReplaceBar.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShortcut>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

FindReplaceBar::FindReplaceBar(QTextEdit *editor, QWidget *parent)
    : QWidget(parent)
    , m_editor(editor)
{
    m_findEdit = new QLineEdit;
    m_findEdit->setPlaceholderText(tr("Find"));
    m_findEdit->setClearButtonEnabled(true);

    auto *previousButton = new QPushButton(tr("Previous"));
    auto *nextButton = new QPushButton(tr("Next"));
    m_matchCaseCheck = new QCheckBox(tr("Match case"));
    m_wholeWordsCheck = new QCheckBox(tr("Whole words"));
    m_statusLabel = new QLabel;

    auto *closeButton = new QToolButton;
    closeButton->setText(QStringLiteral("✕"));
    closeButton->setAutoRaise(true);
    closeButton->setToolTip(tr("Close (Esc)"));

    auto *findRow = new QHBoxLayout;
    findRow->addWidget(m_findEdit, 1);
    findRow->addWidget(previousButton);
    findRow->addWidget(nextButton);
    findRow->addWidget(m_matchCaseCheck);
    findRow->addWidget(m_wholeWordsCheck);
    findRow->addWidget(m_statusLabel);
    findRow->addWidget(closeButton);

    m_replaceEdit = new QLineEdit;
    m_replaceEdit->setPlaceholderText(tr("Replace with"));
    auto *replaceButton = new QPushButton(tr("Replace"));
    auto *replaceAllButton = new QPushButton(tr("Replace All"));

    m_replaceRow = new QWidget;
    auto *replaceRowLayout = new QHBoxLayout(m_replaceRow);
    replaceRowLayout->setContentsMargins(0, 0, 0, 0);
    replaceRowLayout->addWidget(m_replaceEdit, 1);
    replaceRowLayout->addWidget(replaceButton);
    replaceRowLayout->addWidget(replaceAllButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addLayout(findRow);
    layout->addWidget(m_replaceRow);

    connect(m_findEdit, &QLineEdit::returnPressed, this, &FindReplaceBar::findNext);
    connect(m_findEdit, &QLineEdit::textChanged, this, &FindReplaceBar::updateMatchCount);
    connect(m_matchCaseCheck, &QCheckBox::toggled, this, &FindReplaceBar::updateMatchCount);
    connect(m_wholeWordsCheck, &QCheckBox::toggled, this, &FindReplaceBar::updateMatchCount);
    connect(nextButton, &QPushButton::clicked, this, &FindReplaceBar::findNext);
    connect(previousButton, &QPushButton::clicked, this, &FindReplaceBar::findPrevious);
    connect(m_replaceEdit, &QLineEdit::returnPressed, this, &FindReplaceBar::replaceCurrent);
    connect(replaceButton, &QPushButton::clicked, this, &FindReplaceBar::replaceCurrent);
    connect(replaceAllButton, &QPushButton::clicked, this, &FindReplaceBar::replaceAll);
    connect(closeButton, &QToolButton::clicked, this, &FindReplaceBar::close);

    setVisible(false);
}

FindReplaceBar *FindReplaceBar::installOn(QTextEdit *editor, QWidget *parent)
{
    auto *bar = new FindReplaceBar(editor, parent);

    auto addShortcut = [editor, bar](const QKeySequence &keys, bool withReplace) {
        auto *shortcut = new QShortcut(keys, editor);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, bar, [bar, withReplace] { bar->open(withReplace); });
    };
    addShortcut(QKeySequence::Find, false);
    // QKeySequence::Replace is Ctrl+H on Windows but Ctrl+R on Linux desktops,
    // where this app already uses Ctrl+R to right-align a paragraph.
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_H), true);

    return bar;
}

void FindReplaceBar::open(bool withReplace)
{
    m_replaceRow->setVisible(withReplace && !m_editor->isReadOnly());

    const QString selection = m_editor->textCursor().selectedText();
    if (!selection.isEmpty() && !selection.contains(QChar::ParagraphSeparator))
        m_findEdit->setText(selection);

    setVisible(true);
    m_findEdit->setFocus();
    m_findEdit->selectAll();
    updateMatchCount();
}

void FindReplaceBar::close()
{
    setVisible(false);
    m_editor->setFocus();
}

void FindReplaceBar::findText(const QString &text, bool matchCase)
{
    m_replaceRow->setVisible(false);
    m_matchCaseCheck->setChecked(matchCase);
    m_wholeWordsCheck->setChecked(false);
    m_findEdit->setText(text);
    setVisible(true);

    QTextCursor cursor = m_editor->textCursor();
    cursor.movePosition(QTextCursor::Start);
    m_editor->setTextCursor(cursor);
    find(false);
    updateMatchCount();
}

void FindReplaceBar::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void FindReplaceBar::findNext()
{
    find(false);
}

void FindReplaceBar::findPrevious()
{
    find(true);
}

bool FindReplaceBar::find(bool backward)
{
    const QString text = m_findEdit->text();
    if (text.isEmpty())
        return false;

    QTextDocument::FindFlags flags;
    if (backward)
        flags |= QTextDocument::FindBackward;
    if (m_matchCaseCheck->isChecked())
        flags |= QTextDocument::FindCaseSensitively;
    if (m_wholeWordsCheck->isChecked())
        flags |= QTextDocument::FindWholeWords;

    if (m_editor->find(text, flags))
        return true;

    // Nothing between here and that end of the text -- wrap around once.
    const QTextCursor original = m_editor->textCursor();
    QTextCursor wrapped = original;
    wrapped.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
    m_editor->setTextCursor(wrapped);
    if (m_editor->find(text, flags))
        return true;

    m_editor->setTextCursor(original);
    return false;
}

void FindReplaceBar::replaceCurrent()
{
    if (m_editor->isReadOnly())
        return;

    QTextCursor cursor = m_editor->textCursor();
    const Qt::CaseSensitivity sensitivity = m_matchCaseCheck->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (cursor.hasSelection() && cursor.selectedText().compare(m_findEdit->text(), sensitivity) == 0)
        cursor.insertText(m_replaceEdit->text());

    find(false);
    updateMatchCount();
}

void FindReplaceBar::replaceAll()
{
    const QString text = m_findEdit->text();
    if (text.isEmpty() || m_editor->isReadOnly())
        return;

    QTextDocument::FindFlags flags;
    if (m_matchCaseCheck->isChecked())
        flags |= QTextDocument::FindCaseSensitively;
    if (m_wholeWordsCheck->isChecked())
        flags |= QTextDocument::FindWholeWords;

    QTextDocument *document = m_editor->document();
    QTextCursor editBlock(document);
    editBlock.beginEditBlock();

    int replaced = 0;
    QTextCursor cursor = document->find(text, 0, flags);
    while (!cursor.isNull()) {
        cursor.insertText(m_replaceEdit->text());
        ++replaced;
        cursor = document->find(text, cursor, flags);
    }

    editBlock.endEditBlock();
    m_statusLabel->setText(tr("%n replaced", nullptr, replaced));
}

void FindReplaceBar::updateMatchCount()
{
    const QString text = m_findEdit->text();
    if (text.isEmpty()) {
        m_statusLabel->clear();
        return;
    }

    QTextDocument::FindFlags flags;
    if (m_matchCaseCheck->isChecked())
        flags |= QTextDocument::FindCaseSensitively;
    if (m_wholeWordsCheck->isChecked())
        flags |= QTextDocument::FindWholeWords;

    int count = 0;
    QTextCursor cursor = m_editor->document()->find(text, 0, flags);
    while (!cursor.isNull()) {
        ++count;
        cursor = m_editor->document()->find(text, cursor, flags);
    }
    m_statusLabel->setText(count == 0 ? tr("No matches") : tr("%n match(es)", nullptr, count));
}
