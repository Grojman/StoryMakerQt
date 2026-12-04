#include "Book.h"

#include "BookFormatVersion.h"

#include <QJsonArray>

Book::Book(QString title, QString author)
    : m_title(std::move(title))
    , m_author(std::move(author))
    , m_createdAt(QDateTime::currentDateTime())
{
}

QJsonObject Book::toJson() const
{
    QJsonObject json;
    json["title"] = m_title;
    json["author"] = m_author;
    json["createdAt"] = m_createdAt.toString(Qt::ISODate);
    json["appVersion"] = m_appVersion;
    json[QLatin1String(BookFormatVersion::kBookJsonKey)] = BookFormatVersion::kCurrent;
    json["cover"] = m_cover.toJson();
    json["about"] = m_about;
    json["mainPlotSummary"] = m_mainPlotSummary;
    json["mainPlotStatus"] = subplotStatusToString(m_mainPlotStatus);

    QJsonArray items;
    for (const ItemRef &ref : itemOrder()) {
        QJsonObject item;
        item["type"] = ref.type;
        item["id"] = ref.id;
        items.append(item);
    }
    json["items"] = items;

    return json;
}

Book Book::fromJson(const QJsonObject &json)
{
    Book book(json["title"].toString(), json["author"].toString());
    book.setCreatedAt(QDateTime::fromString(json["createdAt"].toString(), Qt::ISODate));
    book.setAppVersion(json["appVersion"].toString(currentAppVersion()));
    book.setCover(CoverPage::fromJson(json["cover"].toObject()));
    book.setAbout(json["about"].toString());
    book.setMainPlotSummary(json["mainPlotSummary"].toString());
    book.setMainPlotStatus(subplotStatusFromString(json["mainPlotStatus"].toString()));

    for (const QJsonValue &value : json["items"].toArray()) {
        const QJsonObject item = value.toObject();
        book.m_loadedItemOrder.append({item["type"].toString(), item["id"].toInt()});
    }

    return book;
}

QVector<Book::ItemRef> Book::itemOrder() const
{
    QVector<ItemRef> result;
    result.reserve(static_cast<int>(m_items.size()));
    for (const auto &item : m_items)
        result.append({item->storageType(), item->id()});
    return result;
}

void Book::moveItem(int from, int to)
{
    if (from == to || from < 0 || to < 0
        || static_cast<size_t>(from) >= m_items.size() || static_cast<size_t>(to) >= m_items.size())
        return;

    auto item = std::move(m_items[static_cast<size_t>(from)]);
    m_items.erase(m_items.begin() + from);
    m_items.insert(m_items.begin() + to, std::move(item));
}

void Book::renumberParts()
{
    int partNumber = 0;
    for (auto &item : m_items) {
        auto *interstitial = dynamic_cast<Interstitial *>(item.get());
        if (interstitial && interstitial->kind() == Interstitial::Kind::Part)
            interstitial->setTitle(Interstitial::tr("Part %1").arg(++partNumber));
    }
}
