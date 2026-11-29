#include "data/OrderRepository.h"

#include "data/DbError.h"
#include "data/SqlQueryUtils.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <utility>

namespace gm {

namespace {

const QString kColumns = QStringLiteral(
    "o.id, o.client_id, o.car_id, o.created_by, o.status, "
    "o.mileage, o.complaint, o.created_at, o.closed_at");

Order readOrder(const QSqlQuery& query)
{
    Order order;
    order.id = query.value(0).toLongLong();
    order.clientId = query.value(1).toLongLong();
    order.carId = query.value(2).toLongLong();
    if (!query.isNull(3))
        order.createdBy = query.value(3).toLongLong();

    const QString statusCode = query.value(4).toString();
    const auto status = order_status::fromDb(statusCode);
    if (!status)
        throw DbError(QStringLiteral("Неизвестный статус заказа %1: %2").arg(order.id).arg(statusCode));
    order.status = *status;

    if (!query.isNull(5))
        order.mileage = query.value(5).toInt();
    order.complaint = query.value(6).toString();
    order.createdAt = QDateTime::fromString(query.value(7).toString(), Qt::ISODate);
    order.closedAt = QDateTime::fromString(query.value(8).toString(), Qt::ISODate);
    return order;
}

} // namespace

OrderRepository::OrderRepository(QSqlDatabase db)
    : m_db(std::move(db))
{
}

Id OrderRepository::add(const Order& order)
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral(
        "INSERT INTO orders (client_id, car_id, created_by, status, mileage, complaint) "
        "VALUES (:client_id, :car_id, :created_by, :status, :mileage, :complaint)"));
    query.bindValue(QStringLiteral(":client_id"), order.clientId);
    query.bindValue(QStringLiteral(":car_id"), order.carId);
    query.bindValue(QStringLiteral(":created_by"),
                    order.createdBy ? QVariant(*order.createdBy) : QVariant(QMetaType::fromType<Id>()));
    query.bindValue(QStringLiteral(":status"), order_status::toDb(order.status));
    query.bindValue(QStringLiteral(":mileage"),
                    order.mileage ? QVariant(*order.mileage) : QVariant(QMetaType::fromType<int>()));
    const QString complaint = order.complaint.trimmed();
    query.bindValue(QStringLiteral(":complaint"),
                    complaint.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(complaint));
    execOrThrow(query);
    return query.lastInsertId().toLongLong();
}

std::optional<Order> OrderRepository::findById(Id id) const
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral("SELECT %1 FROM orders o WHERE o.id = :id").arg(kColumns));
    query.bindValue(QStringLiteral(":id"), id);
    execOrThrow(query);
    if (query.next())
        return readOrder(query);
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return std::nullopt;
}

QList<OrderSummary> OrderRepository::list() const
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral(
        "SELECT %1, c.full_name, a.plate, a.brand, a.model "
        "FROM orders o "
        "JOIN clients c ON c.id = o.client_id "
        "JOIN cars a ON a.id = o.car_id "
        "ORDER BY o.created_at DESC, o.id DESC").arg(kColumns));
    execOrThrow(query);

    QList<OrderSummary> orders;
    while (query.next())
        orders.append(OrderSummary{readOrder(query), query.value(9).toString(),
                                    query.value(10).toString(), query.value(11).toString(),
                                    query.value(12).toString()});
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return orders;
}

} // namespace gm
