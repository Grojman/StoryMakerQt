#include "Interstitial.h"

QString interstitialKindToString(Interstitial::Kind kind)
{
    switch (kind) {
    case Interstitial::Kind::Part:            return QStringLiteral("PART");
    case Interstitial::Kind::Dedication:      return QStringLiteral("DEDICATION");
    case Interstitial::Kind::Epigraph:        return QStringLiteral("EPIGRAPH");
    case Interstitial::Kind::Prologue:        return QStringLiteral("PROLOGUE");
    case Interstitial::Kind::Foreword:        return QStringLiteral("FOREWORD");
    case Interstitial::Kind::Afterword:       return QStringLiteral("AFTERWORD");
    case Interstitial::Kind::Acknowledgments: return QStringLiteral("ACKNOWLEDGMENTS");
    case Interstitial::Kind::Custom:          return QStringLiteral("CUSTOM");
    }
    return QStringLiteral("CUSTOM");
}

Interstitial::Kind interstitialKindFromString(const QString &str)
{
    if (str == QStringLiteral("PART"))            return Interstitial::Kind::Part;
    if (str == QStringLiteral("DEDICATION"))      return Interstitial::Kind::Dedication;
    if (str == QStringLiteral("EPIGRAPH"))        return Interstitial::Kind::Epigraph;
    if (str == QStringLiteral("PROLOGUE"))        return Interstitial::Kind::Prologue;
    if (str == QStringLiteral("FOREWORD"))        return Interstitial::Kind::Foreword;
    if (str == QStringLiteral("AFTERWORD"))       return Interstitial::Kind::Afterword;
    if (str == QStringLiteral("ACKNOWLEDGMENTS")) return Interstitial::Kind::Acknowledgments;
    return Interstitial::Kind::Custom;
}

QString interstitialKindDisplayName(Interstitial::Kind kind)
{
    switch (kind) {
    case Interstitial::Kind::Part:            return Interstitial::tr("Part");
    case Interstitial::Kind::Dedication:      return Interstitial::tr("Dedication");
    case Interstitial::Kind::Epigraph:        return Interstitial::tr("Epigraph");
    case Interstitial::Kind::Prologue:        return Interstitial::tr("Prologue");
    case Interstitial::Kind::Foreword:        return Interstitial::tr("Foreword");
    case Interstitial::Kind::Afterword:       return Interstitial::tr("Afterword");
    case Interstitial::Kind::Acknowledgments: return Interstitial::tr("Acknowledgments");
    case Interstitial::Kind::Custom:          return Interstitial::tr("Custom");
    }
    return Interstitial::tr("Custom");
}

Interstitial::Interstitial(int id, QString name, QString filePath)
    : BookItem(id, std::move(name), std::move(filePath))
{
}

void Interstitial::setKind(Kind kind)
{
    m_kind = kind;
    if (m_kind == Kind::Part)
        m_content.clear();
}

QJsonObject Interstitial::toJson() const
{
    QJsonObject json = baseFields();
    json["kind"] = interstitialKindToString(m_kind);
    json["title"] = m_title;
    json["content"] = m_content;
    json["pageBreakBefore"] = m_pageBreakBefore;
    json["pageBreakAfter"] = m_pageBreakAfter;
    json["includeInTableOfContents"] = m_includeInTableOfContents;
    json["includeInPageNumbering"] = m_includeInPageNumbering;
    return json;
}

Interstitial Interstitial::fromJson(const QJsonObject &json, QString filePath)
{
    Interstitial item(json["id"].toInt(), json["name"].toString(), std::move(filePath));

    // Set m_kind directly rather than through setKind(): fromJson() must
    // faithfully restore whatever was actually serialized -- including
    // content on a Part, if some future version ever allows that -- not
    // re-apply setKind()'s "clear content" side effect during a load.
    item.m_kind = interstitialKindFromString(json["kind"].toString());
    item.setTitle(json["title"].toString());
    item.setContent(json["content"].toString());
    item.setPageBreakBefore(json["pageBreakBefore"].toBool(false));
    item.setPageBreakAfter(json["pageBreakAfter"].toBool(false));
    item.setIncludeInTableOfContents(json["includeInTableOfContents"].toBool(true));
    item.setIncludeInPageNumbering(json["includeInPageNumbering"].toBool(true));
    return item;
}
