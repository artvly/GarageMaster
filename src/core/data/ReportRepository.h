#pragma once

#include "domain/Entities.h"

#include <QSqlDatabase>

namespace gm {

struct RevenueRow {
    Id orderId;
    QDateTime issuedAt;
    money::Kopecks total;
};

struct CompletedWorkRow {
    Id orderId;
    QDateTime completedAt;
    QString name;
    qint64 quantity;
    money::Kopecks total;
};

class ReportRepository
{
public:
    explicit ReportRepository(QSqlDatabase db) : m_db(db) {}

    QList<RevenueRow> revenue(QDate from, QDate through) const;
    QList<CompletedWorkRow> completedWork(QDate from, QDate through) const;

private:
    QSqlDatabase m_db;
};

} // namespace gm
