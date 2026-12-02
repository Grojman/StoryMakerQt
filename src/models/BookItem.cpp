#include "BookItem.h"

BookItem::BookItem(int id, QString name, QString filePath)
    : BookElement(id, std::move(name))
    , m_filePath(std::move(filePath))
{
}
