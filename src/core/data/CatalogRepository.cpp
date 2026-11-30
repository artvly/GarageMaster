#include "data/CatalogRepository.h"
#include "data/SqlQueryUtils.h"

#include <QVariant>

namespace gm {

namespace {

QSqlQuery run(QSqlDatabase db, const QString& sql, const QVariantList& arguments)
{
    QSqlQuery query(db);
    prepareOrThrow(query, sql);
    for (const auto& argument : arguments)
        query.addBindValue(argument);
    execOrThrow(query);
    return query;
}

template<typename Action>
void transaction(QSqlDatabase db, Action action)
{
    if (!db.transaction())
        throw DbError(db.lastError().text());
    try {
        action();
        if (!db.commit())
            throw DbError(db.lastError().text());
    } catch (...) {
        db.rollback();
        throw;
    }
}

void moveStock(QSqlDatabase db, Id partId, int delta, const QString& reason, const QVariant& orderId)
{
    const auto update = run(db, QStringLiteral(
        "UPDATE parts SET quantity = quantity + ? WHERE id = ? "
        "AND quantity + ? BETWEEN 0 AND 2147483647"), {delta, partId, delta});
    if (update.numRowsAffected() != 1)
        throw DbError(QStringLiteral("Недостаточно запчастей или превышен допустимый остаток."));
    run(db, QStringLiteral(
        "INSERT INTO stock_movements (part_id, delta, reason, order_id) VALUES (?, ?, ?, ?)"),
        {partId, delta, reason, orderId});
}

} // namespace

QList<CatalogService> CatalogRepository::services() const
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral(
        "SELECT id, name, price_kop, is_active FROM service_catalog ORDER BY name, id"));
    execOrThrow(query);
    QList<CatalogService> result;
    while (query.next())
        result.append(CatalogService{query.value(0).toLongLong(), query.value(1).toString(),
                                    query.value(2).toLongLong(), query.value(3).toBool()});
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return result;
}

QList<Part> CatalogRepository::parts() const
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral(
        "SELECT id, article, name, unit, price_kop, quantity, is_active FROM parts ORDER BY name, id"));
    execOrThrow(query);
    QList<Part> result;
    while (query.next())
        result.append(Part{query.value(0).toLongLong(), query.value(1).toString(),
                           query.value(2).toString(), query.value(3).toString(),
                           query.value(4).toLongLong(), query.value(5).toInt(),
                           query.value(6).toBool()});
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return result;
}

void CatalogRepository::saveService(const CatalogService& service)
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, service.id
        ? QStringLiteral("UPDATE service_catalog SET name = :name, price_kop = :price WHERE id = :id")
        : QStringLiteral("INSERT INTO service_catalog (name, price_kop) VALUES (:name, :price)"));
    query.bindValue(QStringLiteral(":name"), service.name.trimmed());
    query.bindValue(QStringLiteral(":price"), service.price);
    if (service.id)
        query.bindValue(QStringLiteral(":id"), service.id);
    execOrThrow(query);
    if (query.numRowsAffected() != 1)
        throw DbError(QStringLiteral("Услуга больше недоступна."));
}

void CatalogRepository::removeService(Id id)
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral("DELETE FROM service_catalog WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    execOrThrow(query);
}

void CatalogRepository::savePart(const Part& part)
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, part.id
        ? QStringLiteral("UPDATE parts SET name = :name, article = :article, price_kop = :price WHERE id = :id")
        : QStringLiteral("INSERT INTO parts (name, article, price_kop) VALUES (:name, :article, :price)"));
    query.bindValue(QStringLiteral(":name"), part.name.trimmed());
    query.bindValue(QStringLiteral(":article"), part.article.trimmed());
    query.bindValue(QStringLiteral(":price"), part.price);
    if (part.id)
        query.bindValue(QStringLiteral(":id"), part.id);
    execOrThrow(query);
    if (query.numRowsAffected() != 1)
        throw DbError(QStringLiteral("Запчасть больше недоступна."));
}

void CatalogRepository::receivePart(Id id, int quantity)
{
    if (quantity <= 0)
        throw DbError(QStringLiteral("Количество должно быть положительным."));
    transaction(m_db, [&] {
        moveStock(m_db, id, quantity, QStringLiteral("receipt"), QVariant());
    });
}

