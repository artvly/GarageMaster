#include "ClientsView.h"
#include "data/DbError.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>

namespace {

void configureTable(QTableView* table, QStandardItemModel* model)
{
    table->setModel(model);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
}

void appendRow(QStandardItemModel* model, gm::Id id, const QStringList& values)
{
    QList<QStandardItem*> items;
    for (const auto& value : values)
        items.append(new QStandardItem(value));
    items.first()->setData(id, Qt::UserRole);
    model->appendRow(items);
}

gm::Id selectedId(QTableView* table)
{
    const auto rows = table->selectionModel()->selectedRows();
    return rows.isEmpty() ? 0 : rows.first().data(Qt::UserRole).toLongLong();
}

void selectId(QTableView* table, gm::Id id)
{
    for (int row = 0; row < table->model()->rowCount(); ++row) {
        if (table->model()->index(row, 0).data(Qt::UserRole).toLongLong() == id) {
            table->selectRow(row);
            return;
        }
    }
}

void showError(QWidget* parent, const gm::DbError& error)
{
    QMessageBox::warning(parent, QStringLiteral("Ошибка базы данных"), error.message());
}

} // namespace

//инициализация
ClientsView::ClientsView(QSqlDatabase db, QWidget* parent)
    : QWidget(parent), m_clients(db), m_cars(db)
{
    auto* layout = new QVBoxLayout(this);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(QStringLiteral("Поиск клиента по ФИО или телефону"));
    layout->addWidget(m_search);
    auto* splitter = new QSplitter(Qt::Vertical, this);
    layout->addWidget(splitter);

    auto* clients = new QWidget(splitter);
    auto* clientLayout = new QVBoxLayout(clients);
    auto* clientButtons = new QHBoxLayout;
    auto* addClient = new QPushButton(QStringLiteral("Добавить клиента"), clients);
    addClient->setProperty("appearance", QStringLiteral("primary"));
    m_editClient = new QPushButton(QStringLiteral("Изменить клиента"), clients);
    m_deleteClient = new QPushButton(QStringLiteral("Удалить клиента"), clients);
    m_deleteClient->setProperty("appearance", QStringLiteral("danger"));

    clientButtons->addWidget(addClient);
    clientButtons->addWidget(m_editClient);
    clientButtons->addWidget(m_deleteClient);
    clientButtons->addStretch();
    clientLayout->addLayout(clientButtons);
    
    m_clientModel = new QStandardItemModel(this);
    m_clientModel->setHorizontalHeaderLabels({QStringLiteral("ФИО"), QStringLiteral("Телефон"), QStringLiteral("Email"), QStringLiteral("Примечание")});
    m_clientTable = new QTableView(clients);
    configureTable(m_clientTable, m_clientModel);
    clientLayout->addWidget(m_clientTable);

    auto* cars = new QWidget(splitter);
    auto* carLayout = new QVBoxLayout(cars);
    carLayout->addWidget(new QLabel(QStringLiteral("Автомобили выбранного клиента"), cars));
    auto* carButtons = new QHBoxLayout;
    m_addCar = new QPushButton(QStringLiteral("Добавить автомобиль"), cars);
    m_addCar->setProperty("appearance", QStringLiteral("primary"));
    m_editCar = new QPushButton(QStringLiteral("Изменить автомобиль"), cars);

    carButtons->addWidget(m_addCar);
    carButtons->addWidget(m_editCar);
    carButtons->addStretch();
    carLayout->addLayout(carButtons);

    m_carModel = new QStandardItemModel(this);
    m_carModel->setHorizontalHeaderLabels({QStringLiteral("Госномер"), QStringLiteral("Марка"), QStringLiteral("Модель"), QStringLiteral("VIN"), QStringLiteral("Год"), QStringLiteral("Пробег, км")});
    m_carTable = new QTableView(cars);
    configureTable(m_carTable, m_carModel);
    carLayout->addWidget(m_carTable);

    connect(m_search, &QLineEdit::textChanged, this, [this] { reloadClients(); });
    connect(m_clientTable->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this] { reloadCars(); });
    connect(m_carTable->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this] { m_editCar->setEnabled(selectedCar() != 0); });
    connect(addClient, &QPushButton::clicked, this, [this] { editClient(false); });
    connect(m_editClient, &QPushButton::clicked, this, [this] { editClient(true); });
    connect(m_deleteClient, &QPushButton::clicked, this, &ClientsView::deleteClient);
    connect(m_addCar, &QPushButton::clicked, this, [this] { editCar(false); });
    connect(m_editCar, &QPushButton::clicked, this, [this] { editCar(true); });

    reloadClients();
}

