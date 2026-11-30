#pragma once

#include "domain/Entities.h"
#include <QSqlDatabase>

namespace gm {

class CatalogRepository
{
public:
    explicit CatalogRepository(QSqlDatabase db) : m_db(db) {}

    QList<CatalogService> services() const;
    QList<Part> parts() const;
    void saveService(const CatalogService& service);
    void removeService(Id id);
    void savePart(const Part& part);
    void receivePart(Id id, int quantity);

    QList<OrderServiceLine> orderServices(Id orderId) const;
    QList<OrderPartLine> orderParts(Id orderId) const;
    void addOrderLine(Id orderId, Id catalogId, int quantity, bool part);
    void removeOrderLine(Id orderId, Id lineId, bool part);
    void returnOrderParts(Id orderId);

private:
    QSqlDatabase m_db;
};

} // namespace gm
