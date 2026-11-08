#pragma once

#include "domain/Entities.h"

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <optional>

namespace gm {

/// Доступ к таблице clients. Только SQL, без бизнес-правил:
/// проверку полей и запрет удаления клиента с открытыми заказами делает ClientService.
///
/// Ошибки: «клиента нет» → std::optional / false; сбой SQL → исключение DbError.
class ClientRepository
{
public:
    explicit ClientRepository(QSqlDatabase db);

    /// Добавляет клиента (поле id игнорируется). Возвращает id новой записи.
    Id add(const Client& client);

    /// Обновляет клиента по client.id. false — клиента с таким id нет.
    bool update(const Client& client);

    /// Удаляет клиента. false — клиента с таким id нет.
    /// Если у клиента есть автомобили или заказы, БД запретит удаление (внешний ключ) → DbError.
    bool remove(Id id);

    std::optional<Client> findById(Id id) const;

    /// Клиенты, у которых ФИО или телефон содержит text (без учёта регистра, «ё» = «е»).
    /// Пустой text — все клиенты. Сортировка по ФИО, не больше limit записей.
    QList<Client> search(const QString& text, int limit = 500) const;

    /// Заполняет search_name у клиентов, где он пуст (записи, созданные до миграции 002).
    /// Возвращает число обновлённых записей. Безопасно вызывать при каждом запуске.
    int rebuildSearchNames();

    /// ФИО → ключ для поиска: нижний регистр, «ё» → «е», лишние пробелы убраны.
    static QString makeSearchName(const QString& fullName);

    /// Экранирует служебные символы LIKE (% _ \), чтобы они искались как обычные символы.
    /// Используется вместе с «LIKE ... ESCAPE '\'».
    static QString escapeLike(const QString& text);

private:
    QSqlDatabase m_db;
};

} // namespace gm
