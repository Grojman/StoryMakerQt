#pragma once

#include "../BookElement.h"

#include <QVector>

// One key + the default value it should start with -- see FieldTemplate.
// No id: edited as a whole ordered list, same idiom as Character::tags()
// (QStringList), not as individually addressable rows like DataEntry.
struct TemplateField
{
    QString key;
    QString defaultValue;

    QJsonObject toJson() const;
    static TemplateField fromJson(const QJsonObject &json);
};

// A named, reusable set of custom fields an author defines once (from
// SettingsPage's Templates category) and applies to any Character or
// Location afterward (see CharactersPage::onApplyTemplateSelected()/
// LocationsPage's equivalent) -- each field becomes a new DataEntry on that
// element, seeded with the template's defaultValue, so filling in ten
// characters that all need "Race"/"Faction"/"Magic Type" fields is a single
// click instead of retyping the same three keys every time.
//
// Character and Location templates share this one class (their shape is
// identical -- a title plus an ordered list of TemplateFields) but live in
// two separate Book collections (characterTemplates()/locationTemplates()),
// same way Character and Location themselves are separate collections
// despite both being plain BookElements.
class FieldTemplate : public BookElement
{
public:
    FieldTemplate() = default;
    FieldTemplate(int id, QString name);

    const QVector<TemplateField> &fields() const { return m_fields; }
    void setFields(QVector<TemplateField> fields) { m_fields = std::move(fields); }

    QJsonObject toJson() const override;
    static FieldTemplate fromJson(const QJsonObject &json);

private:
    QVector<TemplateField> m_fields;
};
