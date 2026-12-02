#pragma once

#include <QWidget>

class QLabel;
class QTextEdit;

// The review/diff view: left pane is a read-only snapshot of an item's
// current reviewContent(), right pane is an empty, editable draft -- the
// "duplicate the object with an empty content" the review feature is about,
// scoped to just the content field rather than a full second BookItem (see
// docs/decisions.md on the future full editor, and the plan this shipped
// under). Confirm/Discard live in the top bar so they're never missed for
// scrolled-down content.
class ReviewPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ReviewPanel(QWidget *parent = nullptr);

    // Resets the panel for a fresh review: left pane shows `currentContent`
    // read-only, right pane is cleared and focused.
    void startReview(const QString &itemName, const QString &currentContent);

signals:
    void confirmed(const QString &draftContent);
    void discarded();

private:
    QLabel *m_titleLabel = nullptr;
    QTextEdit *m_currentEdit = nullptr;
    QTextEdit *m_draftEdit = nullptr;
};
