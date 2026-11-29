#include "data/ClientRepository.h"

#include "data/DbError.h"
#include "data/SqlQueryUtils.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace gm {

namespace {

/// Список столбцов для SELECT
const QString kColumns = QStringLiteral("id, full_name, phone, email, note");

/// Пустая строка сохраняется как NULL: «телефон не указан», а не «телефон — пустая строка».
QVariant nullIfEmpty(const QString& value)
{
    const QString trimmed = value.trimmed();
    return trimmed.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(trimmed);
}

/// Текущая строка результата -> Client. Порядок полей — как в kColumns.
Client readClient(const QSqlQuery& q)
{
    Client c;
    c.id = q.value(0).toLongLong();
    c.fullName = q.value(1).toString();
    c.phone = q.value(2).toString();   // NULL -> пустая строка
    c.email = q.value(3).toString();
    c.note = q.value(4).toString();
    return c;
}

/// Привязывает поля клиента к именованным параметрам запроса INSERT/UPDATE.
void bindClient(QSqlQuery& q, const Client& c)
{
    q.bindValue(QStringLiteral(":full_name"), c.fullName.trimmed());
    q.bindValue(QStringLiteral(":search_name"), ClientRepository::makeSearchName(c.fullName));
    q.bindValue(QStringLiteral(":phone"), nullIfEmpty(c.phone));
    q.bindValue(QStringLiteral(":email"), nullIfEmpty(c.email));
    q.bindValue(QStringLiteral(":note"), nullIfEmpty(c.note));
}

} // namespace

ClientRepository::ClientRepository(QSqlDatabase db)
    : m_db(std::move(db))
{
}

Id ClientRepository::add(const Client& client)
{
    QSqlQuery q(m_db);
    prepareOrThrow(q, QStringLiteral(
        "INSERT INTO clients (full_name, search_name, phone, email, note) "
        "VALUES (:full_name, :search_name, :phone, :email, :note)"));
    bindClient(q, client);
    execOrThrow(q);
    return q.lastInsertId().toLongLong();
}

bool ClientRepository::update(const Client& client)
{
    QSqlQuery q(m_db);
    prepareOrThrow(q, QStringLiteral(
        "UPDATE clients SET full_name = :full_name, search_name = :search_name, "
        "phone = :phone, email = :email, note = :note WHERE id = :id"));
    bindClient(q, client);
    q.bindValue(QStringLiteral(":id"), client.id);
    execOrThrow(q);
    return q.numRowsAffected() > 0;
}

bool ClientRepository::remove(Id id)
{
    QSqlQuery q(m_db);
    prepareOrThrow(q, QStringLiteral("DELETE FROM clients WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    execOrThrow(q);
    return q.numRowsAffected() > 0;
}

std::optional<Client> ClientRepository::findById(Id id) const
{
    QSqlQuery q(m_db);
    prepareOrThrow(q, QStringLiteral("SELECT %1 FROM clients WHERE id = :id").arg(kColumns));
    q.bindValue(QStringLiteral(":id"), id);
    execOrThrow(q);
    if (!q.next())
        return std::nullopt;
    return readClient(q);
}

QList<Client> ClientRepository::search(const QString& text, int limit) const
{
    const QString needle = makeSearchName(text);

    QSqlQuery q(m_db);
    if (needle.isEmpty()) {
        prepareOrThrow(q, QStringLiteral("SELECT %1 FROM clients ORDER BY search_name LIMIT :limit")
                       .arg(kColumns));
    } else {
        // Один и тот же шаблон привязан дважды под разными именами: так надёжнее,
        // чем повторять одно имя параметра в запросе.
        prepareOrThrow(q, QStringLiteral(
                       "SELECT %1 FROM clients "
                       "WHERE search_name LIKE :p_name ESCAPE '\\' "
                       "   OR phone       LIKE :p_phone ESCAPE '\\' "
                       "ORDER BY search_name LIMIT :limit")
                       .arg(kColumns));
        const QString pattern = QStringLiteral("%") + escapeLike(needle) + QStringLiteral("%");
        q.bindValue(QStringLiteral(":p_name"), pattern);
        q.bindValue(QStringLiteral(":p_phone"), pattern);
    }
    q.bindValue(QStringLiteral(":limit"), limit);
    execOrThrow(q);

    QList<Client> result;
    while (q.next())
        result.append(readClient(q));
    return result;
}

int ClientRepository::rebuildSearchNames()
{
    // 1. Собираем записи с пустым ключом поиска.
    QList<QPair<Id, QString>> pending;
    {
        QSqlQuery q(m_db);
        prepareOrThrow(q, QStringLiteral("SELECT id, full_name FROM clients WHERE search_name = ''"));
        execOrThrow(q);
        while (q.next())
            pending.append({q.value(0).toLongLong(), q.value(1).toString()});
    }
    if (pending.isEmpty())
        return 0;

    // 2. Обновляем их одной транзакцией: либо все, либо ни одной.
    if (!m_db.transaction())
        throw DbError(QStringLiteral("Не удалось начать транзакцию: %1").arg(m_db.lastError().text()));
    try {
        QSqlQuery q(m_db);
        prepareOrThrow(q, QStringLiteral("UPDATE clients SET search_name = :search_name WHERE id = :id"));
        for (const auto& [id, fullName] : pending) {
            q.bindValue(QStringLiteral(":search_name"), makeSearchName(fullName));
            q.bindValue(QStringLiteral(":id"), id);
            execOrThrow(q);
        }
    } catch (...) {
        m_db.rollback();
        throw;
    }
    if (!m_db.commit())
        throw DbError(QStringLiteral("Не удалось сохранить изменения: %1").arg(m_db.lastError().text()));
    return pending.size();
}

QString ClientRepository::makeSearchName(const QString& fullName)
{
    QString key = fullName.simplified().toLower();
    key.replace(QChar(0x0451), QChar(0x0435)); // ё → е
    return key;
}

QString ClientRepository::escapeLike(const QString& text)
{
    QString escaped;
    escaped.reserve(text.size());
    for (const QChar ch : text) {
        if (ch == QChar('\\') || ch == QChar('%') || ch == QChar('_'))
            escaped += QChar('\\');
        escaped += ch;
    }
    return escaped;
}

} // namespace gm
