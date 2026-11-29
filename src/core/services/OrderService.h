#pragma once

#include "data/CarRepository.h"
#include "data/OrderRepository.h"

namespace gm {

class OrderService
{
public:
    explicit OrderService(QSqlDatabase db);
    Id createOrder(Id clientId, Id carId, const QString& complaint, std::optional<int> mileage);

private:
    CarRepository m_cars;
    OrderRepository m_orders;
};

} // namespace gm
