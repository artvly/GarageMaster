#pragma once

#include "domain/Entities.h"

#include <QSqlDatabase>

namespace gm {

class UserRepository
{
public:
    explicit UserRepository(QSqlDatabase db) : m_db(db) {}

    std::optional<User> authenticate(const QString& login, const QString& password) const;
    QList<User> list() const;
    bool save(Id administratorId, const User& user, const QString& temporaryPassword);
    bool remove(Id administratorId, Id userId);

private:
    QSqlDatabase m_db;
};

} // namespace gm
