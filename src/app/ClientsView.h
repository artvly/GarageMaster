#pragma once

#include "data/CarRepository.h"
#include "data/ClientRepository.h"
#include <QWidget>

class QLineEdit;
class QTableView;
class QStandardItemModel;
class QPushButton;

class ClientsView : public QWidget
{
public:
    explicit ClientsView(QSqlDatabase db, QWidget* parent = nullptr);

private:
    void reloadClients(gm::Id selectedId = 0);
    void reloadCars(gm::Id selectedId = 0);
    void editClient(bool existing);
    void deleteClient();
    void editCar(bool existing);
    gm::Id selectedClient() const;
    gm::Id selectedCar() const;

    gm::ClientRepository m_clients;
    gm::CarRepository m_cars;
    QLineEdit* m_search;
    QTableView* m_clientTable;
    QTableView* m_carTable;
    QStandardItemModel* m_clientModel;
    QStandardItemModel* m_carModel;
    QPushButton* m_editClient;
    QPushButton* m_deleteClient;
    QPushButton* m_addCar;
    QPushButton* m_editCar;
};
