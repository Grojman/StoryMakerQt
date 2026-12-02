#include "EditorToolbar.h"

#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextList>
#include <QToolButton>

namespace {

// Same left/right inset QTextDocument::setMarkdown() itself gives a block
// quote, so a quote made here looks identical to one loaded from disk.
constexpr int kQuoteMargin = 40;

QToolButton *makeButton(const QString &text, const QString &toolTip, bool checkable)
{
    auto *button = new QToolButton;
    button->setText(text);
    button->setToolTip(toolTip);
    button->setCheckable(checkable);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus); // clicking a button must not take the caret out of the editor
    return button;
}

}

EditorToolbar::EditorToolbar(QTextEdit *editor, QWidget *parent)
    : QWidget(parent)
    , m_editor(editor)
{
    m_boldButton = makeButton(tr("B"), tr("Bold (Ctrl+B)"), true);
    QFont boldFont = m_boldButton->font();
    boldFont.setBold(true);
    m_boldButton->setFont(boldFont);

    m_italicButton = makeButton(tr("I"), tr("Italic (Ctrl+I)"), true);
    QFont italicFont = m_italicButton->font();
    italicFont.setItalic(true);
    m_italicButton->setFont(italicFont);

    m_underlineButton = makeButton(tr("U"), tr("Underline (Ctrl+U)"), true);
    QFont underlineFont = m_underlineButton->font();
    underlineFont.setUnderline(true);
    m_underlineButton->setFont(underlineFont);

    m_styleCombo = new QComboBox;
    m_styleCombo->addItem(tr("Body text"), 0);
    m_styleCombo->addItem(tr("Heading 1"), 1);
    m_styleCombo->addItem(tr("Heading 2"), 2);
    m_styleCombo->addItem(tr("Heading 3"), 3);
    m_styleCombo->setToolTip(tr("Paragraph style"));
    m_styleCombo->setFocusPolicy(Qt::NoFocus);

    m_bulletButton = makeButton(tr("Bulleted list"), tr("Bulleted list"), true);
    m_numberedButton = makeButton(tr("Numbered list"), tr("Numbered list"), true);
    m_quoteButton = makeButton(tr("Quote"), tr("Block quote"), true);
    QToolButton *sceneBreakButton = makeButton(tr("Scene break"), tr("Insert a scene break"), false);

    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->addWidget(m_boldButton);
    m_layout->addWidget(m_italicButton);
    m_layout->addWidget(m_underlineButton);
    m_layout->addSpacing(8);
    m_layout->addWidget(m_styleCombo);
    m_layout->addSpacing(8);
    m_layout->addWidget(m_bulletButton);
    m_layout->addWidget(m_numberedButton);
    m_layout->addWidget(m_quoteButton);
    m_layout->addWidget(sceneBreakButton);
    m_layout->addStretch();

    connect(m_boldButton, &QToolButton::clicked, this, [this](bool checked) {
        QTextCharFormat format;
        format.setFontWeight(checked ? QFont::Bold : QFont::Normal);
        m_editor->mergeCurrentCharFormat(format);
    });
    connect(m_italicButton, &QToolButton::clicked, this, [this](bool checked) {
        QTextCharFormat format;
        format.setFontItalic(checked);
        m_editor->mergeCurrentCharFormat(format);
    });
    connect(m_underlineButton, &QToolButton::clicked, this, [this](bool checked) {
        QTextCharFormat format;
        format.setFontUnderline(checked);
        m_editor->mergeCurrentCharFormat(format);
    });
    connect(m_styleCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        applyHeadingLevel(m_styleCombo->itemData(index).toInt());
    });
    connect(m_bulletButton, &QToolButton::clicked, this, [this] { toggleList(false); });
    connect(m_numberedButton, &QToolButton::clicked, this, [this] { toggleList(true); });
    connect(m_quoteButton, &QToolButton::clicked, this, &EditorToolbar::toggleQuote);
    connect(sceneBreakButton, &QToolButton::clicked, this, &EditorToolbar::insertSceneBreak);

    connect(m_editor, &QTextEdit::cursorPositionChanged, this, &EditorToolbar::refreshFromCursor);
    connect(m_editor, &QTextEdit::currentCharFormatChanged, this, &EditorToolbar::refreshFromCursor);
    refreshFromCursor();
}

void EditorToolbar::addTrailingWidget(QWidget *widget)
{
    m_layout->addWidget(widget);
}

