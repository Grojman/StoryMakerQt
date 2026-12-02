#include "CoverPage.h"

QJsonObject CoverPage::toJson() const
{
    QJsonObject json;
    json["imagePath"] = m_imagePath;
    json["subtitle"] = m_subtitle;
    return json;
}

CoverPage CoverPage::fromJson(const QJsonObject &json)
{
    CoverPage cover;
    cover.setImagePath(json["imagePath"].toString());
    cover.setSubtitle(json["subtitle"].toString());
    return cover;
}
