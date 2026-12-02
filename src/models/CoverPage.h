#pragma once

#include <QJsonObject>
#include <QString>

// The book's cover -- exactly one per book, not reorderable, not part of
// the manuscript sequence (see Book::items()). A dedicated small type
// rather than a bare QString path (which is all the C# app ever modeled --
// and only as an export setting, PdfSettings.CoverPath, never as real book
// content) so it can grow -- subtitle, whether to render the title over the
// image, ... -- without Book itself accumulating one scalar field at a time.
class CoverPage
{
public:
    CoverPage() = default;

    // Path into the book's shared images folder (see
    // BookFileService::kImagesDirName), empty if no cover image has been set.
    const QString &imagePath() const { return m_imagePath; }
    void setImagePath(QString imagePath) { m_imagePath = std::move(imagePath); }

    // Optional text shown alongside the title on the cover -- empty if unused.
    const QString &subtitle() const { return m_subtitle; }
    void setSubtitle(QString subtitle) { m_subtitle = std::move(subtitle); }

    QJsonObject toJson() const;
    static CoverPage fromJson(const QJsonObject &json);

private:
    QString m_imagePath;
    QString m_subtitle;
};
