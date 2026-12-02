#pragma once

#include "BookElement.h"

// A BookElement that takes part in the book's manuscript, in reading order.
// Chapter is the only one today, but this class exists so that future
// non-chapter manuscript content (e.g. an interlude or a prologue type) can
// be added later without changing anything about Character/Location/Note/etc.
//
// Storage-wise this is also the reason filePath lives here and not on
// BookElement: every other BookElement subclass is stored together with its
// siblings in one JSON collection file per type (e.g. all notes in
// "notes.json"), so an individual path would be meaningless for them. A
// BookItem, however, is persisted as its own file, so it needs to know where
// that file is.
class BookItem : public BookElement
{
public:
    BookItem() = default;
    BookItem(int id, QString name, QString filePath = {});

    // Path to this item's own file, relative to the project root.
    const QString &filePath() const { return m_filePath; }
    void setFilePath(QString filePath) { m_filePath = std::move(filePath); }

    // Stable, storage-format tag identifying the concrete subclass -- e.g.
    // "chapter", "interstitial" -- so Book can record reading order in
    // book.json (see Book::ItemRef) without needing to know the concrete
    // type. A fixed English token, part of the file format, same rule as
    // chapterStateToString() and friends: must never change with the
    // active language.
    virtual QString storageType() const = 0;

    // The item's main manuscript prose -- Chapter::content()/setContent()
    // or Interstitial::content()/setContent() under a name generic across
    // both. The one hook the review-mode UI needs (see BookContentPage):
    // it never touches a concrete subclass directly.
    virtual QString reviewContent() const = 0;
    virtual void setReviewContent(QString content) = 0;

private:
    QString m_filePath;
};
