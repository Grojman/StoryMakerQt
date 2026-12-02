#include "FieldTemplate.h"

#include <QJsonArray>

QJsonObject TemplateField::toJson() const
{
    QJsonObject json;
    json["key"] = key;
    json["defaultValue"] = defaultValue;
    return json;
}

TemplateField TemplateField::fromJson(const QJsonObject &json)
{
    TemplateField field;
    field.key = json["key"].toString();
    field.defaultValue = json["defaultValue"].toString();
    return field;
}

FieldTemplate::FieldTemplate(int id, QString name)
    : BookElement(id, std::move(name))
{
}

QJsonObject FieldTemplate::toJson() const
{
    QJsonObject json = baseFields();

    QJsonArray fields;
    for (const TemplateField &field : m_fields)
        fields.append(field.toJson());
    json["fields"] = fields;

    return json;
}

FieldTemplate FieldTemplate::fromJson(const QJsonObject &json)
{
    FieldTemplate tmpl(json["id"].toInt(), json["name"].toString());

    QVector<TemplateField> fields;
    for (const QJsonValue &value : json["fields"].toArray())
        fields.append(TemplateField::fromJson(value.toObject()));
    tmpl.setFields(std::move(fields));

    return tmpl;
}