gm::Id ClientsView::selectedClient() const { return selectedId(m_clientTable); }
gm::Id ClientsView::selectedCar() const { return selectedId(m_carTable); }

void ClientsView::reloadClients(gm::Id id)
{
    try {
        const auto clients = m_clients.search(m_search->text(), -1);
        m_clientModel->removeRows(0, m_clientModel->rowCount());
        for (const auto& client : clients)
            appendRow(m_clientModel, client.id,
                      {client.fullName, client.phone, client.email, client.note});
        selectId(m_clientTable, id);
        reloadCars();
    } 
    catch (const gm::DbError& error) { showError(this, error); }
}

void ClientsView::reloadCars(gm::Id id)
{
    m_carModel->removeRows(0, m_carModel->rowCount());
    const auto clientId = selectedClient();
    m_editClient->setEnabled(clientId != 0);
    m_deleteClient->setEnabled(clientId != 0);
    m_addCar->setEnabled(clientId != 0);
    m_editCar->setEnabled(false);
    if (!clientId)
        return;
    try {
        for (const auto& car : m_cars.listByClient(clientId))
            appendRow(m_carModel, car.id, {car.plate, car.brand, car.model, car.vin,
                car.year ? QString::number(*car.year) : QString(),
                car.mileage ? QString::number(*car.mileage) : QString()});
        selectId(m_carTable, id);
    } catch (const gm::DbError& error) { showError(this, error); }
}

void ClientsView::editClient(bool existing)
{
    try {
        gm::Client client;
        if (existing) {
            const auto found = m_clients.findById(selectedClient());
            if (!found) { reloadClients(); return; }
            client = *found;
        }
        QDialog dialog(this);
        dialog.setWindowTitle(existing ? QStringLiteral("Изменить клиента") : QStringLiteral("Новый клиент"));
        auto* form = new QFormLayout(&dialog);
        auto* name = new QLineEdit(client.fullName, &dialog);
        auto* phone = new QLineEdit(client.phone, &dialog);
        auto* email = new QLineEdit(client.email, &dialog);
        auto* note = new QLineEdit(client.note, &dialog);

        form->addRow(QStringLiteral("ФИО *"), name);
        form->addRow(QStringLiteral("Телефон"), phone);
        form->addRow(QStringLiteral("Email"), email);
        form->addRow(QStringLiteral("Примечание"), note);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
            if (name->text().trimmed().isEmpty()) {
                QMessageBox::warning(&dialog, dialog.windowTitle(), QStringLiteral("Укажите ФИО клиента."));
                return;
            }
            client.fullName = name->text().trimmed();
            client.phone = phone->text().trimmed();
            client.email = email->text().trimmed();
            client.note = note->text().trimmed();
            try {
                if (existing) {
                    if (!m_clients.update(client)) {
                        QMessageBox::warning(&dialog, dialog.windowTitle(), QStringLiteral("Клиент уже удалён."));
                        return;
                    }
                } else { client.id = m_clients.add(client); }
                dialog.accept();
            } catch (const gm::DbError& error) { showError(&dialog, error); }
        });
        if (dialog.exec() == QDialog::Accepted) {
            m_search->clear();
            reloadClients(client.id);
        }
    } catch (const gm::DbError& error) { showError(this, error); }
}