QList<OrderServiceLine> CatalogRepository::orderServices(Id orderId) const
{
    auto query = run(m_db, QStringLiteral(
        "SELECT id, service_id, name, price_kop, quantity FROM order_services WHERE order_id = ? ORDER BY id"),
        {orderId});
    QList<OrderServiceLine> result;
    while (query.next()) {
        OrderServiceLine line;
        line.id = query.value(0).toLongLong();
        if (!query.isNull(1))
            line.serviceId = query.value(1).toLongLong();
        line.name = query.value(2).toString();
        line.price = query.value(3).toLongLong();
        line.quantity = query.value(4).toInt();
        result.append(line);
    }
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return result;
}

QList<OrderPartLine> CatalogRepository::orderParts(Id orderId) const
{
    auto query = run(m_db, QStringLiteral(
        "SELECT id, part_id, name, price_kop, quantity FROM order_parts WHERE order_id = ? ORDER BY id"), {orderId});
    QList<OrderPartLine> result;
    while (query.next())
        result.append(OrderPartLine{query.value(0).toLongLong(), query.value(1).toLongLong(),
                                    query.value(2).toString(), query.value(3).toLongLong(),
                                    query.value(4).toInt()});
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return result;
}

void CatalogRepository::addOrderLine(Id orderId, Id catalogId, int quantity, bool part)
{
    if (quantity <= 0)
        throw DbError(QStringLiteral("Количество должно быть положительным."));
    const auto insert = part
        ? QStringLiteral("INSERT INTO order_parts (order_id, part_id, name, price_kop, quantity) "
                         "SELECT o.id, c.id, c.name, c.price_kop, ? FROM orders o CROSS JOIN parts c ")
        : QStringLiteral("INSERT INTO order_services (order_id, service_id, name, price_kop, quantity) "
                         "SELECT o.id, c.id, c.name, c.price_kop, ? FROM orders o CROSS JOIN service_catalog c ");
    transaction(m_db, [&] {
        const auto result = run(m_db, insert + QStringLiteral(
            "JOIN order_totals t ON t.order_id = o.id "
            "WHERE o.id = ? AND c.id = ? AND c.is_active = 1 "
            "AND o.status NOT IN ('issued', 'cancelled') "
            "AND c.price_kop <= (9223372036854775807 - t.services_kop - t.parts_kop) / ?"),
            {quantity, orderId, catalogId, quantity});
        if (result.numRowsAffected() != 1)
            throw DbError(QStringLiteral("Позиция недоступна, заказ закрыт или сумма слишком велика."));
        if (part)
            moveStock(m_db, catalogId, -quantity, QStringLiteral("order"), orderId);
    });
}

void CatalogRepository::removeOrderLine(Id orderId, Id lineId, bool part)
{
    const auto table = part ? QStringLiteral("order_parts") : QStringLiteral("order_services");
    transaction(m_db, [&] {
        Id partId = 0;
        int quantity = 0;
        if (part) {
            auto line = run(m_db, QStringLiteral(
                "SELECT part_id, quantity FROM order_parts WHERE id = ? AND order_id = ?"), {lineId, orderId});
            if (line.next()) {
                partId = line.value(0).toLongLong();
                quantity = line.value(1).toInt();
            } else if (line.lastError().isValid()) {
                throw DbError(line.lastError().text());
            }
        }
        const auto result = run(m_db, QStringLiteral(
            "DELETE FROM %1 WHERE id = ? AND order_id = ? "
            "AND EXISTS (SELECT 1 FROM orders WHERE id = ? AND status NOT IN ('issued', 'cancelled'))")
            .arg(table), {lineId, orderId, orderId});
        if (result.numRowsAffected() != 1)
            throw DbError(QStringLiteral("Строка недоступна или заказ закрыт."));
        if (part)
            moveStock(m_db, partId, quantity, QStringLiteral("order_return"), orderId);
    });
}

void CatalogRepository::returnOrderParts(Id orderId)
{
    // Вызывается в транзакции смены статуса. Строки остаются в отменённом заказе.
    for (const auto& line : orderParts(orderId))
        moveStock(m_db, line.partId, line.quantity, QStringLiteral("order_return"), orderId);
}

} // namespace gm
