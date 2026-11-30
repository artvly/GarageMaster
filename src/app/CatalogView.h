#pragma once

#include "data/CatalogRepository.h"

#include <QWidget>

class QTableWidget;

class CatalogView : public QWidget
{
public:
    CatalogView(QSqlDatabase db, bool stock, QWidget* parent = nullptr);
    void reload();

private:
    void edit(bool existing);
    void removeService();
    void receivePart();

    gm::CatalogRepository m_catalog;
    bool m_stock;
    QTableWidget* m_table;
};
