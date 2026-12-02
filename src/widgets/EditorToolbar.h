#pragma once

#include <QWidget>

class QComboBox;
class QTextEdit;
class QToolButton;

// The formatting strip above a manuscript editor: bold/italic/underline,
// paragraph style (body text or a heading level), bulleted and numbered
// lists, block quote, and a scene break -- every one of them something
// that survives the editor's Markdown round-trip (see docs/decisions.md),
// which is why paragraph alignment is deliberately not offered here.
//
// Buttons track the cursor: they show the formatting of wherever the caret
// currently is. The keyboard shortcuts themselves still come from
// installRichTextShortcuts(); this only adds the visible, clickable way in.
class EditorToolbar : public QWidget
{
    Q_OBJECT

public:
    explicit EditorToolbar(QTextEdit *editor, QWidget *parent = nullptr);

    // Extra widgets (a Find button, a focus-mode toggle, ...) the hosting
    // page wants at the right-hand end of the same strip.
    void addTrailingWidget(QWidget *widget);

private:
    void refreshFromCursor();
    void applyHeadingLevel(int level);
    void toggleList(bool numbered);
    void toggleQuote();
    void insertSceneBreak();

    QTextEdit *m_editor;
    QToolButton *m_boldButton = nullptr;
    QToolButton *m_italicButton = nullptr;
    QToolButton *m_underlineButton = nullptr;
    QComboBox *m_styleCombo = nullptr;
    QToolButton *m_bulletButton = nullptr;
    QToolButton *m_numberedButton = nullptr;
    QToolButton *m_quoteButton = nullptr;
    class QHBoxLayout *m_layout = nullptr;
};
