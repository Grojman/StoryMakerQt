#include "BookInfoPanel.h"

#include "../../services/booksession/BookSession.h"
#include "../../services/bookfileservice/BookFileService.h"
#include "../../widgets/ImagePickerDialog.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QFormLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPixmap>
#include <QSize>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

BookInfoPanel::BookInfoPanel(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    m_titleEdit = new QLineEdit(session.book().title());
    m_authorEdit = new QLineEdit(session.book().author());

    m_createdAtLabel = new QLabel(QLocale::system().toString(session.book().createdAt(), QLocale::LongFormat));
    m_createdAtLabel->setToolTip(tr("When this book was first created -- not editable."));

    m_coverButton = new QToolButton;
    m_coverButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    m_coverButton->setText(tr("Change Cover"));
    m_coverButton->setIconSize(QSize(90, 130));
    m_coverButton->setFixedSize(110, 160);

    m_subtitleEdit = new QLineEdit(session.book().cover().subtitle());
    m_subtitleEdit->setPlaceholderText(tr("Optional text shown alongside the title on the cover"));

    auto *coverLayout = new QVBoxLayout;
    coverLayout->addWidget(m_coverButton);
    coverLayout->addWidget(m_subtitleEdit);

    auto *form = new QFormLayout;
    form->addRow(tr("Title:"), m_titleEdit);
    form->addRow(tr("Author:"), m_authorEdit);
    form->addRow(tr("Created:"), m_createdAtLabel);
    form->addRow(tr("Cover:"), coverLayout);

    auto *aboutLabel = new QLabel(tr("About / Blurb"));

    m_aboutEdit = new QTextEdit;
    m_aboutEdit->setAcceptRichText(true);
    m_aboutEdit->setMarkdown(escapeMarkdownAngleBracketHazard(session.book().about()));
    m_aboutEdit->setPlaceholderText(tr("A short description of the book, e.g. for back-cover copy."));
    installRichTextShortcuts(m_aboutEdit);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(form);
    mainLayout->addWidget(aboutLabel);
    mainLayout->addWidget(m_aboutEdit, 1);

    connect(m_titleEdit, &QLineEdit::textEdited, this, &BookInfoPanel::onTitleEdited);
    connect(m_authorEdit, &QLineEdit::textEdited, this, &BookInfoPanel::onAuthorEdited);
    connect(m_subtitleEdit, &QLineEdit::textEdited, this, &BookInfoPanel::onSubtitleEdited);
    connect(m_aboutEdit, &QTextEdit::textChanged, this, &BookInfoPanel::onAboutChanged);
    connect(m_coverButton, &QToolButton::clicked, this, &BookInfoPanel::onChangeCoverClicked);

    refreshCoverButton();
}

QString BookInfoPanel::imagesRootDir() const
{
    return m_session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kImagesDirName);
}

void BookInfoPanel::refreshCoverButton()
{
    const QString path = m_session.book().cover().imagePath();
    if (path.isEmpty()) {
        m_coverButton->setIcon(QIcon());
        return;
    }

    const QPixmap pixmap(imagesRootDir() + QLatin1Char('/') + path);
    m_coverButton->setIcon(pixmap.isNull() ? QIcon() : QIcon(pixmap));
}

void BookInfoPanel::onTitleEdited(const QString &text)
{
    m_session.book().setTitle(text);
    m_session.markDirty();
}

void BookInfoPanel::onAuthorEdited(const QString &text)
{
    m_session.book().setAuthor(text);
    m_session.markDirty();
}

void BookInfoPanel::onSubtitleEdited(const QString &text)
{
    CoverPage cover = m_session.book().cover();
    cover.setSubtitle(text);
    m_session.book().setCover(cover);
    m_session.markDirty();
}

void BookInfoPanel::onAboutChanged()
{
    m_session.book().setAbout(escapeMarkdownAngleBracketHazard(m_aboutEdit->toMarkdown()));
    m_session.markDirty();
}

void BookInfoPanel::onChangeCoverClicked()
{
    const auto chosen = ImagePickerDialog::getImage(this, imagesRootDir(), m_session.book().cover().imagePath());
    if (!chosen)
        return;

    CoverPage cover = m_session.book().cover();
    cover.setImagePath(*chosen);
    m_session.book().setCover(cover);
    m_session.markDirty();
    refreshCoverButton();
}

QVector<SettingsSearchEntry> BookInfoPanel::searchEntries() const
{
    return {
        { tr("Book title"), m_titleEdit },
        { tr("Author"), m_authorEdit },
        { tr("Date created"), m_createdAtLabel },
        { tr("Cover image"), m_coverButton },
        { tr("Cover subtitle"), m_subtitleEdit },
        { tr("About / blurb"), m_aboutEdit },
    };
}
