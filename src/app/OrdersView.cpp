#include "OrdersView.h"

#include "data/ClientRepository.h"
#include "data/DbError.h"
#include "services/OrderService.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QIntValidator>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVariant>
#include <QVBoxLayout>

#include <limits>
#include <stdexcept>

namespace {

QString carLabel(const QString& plate, const QString& brand, const QString& model)
{
    return QStringLiteral("%1 %2 %3").arg(plate, brand, model).simplified();
}

} // namespace

OrdersView::OrdersView(QSqlDatabase db, QWidget* parent)
    : QWidget(parent), m_db(db), m_table(new QTableWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    auto* add = new QPushButton(QStringLiteral("Новый заказ"), this);
    layout->addWidget(add, 0, Qt::AlignLeft);
    layout->addWidget(m_table);

    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Номер"), QStringLiteral("Дата"),
        QStringLiteral("Клиент"), QStringLiteral("Автомобиль"), QStringLiteral("Статус")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    connect(add, &QPushButton::clicked, this, &OrdersView::createOrder);
    reload();
}

void OrdersView::reload()
{
    try {
        const auto orders = gm::OrderRepository(m_db).list();
        m_table->setRowCount(static_cast<int>(orders.size()));
        for (int row = 0; row < m_table->rowCount(); ++row) {
            const auto& entry = orders.at(row);
            const QStringList cells{
                QString::number(entry.order.id),
                entry.order.createdAt.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
                entry.clientName,
                carLabel(entry.carPlate, entry.carBrand, entry.carModel),
                gm::order_status::displayName(entry.order.status)
            };
            for (int column = 0; column < cells.size(); ++column)
                m_table->setItem(row, column, new QTableWidgetItem(cells.at(column)));
        }
    } catch (const gm::DbError& error) {
        QMessageBox::warning(this, QStringLiteral("Заказ-наряды"), error.message());
    }
}

void OrdersView::createOrder()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Новый заказ"));
    auto* form = new QFormLayout(&dialog);
    auto* clients = new QComboBox(&dialog);
    auto* cars = new QComboBox(&dialog);
    auto* complaint = new QPlainTextEdit(&dialog);
    auto* mileage = new QLineEdit(&dialog);
    mileage->setValidator(new QIntValidator(0, std::numeric_limits<int>::max(), mileage));
    form->addRow(QStringLiteral("Клиент"), clients);
    form->addRow(QStringLiteral("Автомобиль"), cars);
    form->addRow(QStringLiteral("Обращение"), complaint);
    form->addRow(QStringLiteral("Пробег, км"), mileage);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    auto* save = buttons->button(QDialogButtonBox::Save);
    save->setEnabled(false);
    cars->setEnabled(false);

    try {
        const auto available = gm::ClientRepository(m_db).search(QString(), -1);
        if (available.isEmpty()) {
            QMessageBox::information(this, dialog.windowTitle(),
                QStringLiteral("Сначала добавьте клиента и его автомобиль."));
            return;
        }
        clients->addItem(QStringLiteral("Выберите клиента"));
        for (const auto& client : available) {
            QString label = client.fullName;
            if (!client.phone.isEmpty())
                label += QStringLiteral(" · ") + client.phone;
            clients->addItem(label, client.id);
        }
    } catch (const gm::DbError& error) {
        QMessageBox::warning(this, dialog.windowTitle(), error.message());
        return;
    }

    connect(clients, &QComboBox::currentIndexChanged, &dialog, [&] {
        cars->clear();
        cars->setEnabled(false);
        const auto clientId = clients->currentData().toLongLong();
        if (!clientId)
            return;
        try {
            const auto vehicles = gm::CarRepository(m_db).listByClient(clientId);
            cars->addItem(vehicles.isEmpty() ? QStringLiteral("У клиента нет автомобилей")
                                             : QStringLiteral("Выберите автомобиль"));
            for (const auto& car : vehicles)
                cars->addItem(carLabel(car.plate, car.brand, car.model), car.id);
            cars->setEnabled(!vehicles.isEmpty());
        } catch (const gm::DbError& error) {
            QMessageBox::warning(&dialog, dialog.windowTitle(), error.message());
        }
    });
    connect(cars, &QComboBox::currentIndexChanged, &dialog, [&] {
        save->setEnabled(cars->currentData().isValid());
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        std::optional<int> distance;
        if (!mileage->text().isEmpty()) {
            bool ok = false;
            const int value = mileage->validator()->locale().toInt(mileage->text(), &ok);
            if (!ok || value < 0) {
                QMessageBox::warning(&dialog, dialog.windowTitle(),
                                     QStringLiteral("Укажите неотрицательный целый пробег."));
                return;
            }
            distance = value;
        }

        try {
            gm::OrderService(m_db).createOrder(clients->currentData().toLongLong(),
                cars->currentData().toLongLong(), complaint->toPlainText(), distance);
            dialog.accept();
        } catch (const std::invalid_argument&) {
            QMessageBox::warning(&dialog, dialog.windowTitle(),
                QStringLiteral("Выберите автомобиль, который принадлежит клиенту."));
        } catch (const gm::DbError& error) {
            QMessageBox::warning(&dialog, dialog.windowTitle(), error.message());
        }
    });
    if (dialog.exec() == QDialog::Accepted)
        reload();
}
