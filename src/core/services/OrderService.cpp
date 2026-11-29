#include "services/OrderService.h"

#include <stdexcept>

namespace gm {

OrderService::OrderService(QSqlDatabase db)
    : m_cars(db), m_orders(db)
{
}

Id OrderService::createOrder(Id clientId, Id carId, const QString& complaint,
                             std::optional<int> mileage)
{
    if (clientId <= 0 || carId <= 0)
        throw std::invalid_argument("A client and a car must be selected");
    if (mileage && *mileage < 0)
        throw std::invalid_argument("Mileage must be non-negative");

    const auto car = m_cars.findById(carId);
    if (!car || car->clientId != clientId)
        throw std::invalid_argument("The car must belong to the selected client");

    Order order;
    order.clientId = clientId;
    order.carId = carId;
    order.status = OrderStatus::Accepted;
    order.complaint = complaint;
    order.mileage = mileage;
    return m_orders.add(order);
}

} // namespace gm
