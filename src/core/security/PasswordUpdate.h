#pragma once

#include "domain/Entities.h"
#include <QSqlDatabase>

namespace gm::security {

/// Меняет пароль активного пользователя после проверки текущего пароля.
/// Возвращает false при отказе или конкурентной смене пароля. Ошибки SQL вызывают DbError.
bool updatePassword(QSqlDatabase db, Id userId, const QString& currentPassword,
                    const QString& newPassword);

} // namespace gm::security
