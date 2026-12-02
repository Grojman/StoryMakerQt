#pragma once

#include "../BookItem.h"

#include <QCoreApplication>

// A single-block manuscript page that is not a Chapter: a part divider, a
// dedication, an epigraph, a prologue/foreword, an afterword or
// acknowledgments section, or something else entirely (Kind::Custom). All
// of these are structurally the same -- a title plus a block of prose,
// laid out differently at export time -- so they share one class
// distinguished by `kind`, rather than one near-empty subclass per concept
// (which is exactly the mistake the C# app made with PdfSettings.CoverPath
// and PdfSettings.About: real book content bolted on as scattered export
// settings instead of given a proper model).
//
// Lives in the same reading-order sequence as Chapter (see Book::items()),
// positioned by Book, not by anything on this class.
class Interstitial : public BookItem
{
    Q_DECLARE_TR_FUNCTIONS(Interstitial)

public:
    enum class Kind
    {
        Part,
        Dedication,
        Epigraph,
        Prologue,
        Foreword,
        Afterword,
        Acknowledgments,
        Custom
    };

    Interstitial() = default;
    Interstitial(int id, QString name, QString filePath = {});

    Kind kind() const { return m_kind; }
    // Kind::Part clears content() immediately -- self-contained, needs no
    // context beyond this object -- but does NOT set title(): computing
    // "Part <N>" needs to know how many other Parts precede this one in
    // the book's reading order, which only Book::items() knows. Call
    // Book::renumberParts() after this whenever kind becomes/stops being
    // Part, or whenever Part items are added/removed/reordered -- title()
    // is left exactly as it was until that runs.
    void setKind(Kind kind);

    // For a Part, this is computed by Book::renumberParts(), never typed
    // by the user directly -- see setKind().
    const QString &title() const { return m_title; }
    void setTitle(QString title) { m_title = std::move(title); }

    const QString &content() const { return m_content; }
    void setContent(QString content) { m_content = std::move(content); }

    // Forces a page break immediately before/after this item at export time.
    bool pageBreakBefore() const { return m_pageBreakBefore; }
    void setPageBreakBefore(bool value) { m_pageBreakBefore = value; }

    bool pageBreakAfter() const { return m_pageBreakAfter; }
    void setPageBreakAfter(bool value) { m_pageBreakAfter = value; }

    // Whether this item gets an entry in the generated table of contents.
    bool includeInTableOfContents() const { return m_includeInTableOfContents; }
    void setIncludeInTableOfContents(bool value) { m_includeInTableOfContents = value; }

    // Whether this item counts towards page numbering. Front matter like a
    // dedication or epigraph is conventionally left unnumbered; a prologue
    // or part divider usually isn't. Defaults to true; override per item.
    bool includeInPageNumbering() const { return m_includeInPageNumbering; }
    void setIncludeInPageNumbering(bool value) { m_includeInPageNumbering = value; }

    QJsonObject toJson() const override;
    static Interstitial fromJson(const QJsonObject &json, QString filePath = {});

    QString storageType() const override { return QStringLiteral("interstitial"); }

    QString reviewContent() const override { return m_content; }
    void setReviewContent(QString content) override { m_content = std::move(content); }

private:
    Kind m_kind = Kind::Custom;
    QString m_title;
    QString m_content;
    bool m_pageBreakBefore = false;
    bool m_pageBreakAfter = false;
    bool m_includeInTableOfContents = true;
    bool m_includeInPageNumbering = true;
};

// On-disk JSON key for an Interstitial::Kind -- fixed English tokens, part
// of the file format. Must never change with the active language.
QString interstitialKindToString(Interstitial::Kind kind);
Interstitial::Kind interstitialKindFromString(const QString &str);

// User-facing label for an Interstitial::Kind (e.g. a "type" dropdown) --
// goes through the language system via Interstitial::tr().
QString interstitialKindDisplayName(Interstitial::Kind kind);
