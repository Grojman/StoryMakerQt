#include "BookElement.h"

BookElement::BookElement(int id, QString name)
    : m_id(id)
    , m_name(std::move(name))
{
}

QJsonObject BookElement::baseFields() const
{
    QJsonObject json;
    json["id"] = m_id;
    json["name"] = m_name;
    return json;
}
