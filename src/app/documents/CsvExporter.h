#pragma once

#include <QList>
#include <QStringList>

class QWidget;

namespace documents {

void exportCsv(QWidget* parent, const QString& filename, const QStringList& headers,
               const QList<QStringList>& rows);

} // namespace documents
