#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QTextEdit;
class QToolButton;

// The find / find-and-replace strip shown under a rich-text editor (Ctrl+F
// to find, Ctrl+H to also show the replace row, Escape to close). Works on
// whichever QTextEdit it was constructed for; searching wraps around at
// either end of the text. "Replace All" is a single undo step.
//
// installOn() is the usual way in: it creates the bar hidden, wires the
// shortcuts onto the editor, and returns the bar for the caller to place in
// its own layout.
class FindReplaceBar : public QWidget
{
    Q_OBJECT

public:
    explicit FindReplaceBar(QTextEdit *editor, QWidget *parent = nullptr);

    static FindReplaceBar *installOn(QTextEdit *editor, QWidget *parent = nullptr);

    // Shows the bar (with or without the replace row), pre-filled with the
    // editor's current selection if it is a single line.
    void open(bool withReplace);
    void close();

    // Shows the bar and jumps to the first occurrence of `text` -- how the
    // book-wide search lands on its hit.
    void findText(const QString &text, bool matchCase = false);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void findNext();
    void findPrevious();
    bool find(bool backward);
    void replaceCurrent();
    void replaceAll();
    void updateMatchCount();

    QTextEdit *m_editor;
    QLineEdit *m_findEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;
    QWidget *m_replaceRow = nullptr;
    QCheckBox *m_matchCaseCheck = nullptr;
    QCheckBox *m_wholeWordsCheck = nullptr;
    QLabel *m_statusLabel = nullptr;
};
