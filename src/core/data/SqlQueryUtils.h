#pragma once

#include "data/DbError.h"

#include <QSqlError>
#include <QSqlQuery>

namespace gm {

inline void prepareOrThrow(QSqlQuery& query, const QString& sql)
{
    if (!query.prepare(sql))
        throw DbError(QStringLiteral("Ошибка подготовки запроса: %1").arg(query.lastError().text()));
}

inline void execOrThrow(QSqlQuery& query)
{
    if (!query.exec())
        throw DbError(QStringLiteral("Ошибка запроса к БД: %1").arg(query.lastError().text()));
}

} // namespace gm
