#include "data/UserRepository.h"

#include "data/SqlQueryUtils.h"
#include "security/PasswordHasher.h"

#include <QVariant>

namespace gm {
namespace {

const auto columns = QStringLiteral("id, login, full_name, role, is_active, must_change_password");
const auto adminExists = QStringLiteral(
    "EXISTS (SELECT 1 FROM users a WHERE a.id = :actor AND a.role = 'admin' "
    "AND a.is_active = 1 AND a.must_change_password = 0)");

User readUser(const QSqlQuery& query)
{
    return {query.value(0).toLongLong(), query.value(1).toString(), query.value(2).toString(),
            query.value(3).toString() == QStringLiteral("admin") ? Role::Admin : Role::Manager,
            query.value(4).toBool(), query.value(5).toBool()};
}

} // namespace

std::optional<User> UserRepository::authenticate(const QString& login, const QString& password) const
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral(
        "SELECT %1, password_hash, password_salt FROM users WHERE login = :login AND is_active = 1")
        .arg(columns));
    query.bindValue(QStringLiteral(":login"), login.trimmed());
    execOrThrow(query);
    if (!query.next()) {
        if (query.lastError().isValid())
            throw DbError(query.lastError().text());
        return std::nullopt;
    }
    if (!PasswordHasher::verify(password, query.value(6).toString(), query.value(7).toString()))
        return std::nullopt;
    return readUser(query);
}

QList<User> UserRepository::list() const
{
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral("SELECT %1 FROM users ORDER BY login, id").arg(columns));
    execOrThrow(query);
    QList<User> users;
    while (query.next())
        users.append(readUser(query));
    if (query.lastError().isValid())
        throw DbError(query.lastError().text());
    return users;
}

bool UserRepository::save(Id administratorId, const User& user, const QString& temporaryPassword)
{
    const auto login = user.login.trimmed();
    const auto name = user.fullName.trimmed();
    if (login.isEmpty() || name.isEmpty() || (!user.id && temporaryPassword.trimmed().isEmpty()))
        return false;
    if (user.id == administratorId &&
        (user.role != Role::Admin || !user.isActive || !temporaryPassword.isEmpty()))
        return false;
    if (!temporaryPassword.isEmpty() && temporaryPassword.trimmed().isEmpty())
        return false;

    const bool reset = !temporaryPassword.isEmpty();
    QSqlQuery query(m_db);
    const auto passwordFields = reset
        ? QStringLiteral(", password_hash = :hash, password_salt = :salt, must_change_password = 1")
        : QString();
    if (user.id) {
        prepareOrThrow(query, QStringLiteral(
            "UPDATE users SET login = :login, full_name = :name, role = :role, is_active = :active")
            + passwordFields + QStringLiteral(" WHERE id = :id AND ") + adminExists);
        query.bindValue(QStringLiteral(":id"), user.id);
    } else {
        prepareOrThrow(query, QStringLiteral(
            "INSERT INTO users (login, full_name, role, is_active, password_hash, password_salt, must_change_password) "
            "SELECT :login, :name, :role, :active, :hash, :salt, 1 WHERE ") + adminExists);
    }
    query.bindValue(QStringLiteral(":actor"), administratorId);
    query.bindValue(QStringLiteral(":login"), login);
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":role"),
                    user.role == Role::Admin ? QStringLiteral("admin") : QStringLiteral("manager"));
    query.bindValue(QStringLiteral(":active"), user.isActive);
    if (reset) {
        const auto password = PasswordHasher::hash(temporaryPassword);
        query.bindValue(QStringLiteral(":hash"), password.hash);
        query.bindValue(QStringLiteral(":salt"), password.salt);
    }
    execOrThrow(query);
    return query.numRowsAffected() == 1;
}

bool UserRepository::remove(Id administratorId, Id userId)
{
    if (administratorId == userId)
        return false;
    QSqlQuery query(m_db);
    prepareOrThrow(query, QStringLiteral("DELETE FROM users WHERE id = :id AND ") + adminExists);
    query.bindValue(QStringLiteral(":id"), userId);
    query.bindValue(QStringLiteral(":actor"), administratorId);
    execOrThrow(query);
    return query.numRowsAffected() == 1;
}

} // namespace gm