void ClientsView::deleteClient()
{
    const auto id = selectedClient();
    if (!id || QMessageBox::question(this, QStringLiteral("Удаление клиента"),
            QStringLiteral("Удалить выбранного клиента?")) != QMessageBox::Yes)
        return;
    try {
        if (!m_cars.listByClient(id).isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("Удаление клиента"),
                QStringLiteral("У клиента есть автомобили. Удаление запрещено для сохранения связанных данных."));
            return;
        }
        m_clients.remove(id);
        reloadClients();
    } catch (const gm::DbError& error) { showError(this, error); }
}

void ClientsView::editCar(bool existing)
{
    try {
        gm::Car car;
        car.clientId = selectedClient();
        if (!car.clientId)
            return;
        if (existing) {
            const auto found = m_cars.findById(selectedCar());
            if (!found) { reloadCars(); return; }
            car = *found;
        }
        QDialog dialog(this);
        dialog.setWindowTitle(existing ? QStringLiteral("Изменить автомобиль") : QStringLiteral("Новый автомобиль"));
        auto* form = new QFormLayout(&dialog);
        auto* plate = new QLineEdit(car.plate, &dialog);
        auto* brand = new QLineEdit(car.brand, &dialog);
        auto* model = new QLineEdit(car.model, &dialog);
        auto* vin = new QLineEdit(car.vin, &dialog);
        auto* year = new QLineEdit(car.year ? QString::number(*car.year) : QString(), &dialog);
        auto* mileage = new QLineEdit(car.mileage ? QString::number(*car.mileage) : QString(), &dialog);
        year->setValidator(new QIntValidator(1900, 2100, year));
        mileage->setValidator(new QIntValidator(0, 2147483647, mileage));

        form->addRow(QStringLiteral("Госномер *"), plate);
        form->addRow(QStringLiteral("Марка"), brand);
        form->addRow(QStringLiteral("Модель"), model);
        form->addRow(QStringLiteral("VIN"), vin);
        form->addRow(QStringLiteral("Год выпуска"), year);
        form->addRow(QStringLiteral("Пробег, км"), mileage);
        
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
            const auto vinText = vin->text().trimmed().toUpper();
            const QRegularExpression vinPattern(QStringLiteral("^[A-HJ-NPR-Z0-9]{17}$"));
            if (plate->text().trimmed().isEmpty()
                || (!vinText.isEmpty() && !vinPattern.match(vinText).hasMatch())
                || (!year->text().isEmpty() && !year->hasAcceptableInput())
                || (!mileage->text().isEmpty() && !mileage->hasAcceptableInput())) {
                QMessageBox::warning(&dialog, dialog.windowTitle(),
                    QStringLiteral("Укажите госномер. VIN — 17 латинских букв и цифр без I, O, Q. "
                                   "Год — от 1900 до 2100, пробег — целое неотрицательное число."));
                return;
            }
            car.plate = plate->text().trimmed().toUpper();
            car.brand = brand->text().trimmed();
            car.model = model->text().trimmed();
            car.vin = vinText;
            car.year = year->text().isEmpty() ? std::nullopt : std::optional<int>(year->text().toInt());
            car.mileage = mileage->text().isEmpty() ? std::nullopt : std::optional<int>(mileage->text().toInt());
            try {
                if (existing) {
                    if (!m_cars.update(car)) {
                        QMessageBox::warning(&dialog, dialog.windowTitle(), QStringLiteral("Автомобиль уже удалён."));
                        return;
                    }
                } else { car.id = m_cars.add(car); }
                dialog.accept();
            } catch (const gm::DbError& error) { showError(&dialog, error); }
        });
        if (dialog.exec() == QDialog::Accepted)
            reloadCars(car.id);
    } catch (const gm::DbError& error) { showError(this, error); }
}
