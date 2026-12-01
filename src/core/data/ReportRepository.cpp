#include "data/ReportRepository.h"

#include "data/SqlQueryUtils.h"
#include <QVariant>

namespace gm {

namespace {

QSqlQuery queryForPeriod(QSqlDatabase db, const QString& sql, QDate from, QDate through)
{
    const auto start = from.startOfDay();
    const auto end = through.addDays(1).startOfDay();
    if (!start.isValid() || !end.isValid() || from > through)
        throw DbError(QStringLiteral("Укажите корректный период."));

    QSqlQuery query(db);
    prepareOrThrow(query, sql);
    query.bindValue(QStringLiteral(":start"), start.toUTC().toString(Qt::ISODate));
    query.bindValue(QStringLiteral(":end"), end.toUTC().toString(Qt::ISODate));
    execOrThrow(query);
    return query;
}

} // namespace

QList<RevenueRow> ReportRepository::revenue(QDate from, QDate through) const
{
    auto query = queryForPeriod(m_db, QStringLiteral(
        "SELECT o.id, o.closed_at, t.services_kop + t.parts_kop "
        "FROM orders o JOIN order_totals t ON t.order_id = o.id "
        "WHERE o.status = 'issued' AND o.closed_at >= :start AND o.closed_at < :end "
        "ORDER BY o.closed_at, o.id"), from, through);
    QList<RevenueRow> rows;
    while (query.next())
        rows.append(RevenueRow{query.value(0).toLongLong(),
            QDateTime::fromString(query.value(1).toString(), Qt::ISODate), query.value(2).toLongLong()});
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return rows;
}

QList<CompletedWorkRow> ReportRepository::completedWork(QDate from, QDate through) const
{
    // Возврат из «Выдан» сохраняет исходную дату готовности, если она есть в истории.
    auto query = queryForPeriod(m_db, QStringLiteral(
        "WITH completed_orders AS ("
        " SELECT o.id, COALESCE(("
        "  SELECT h.changed_at FROM order_status_history h"
        "  WHERE h.order_id = o.id AND h.to_status = 'ready'"
        "  ORDER BY (h.from_status IS 'issued'), h.id DESC LIMIT 1"
        " ), o.closed_at) AS completed_at"
        " FROM orders o WHERE o.status IN ('ready', 'issued')"
        ") "
        "SELECT o.id, o.completed_at, s.name, s.quantity, s.price_kop * s.quantity "
        "FROM completed_orders o JOIN order_services s ON s.order_id = o.id "
        "WHERE o.completed_at >= :start AND o.completed_at < :end "
        "ORDER BY o.completed_at, o.id, s.id"), from, through);
    QList<CompletedWorkRow> rows;
    while (query.next())
        rows.append(CompletedWorkRow{query.value(0).toLongLong(),
            QDateTime::fromString(query.value(1).toString(), Qt::ISODate), query.value(2).toString(),
            query.value(3).toLongLong(), query.value(4).toLongLong()});
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return rows;
}

} // namespace gm
