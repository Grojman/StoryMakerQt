#pragma once

#include <QJsonObject>
#include <QString>

// Base class for every piece of data that belongs to a book (characters,
// locations, notes, chronology events, subplots, workbench files, chapters...).
// Concrete subclasses serialize themselves to/from JSON; toJson() is pure
// virtual so this class can never be instantiated on its own.
class BookElement
{
public:
    BookElement() = default;
    BookElement(int id, QString name);
    virtual ~BookElement() = default;

    int id() const { return m_id; }

    const QString &name() const { return m_name; }
    void setName(QString name) { m_name = std::move(name); }

    virtual QJsonObject toJson() const = 0;

protected:
    // Shared {"id": ..., "name": ...} fields; subclasses call this from their
    // own toJson() and add their extra fields on top.
    QJsonObject baseFields() const;

    int m_id = 0;
    QString m_name;
};
