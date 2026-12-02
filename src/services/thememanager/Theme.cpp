#include "Theme.h"

#include <iterator>

namespace {

std::optional<QColor> parseColor(const QJsonObject &json, const QString &key)
{
    if (!json.contains(key))
        return std::nullopt;

    const QColor color(json.value(key).toString());
    if (!color.isValid())
        return std::nullopt;

    return color;
}

}

namespace {

// Shared role/key list between fromJson() and toJson() -- kept as a local
// helper rather than hoisted to file scope since nothing outside these two
// functions needs it.
struct RoleEntry
{
    const char *key;
    QPalette::ColorRole role;
};

const RoleEntry *paletteRoles(int &count)
{
    static const RoleEntry roles[] = {
        {"window", QPalette::Window},
        {"windowText", QPalette::WindowText},
        {"base", QPalette::Base},
        {"alternateBase", QPalette::AlternateBase},
        {"text", QPalette::Text},
        {"placeholderText", QPalette::PlaceholderText},
        {"button", QPalette::Button},
        {"buttonText", QPalette::ButtonText},
        {"brightText", QPalette::BrightText},
        {"highlight", QPalette::Highlight},
        {"highlightedText", QPalette::HighlightedText},
        {"link", QPalette::Link},
        {"toolTipBase", QPalette::ToolTipBase},
        {"toolTipText", QPalette::ToolTipText},
    };
    count = static_cast<int>(std::size(roles));
    return roles;
}

}

QJsonObject Theme::toJson() const
{
    QJsonObject json;
    json["name"] = name;
    json["isDark"] = isDark;
    json["titleFontFamily"] = titleFontFamily;
    json["bodyFontFamily"] = bodyFontFamily;

    QJsonObject paletteJson;
    int roleCount = 0;
    const RoleEntry *roles = paletteRoles(roleCount);
    for (int i = 0; i < roleCount; ++i)
        paletteJson[QString::fromLatin1(roles[i].key)] = palette.color(roles[i].role).name(QColor::HexRgb);
    json["palette"] = paletteJson;

    QJsonObject accentsJson;
    accentsJson["primary"] = accents.primary.name(QColor::HexRgb);
    accentsJson["success"] = accents.success.name(QColor::HexRgb);
    accentsJson["warning"] = accents.warning.name(QColor::HexRgb);
    accentsJson["danger"] = accents.danger.name(QColor::HexRgb);
    accentsJson["info"] = accents.info.name(QColor::HexRgb);
    json["accents"] = accentsJson;

    QJsonObject editorJson;
    editorJson["pageBackground"] = editor.pageBackground.name(QColor::HexRgb);
    editorJson["pageBorder"] = editor.pageBorder.name(QColor::HexRgb);
    editorJson["marginGuide"] = editor.marginGuide.name(QColor::HexRgb);
    json["editor"] = editorJson;

    return json;
}

std::optional<Theme> Theme::fromJson(const QJsonObject &json)
{
    Theme theme;

    theme.name = json.value("name").toString();
    if (theme.name.isEmpty())
        return std::nullopt;

    theme.isDark = json.value("isDark").toBool();
    theme.titleFontFamily = json.value("titleFontFamily").toString();
    theme.bodyFontFamily = json.value("bodyFontFamily").toString();

    const QJsonObject palette = json.value("palette").toObject();
    int roleCount = 0;
    const RoleEntry *roles = paletteRoles(roleCount);
    for (int i = 0; i < roleCount; ++i) {
        const auto color = parseColor(palette, QString::fromLatin1(roles[i].key));
        if (!color)
            return std::nullopt;
        theme.palette.setColor(roles[i].role, *color);
    }

    const QJsonObject accents = json.value("accents").toObject();
    const auto primary = parseColor(accents, "primary");
    const auto success = parseColor(accents, "success");
    const auto warning = parseColor(accents, "warning");
    const auto danger = parseColor(accents, "danger");
    const auto info = parseColor(accents, "info");
    if (!primary || !success || !warning || !danger || !info)
        return std::nullopt;
    theme.accents = {*primary, *success, *warning, *danger, *info};

    const QJsonObject editor = json.value("editor").toObject();
    const auto pageBackground = parseColor(editor, "pageBackground");
    const auto pageBorder = parseColor(editor, "pageBorder");
    const auto marginGuide = parseColor(editor, "marginGuide");
    if (!pageBackground || !pageBorder || !marginGuide)
        return std::nullopt;
    theme.editor = {*pageBackground, *pageBorder, *marginGuide};

    return theme;
}
