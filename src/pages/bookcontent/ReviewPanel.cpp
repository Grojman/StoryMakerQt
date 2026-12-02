#include "ReviewPanel.h"

#include "../../widgets/RichTextShortcuts.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QTextEdit>
#include <QVBoxLayout>

ReviewPanel::ReviewPanel(QWidget *parent)
    : QWidget(parent)
{
    m_titleLabel = new QLabel;
    QFont titleFont = m_titleLabel->font();
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);

    auto *confirmButton = new QPushButton(tr("Confirm"));
    auto *discardButton = new QPushButton(tr("Discard"));

    auto *topBarLayout = new QHBoxLayout;
    topBarLayout->addWidget(m_titleLabel);
    topBarLayout->addStretch();
    topBarLayout->addWidget(discardButton);
    topBarLayout->addWidget(confirmButton);

    m_currentEdit = new QTextEdit;
    m_currentEdit->setReadOnly(true);
    m_currentEdit->setAcceptRichText(true);

    m_draftEdit = new QTextEdit;
    m_draftEdit->setAcceptRichText(true);
    installRichTextShortcuts(m_draftEdit);

    auto *currentLayout = new QVBoxLayout;
    currentLayout->addWidget(new QLabel(tr("Current")));
    currentLayout->addWidget(m_currentEdit);
    auto *currentPane = new QWidget;
    currentPane->setLayout(currentLayout);

    auto *draftLayout = new QVBoxLayout;
    draftLayout->addWidget(new QLabel(tr("New")));
    draftLayout->addWidget(m_draftEdit);
    auto *draftPane = new QWidget;
    draftPane->setLayout(draftLayout);

    auto *splitter = new QSplitter;
    splitter->addWidget(currentPane);
    splitter->addWidget(draftPane);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(topBarLayout);
    mainLayout->addWidget(splitter, 1);

    connect(confirmButton, &QPushButton::clicked, this, [this] {
        emit confirmed(escapeMarkdownAngleBracketHazard(m_draftEdit->toMarkdown()));
    });
    connect(discardButton, &QPushButton::clicked, this, &ReviewPanel::discarded);
}

void ReviewPanel::startReview(const QString &itemName, const QString &currentContent)
{
    m_titleLabel->setText(tr("Reviewing: %1").arg(itemName));
    m_currentEdit->setMarkdown(escapeMarkdownAngleBracketHazard(currentContent));
    m_draftEdit->clear();
    m_draftEdit->setFocus();
}
