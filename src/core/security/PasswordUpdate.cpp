#include "security/PasswordUpdate.h"
#include "security/PasswordHasher.h"
#include "data/DbError.h"
#include "data/SqlQueryUtils.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace gm::security {

bool updatePassword(QSqlDatabase db, Id userId, const QString& currentPassword,
                    const QString& newPassword)
{
    if (newPassword.isEmpty() || newPassword == currentPassword)
        return false;

    QSqlQuery query(db);
    prepareOrThrow(query, QStringLiteral("SELECT password_hash, password_salt FROM users "
                                        "WHERE id = :id AND is_active = 1"));
    query.bindValue(QStringLiteral(":id"), userId);
    execOrThrow(query);
    if (!query.next()) {
        if (query.lastError().isValid())
            throw DbError(query.lastError().text());
        return false;
    }
    const QString oldHash = query.value(0).toString();
    const QString oldSalt = query.value(1).toString();
    query.finish();
    if (!PasswordHasher::verify(currentPassword, oldHash, oldSalt))
        return false;

    const auto replacement = PasswordHasher::hash(newPassword);
    prepareOrThrow(query, QStringLiteral(
            "UPDATE users SET password_hash = :hash, password_salt = :salt, must_change_password = 0 "
            "WHERE id = :id AND is_active = 1 AND password_hash = :oldHash AND password_salt = :oldSalt"));
    query.bindValue(QStringLiteral(":id"), userId);
    query.bindValue(QStringLiteral(":hash"), replacement.hash);
    query.bindValue(QStringLiteral(":salt"), replacement.salt);
    query.bindValue(QStringLiteral(":oldHash"), oldHash);
    query.bindValue(QStringLiteral(":oldSalt"), oldSalt);
    execOrThrow(query);
    return query.numRowsAffected() == 1;
}

} // namespace gm::security
