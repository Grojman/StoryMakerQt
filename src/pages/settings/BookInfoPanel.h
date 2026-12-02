#pragma once

#include "SettingsSearchEntry.h"

#include <QVector>
#include <QWidget>

class QLabel;
class QLineEdit;
class QTextEdit;
class QToolButton;

class BookSession;

// Settings > Book Info: the book-level metadata every other page leaves
// untouched -- Book::title()/author()/createdAt()/about() and
// CoverPage::imagePath()/subtitle() (see Book.h/CoverPage.h; both were
// fully modeled already but had no editor anywhere in the app before this
// page). createdAt is shown but not editable -- it is a historical fact
// about the book, not a preference. Cover image reuses ImagePickerDialog
// against the book's shared image pool, same as CharactersPage/
// BookContentPage's own image buttons.
class BookInfoPanel : public QWidget
{
    Q_OBJECT

public:
    explicit BookInfoPanel(BookSession &session, QWidget *parent = nullptr);

    QVector<SettingsSearchEntry> searchEntries() const;

private slots:
    void onTitleEdited(const QString &text);
    void onAuthorEdited(const QString &text);
    void onSubtitleEdited(const QString &text);
    void onAboutChanged();
    void onChangeCoverClicked();

private:
    QString imagesRootDir() const;
    void refreshCoverButton();

    BookSession &m_session;

    QLineEdit *m_titleEdit = nullptr;
    QLineEdit *m_authorEdit = nullptr;
    QLabel *m_createdAtLabel = nullptr;
    QToolButton *m_coverButton = nullptr;
    QLineEdit *m_subtitleEdit = nullptr;
    QTextEdit *m_aboutEdit = nullptr;
};
