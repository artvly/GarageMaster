#include "data/ReportRepository.h"

#include "data/SqlQueryUtils.h"
#include <QVariant>

namespace gm {

namespace {

QSqlQuery issuedOrders(QSqlDatabase db, const QString& select, QDate from, QDate through)
{
    const auto start = from.startOfDay();
    const auto end = through.addDays(1).startOfDay();
    if (!start.isValid() || !end.isValid() || from > through)
        throw DbError(QStringLiteral("Укажите корректный период."));

    QSqlQuery query(db);
    prepareOrThrow(query, select + QStringLiteral(
        " WHERE o.status = 'issued' AND o.closed_at >= :start AND o.closed_at < :end "
        "ORDER BY o.closed_at, o.id"));
    query.bindValue(QStringLiteral(":start"), start.toUTC().toString(Qt::ISODate));
    query.bindValue(QStringLiteral(":end"), end.toUTC().toString(Qt::ISODate));
    execOrThrow(query);
    return query;
}

} // namespace

QList<RevenueRow> ReportRepository::revenue(QDate from, QDate through) const
{
    auto query = issuedOrders(m_db, QStringLiteral(
        "SELECT o.id, o.closed_at, t.services_kop + t.parts_kop "
        "FROM orders o JOIN order_totals t ON t.order_id = o.id"), from, through);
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
    auto query = issuedOrders(m_db, QStringLiteral(
        "SELECT o.id, o.closed_at, s.name, s.quantity, s.price_kop * s.quantity "
        "FROM orders o JOIN order_services s ON s.order_id = o.id"), from, through);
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
