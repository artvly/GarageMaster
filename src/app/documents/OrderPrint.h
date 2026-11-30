#pragma once

#include "domain/Entities.h"

#include <QSqlDatabase>

class QWidget;

namespace documents {

void previewOrder(QWidget* parent, QSqlDatabase db, gm::Id orderId);

} // namespace documents
