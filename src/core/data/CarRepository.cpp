#include "data/CarRepository.h"

#include "data/DbError.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace gm {

namespace {

/// Список столбцов для SELECT
const QString kColumns = QStringLiteral("id, client_id, plate, brand, model, vin, year, mileage");

void prepare(QSqlQuery& q, const QString& sql)
{
    if (!q.prepare(sql))
        throw DbError(QStringLiteral("Ошибка подготовки запроса: %1").arg(q.lastError().text()));
}

void exec(QSqlQuery& q)
{
    if (!q.exec())
        throw DbError(QStringLiteral("Ошибка запроса к БД: %1").arg(q.lastError().text()));
}

/// Пустое необязательное поле сохраняется как SQL NULL.
QVariant nullIfEmpty(const QString& value)
{
    const QString trimmed = value.trimmed();
    return trimmed.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(trimmed);
}

/// Текущая строка результата -> Car. Порядок полей — как в kColumns.
Car readCar(const QSqlQuery& q)
{
    Car c;
    c.id = q.value(0).toLongLong();
    c.clientId = q.value(1).toLongLong();
    c.plate = q.value(2).toString();
    c.brand = q.value(3).toString();
    c.model = q.value(4).toString();
    c.vin = q.value(5).toString();
    if (!q.isNull(6))
        c.year = q.value(6).toInt();
    if (!q.isNull(7))
        c.mileage = q.value(7).toInt();
    return c;
}

/// Привязывает поля машины к именованным параметрам запроса INSERT/UPDATE.
void bindCar(QSqlQuery& q, const Car& c)
{
    q.bindValue(QStringLiteral(":clientId"), c.clientId);
    q.bindValue(QStringLiteral(":plate"), c.plate.trimmed());
    q.bindValue(QStringLiteral(":brand"), nullIfEmpty(c.brand));
    q.bindValue(QStringLiteral(":model"), nullIfEmpty(c.model));
    q.bindValue(QStringLiteral(":vin"), nullIfEmpty(c.vin));
    q.bindValue(QStringLiteral(":year"), c.year ? QVariant(*c.year) : QVariant());
    q.bindValue(QStringLiteral(":mileage"), c.mileage ? QVariant(*c.mileage) : QVariant());
}

} // namespace

CarRepository::CarRepository(QSqlDatabase db)
    : m_db(std::move(db))
{
}

Id CarRepository::add(const Car& car)
{
    QSqlQuery q(m_db);
    prepare(q, QStringLiteral(
        "INSERT INTO cars (client_id, plate, brand, model, vin, year, mileage) "
        "VALUES (:clientId, :plate, :brand, :model, :vin, :year, :mileage)"));
    bindCar(q, car);
    exec(q);
    return q.lastInsertId().toLongLong();
}

bool CarRepository::update(const Car& car)
{
    QSqlQuery q(m_db);
    prepare(q, QStringLiteral(
        "UPDATE cars SET client_id = :clientId, plate = :plate, "
        "brand = :brand, model = :model, vin = :vin, year = :year, mileage = :mileage WHERE id = :id"));
    bindCar(q, car);
    q.bindValue(QStringLiteral(":id"), car.id);
    exec(q);
    return q.numRowsAffected() > 0;
}

bool CarRepository::remove(Id id)
{
    QSqlQuery q(m_db);
    prepare(q, QStringLiteral("DELETE FROM cars WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    exec(q);
    return q.numRowsAffected() > 0;
}

std::optional<Car> CarRepository::findById(Id id) const
{
    QSqlQuery q(m_db);
    prepare(q, QStringLiteral("SELECT %1 FROM cars WHERE id = :id").arg(kColumns));
    q.bindValue(QStringLiteral(":id"), id);
    exec(q);
    if (!q.next())
        return std::nullopt;
    return readCar(q);
}

QList<Car> CarRepository::listByClient(Id clientId) const
{
    QSqlQuery q(m_db);
    prepare(q, QStringLiteral("SELECT %1 FROM cars WHERE client_id = :client_id "
                              "ORDER BY plate, id").arg(kColumns));
    q.bindValue(QStringLiteral(":client_id"), clientId);
    exec(q);

    QList<Car> cars;
    while (q.next())
        cars.append(readCar(q));
    return cars;
}

} // namespace gm
