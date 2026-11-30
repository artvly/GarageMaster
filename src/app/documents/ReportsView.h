#pragma once

#include <QSqlDatabase>
#include <QWidget>

class QComboBox;
class QDateEdit;
class QLabel;
class QTableWidget;

class ReportsView : public QWidget
{
public:
    explicit ReportsView(QSqlDatabase db, QWidget* parent = nullptr);

private:
    struct Report {
        QStringList headers;
        QList<QStringList> rows;
        QString summary;
    };

    Report loadReport() const;
    void showReport();
    void exportReport();
    void exportClients();
    void exportOrders();

    QSqlDatabase m_db;
    QComboBox* m_type;
    QDateEdit* m_from;
    QDateEdit* m_through;
    QTableWidget* m_table;
    QLabel* m_summary;
};
