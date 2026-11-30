#pragma once

#include <QSqlDatabase>
#include <QWidget>

class QTableWidget;
class QLineEdit;
class QComboBox;
class QDateEdit;
class QCheckBox;

class OrdersView : public QWidget
{
public:
    explicit OrdersView(QSqlDatabase db, QWidget* parent = nullptr);

private:
    void reload();
    void editOrder(qint64 id);
    void deleteSelected();
    void changeSelectedStatus();
    void showComposition();
    qint64 selectedId() const;

    QSqlDatabase m_db;
    QTableWidget* m_table;
    QLineEdit* m_search;
    QComboBox* m_status;
    QDateEdit* m_date;
    QCheckBox* m_filterDate;
};
