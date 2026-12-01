#pragma once

#include "domain/Entities.h"

#include <QSqlDatabase>

namespace auth {

std::optional<gm::User> signIn(QSqlDatabase db);

} // namespace auth
