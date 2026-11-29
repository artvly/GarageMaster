#pragma once

#include "domain/Entities.h"

#include <QList>
#include <QSqlDatabase>
#include <optional>

namespace gm {

struct OrderSummary {
    Order order;
    QString clientName;
    QString carPlate;
    QString carBrand;
    QString carModel;
};

class OrderRepository
{
public:
    explicit OrderRepository(QSqlDatabase db);

    Id add(const Order& order);

    /// Читает основные поля заказа. Возвращает std::nullopt, если заказ не найден
    std::optional<Order> findById(Id id) const;

    /// Заказы с данными клиента и автомобиля, от новых к старым
    QList<OrderSummary> list() const;

private:
    QSqlDatabase m_db;
};

} // namespace gm