void EditorToolbar::refreshFromCursor()
{
    const QTextCursor cursor = m_editor->textCursor();
    const QTextCharFormat charFormat = m_editor->currentCharFormat();
    const QTextBlockFormat blockFormat = cursor.blockFormat();
    const int headingLevel = blockFormat.headingLevel();

    // A heading is bold by construction -- the Bold button reflects only
    // bold the writer applied themselves.
    m_boldButton->setChecked(headingLevel == 0 && charFormat.fontWeight() > QFont::Normal);
    m_italicButton->setChecked(charFormat.fontItalic());
    m_underlineButton->setChecked(charFormat.fontUnderline());

    {
        const QSignalBlocker blocker(m_styleCombo);
        m_styleCombo->setCurrentIndex(qMax(0, m_styleCombo->findData(qMin(headingLevel, 3))));
    }

    const QTextList *list = cursor.currentList();
    const bool numbered = list && list->format().style() == QTextListFormat::ListDecimal;
    m_bulletButton->setChecked(list && !numbered);
    m_numberedButton->setChecked(numbered);
    m_quoteButton->setChecked(blockFormat.intProperty(QTextFormat::BlockQuoteLevel) > 0);
}

void EditorToolbar::applyHeadingLevel(int level)
{
    QTextCursor cursor = m_editor->textCursor();
    cursor.beginEditBlock();

    QTextBlockFormat blockFormat = cursor.blockFormat();
    blockFormat.setHeadingLevel(level);
    cursor.setBlockFormat(blockFormat);

    // The whole paragraph takes the style, wherever in it the caret is --
    // and with the same char formatting QTextDocument::setMarkdown() gives a
    // heading (bold, size stepped up by 4 - level), so it looks the same
    // before and after a save/reload.
    QTextCursor blockCursor = cursor;
    blockCursor.select(QTextCursor::BlockUnderCursor);
    QTextCharFormat charFormat;
    if (level > 0) {
        charFormat.setFontWeight(QFont::Bold);
        charFormat.setProperty(QTextFormat::FontSizeAdjustment, 4 - level);
    } else {
        charFormat.setFontWeight(QFont::Normal);
        charFormat.setProperty(QTextFormat::FontSizeAdjustment, 0);
    }
    blockCursor.mergeCharFormat(charFormat);
    cursor.mergeBlockCharFormat(charFormat);
    m_editor->mergeCurrentCharFormat(charFormat);

    cursor.endEditBlock();
    refreshFromCursor();
}

void EditorToolbar::toggleList(bool numbered)
{
    QTextCursor cursor = m_editor->textCursor();
    const QTextListFormat::Style style = numbered ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc;

    cursor.beginEditBlock();
    if (QTextList *list = cursor.currentList()) {
        if (list->format().style() == style) {
            // Same kind of list again: take this paragraph back out of it.
            list->remove(cursor.block());
            QTextBlockFormat blockFormat = cursor.blockFormat();
            blockFormat.setIndent(0);
            cursor.setBlockFormat(blockFormat);
        } else {
            QTextListFormat format = list->format();
            format.setStyle(style);
            list->setFormat(format);
        }
    } else {
        cursor.createList(style);
    }
    cursor.endEditBlock();
    refreshFromCursor();
}

void EditorToolbar::toggleQuote()
{
    QTextCursor cursor = m_editor->textCursor();
    QTextBlockFormat blockFormat = cursor.blockFormat();

    const bool quoted = blockFormat.intProperty(QTextFormat::BlockQuoteLevel) > 0;
    blockFormat.setProperty(QTextFormat::BlockQuoteLevel, quoted ? 0 : 1);
    blockFormat.setLeftMargin(quoted ? 0 : kQuoteMargin);
    blockFormat.setRightMargin(quoted ? 0 : kQuoteMargin);
    cursor.setBlockFormat(blockFormat);
    refreshFromCursor();
}

void EditorToolbar::insertSceneBreak()
{
    QTextCursor cursor = m_editor->textCursor();
    cursor.beginEditBlock();

    // A horizontal rule in Markdown, which is what a scene break is stored
    // as and what both exporters already render -- on its own paragraph,
    // followed by a fresh, plain one to keep writing in.
    if (!cursor.block().text().isEmpty())
        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());

    QTextBlockFormat ruleFormat;
    ruleFormat.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth,
                           QTextLength(QTextLength::PercentageLength, 100));
    cursor.setBlockFormat(ruleFormat);
    cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());

    cursor.endEditBlock();
    m_editor->setTextCursor(cursor);
    m_editor->setFocus();
}
