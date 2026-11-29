#pragma once

#include <QSqlDatabase>
#include <QWidget>

class QTableWidget;

class OrdersView : public QWidget
{
public:
    explicit OrdersView(QSqlDatabase db, QWidget* parent = nullptr);

private:
    void reload();
    void createOrder();

    QSqlDatabase m_db;
    QTableWidget* m_table;
};
