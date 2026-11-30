#include "services/OrderService.h"
#include "data/CatalogRepository.h"
#include "data/DbError.h"

#include <QSqlError>
#include <stdexcept>

namespace gm {

OrderService::OrderService(QSqlDatabase db)
    : m_db(db), m_cars(db), m_orders(db)
{
}

void OrderService::validateDetails(Id clientId, Id carId, std::optional<int> mileage) const
{
    if (clientId <= 0 || carId <= 0)
        throw std::invalid_argument("A client and a car must be selected");
    if (mileage && *mileage < 0)
        throw std::invalid_argument("Mileage must be non-negative");

    const auto car = m_cars.findById(carId);
    if (!car || car->clientId != clientId)
        throw std::invalid_argument("The car must belong to the selected client");
}

Id OrderService::createOrder(Id clientId, Id carId, const QString& complaint,
                             std::optional<int> mileage)
{
    validateDetails(clientId, carId, mileage);
    Order order;
    order.clientId = clientId;
    order.carId = carId;
    order.status = OrderStatus::Accepted;
    order.complaint = complaint;
    order.mileage = mileage;
    return m_orders.add(order);
}

bool OrderService::editOrder(const Order& order)
{
    const auto saved = m_orders.findById(order.id);
    if (!saved || order_status::isFinal(saved->status))
        return false;
    validateDetails(order.clientId, order.carId, order.mileage);
    return m_orders.updateDetails(order, saved->status);
}

bool OrderService::changeStatus(Id id, OrderStatus from, OrderStatus to)
{
    if (!order_status::canTransition(from, to))
        return false;
    if (!m_db.transaction())
        throw DbError(m_db.lastError().text());
    try {
        if (!m_orders.updateStatus(id, from, to)) {
            if (!m_db.rollback())
                throw DbError(m_db.lastError().text());
            return false;
        }
        if (to == OrderStatus::Cancelled)
            CatalogRepository(m_db).returnOrderParts(id);
        m_orders.addStatusHistory(id, from, to);
        if (!m_db.commit())
            throw DbError(m_db.lastError().text());
    } catch (...) {
        m_db.rollback();
        throw;
    }
    return true;
}

} // namespace gm
