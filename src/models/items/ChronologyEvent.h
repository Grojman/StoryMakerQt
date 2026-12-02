#pragma once

#include "../BookElement.h"
#include "../TimeValue.h"

// All chronology events are stored together in a single "chronology.json" collection.
class ChronologyEvent : public BookElement
{
public:
    ChronologyEvent() = default;
    ChronologyEvent(int id, QString name);

    const TimeValue &duration() const { return m_duration; }
    void setDuration(TimeValue duration) { m_duration = std::move(duration); }

    const TimeValue &position() const { return m_position; }
    void setPosition(TimeValue position) { m_position = std::move(position); }

    QJsonObject toJson() const override;
    static ChronologyEvent fromJson(const QJsonObject &json);

private:
    TimeValue m_duration;
    TimeValue m_position;
};
