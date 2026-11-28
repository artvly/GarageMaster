#pragma once

#include "domain/Entities.h"

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <optional>

namespace gm {

class CarRepository
{
public:
    explicit CarRepository(QSqlDatabase db);

    /// Добавляет машину клиенту (поле id игнорируется). Возвращает id новой записи.
    Id add(const Car& car);

    /// Обновляет автомобиль по car.id. Возвращает false, если автомобиль не найден.
    bool update(const Car& car);

    /// Возвращает false, если автомобиль не найден.
    /// Если автомобиль указан в заказе, удаление вызовет DbError.
    bool remove(Id id);

    std::optional<Car> findById(Id id) const;
    
    /// Автомобили клиента в порядке госномера и id.
    QList<Car> listByClient(Id clientId) const;

private:
    QSqlDatabase m_db;
};

} // namespace gm
