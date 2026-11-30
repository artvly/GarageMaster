#pragma once

#include "data/CarRepository.h"
#include "data/OrderRepository.h"

namespace gm {

class OrderService
{
public:
    explicit OrderService(QSqlDatabase db);
    Id createOrder(Id clientId, Id carId, const QString& complaint, std::optional<int> mileage);
    bool editOrder(const Order& order);
    bool changeStatus(Id id, OrderStatus from, OrderStatus to);

private:
    void validateDetails(Id clientId, Id carId, std::optional<int> mileage) const;

    QSqlDatabase m_db;
    CarRepository m_cars;
    OrderRepository m_orders;
};

} // namespace gm
