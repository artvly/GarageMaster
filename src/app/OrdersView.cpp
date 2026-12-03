#include "OrdersView.h"
#include "documents/OrderPrint.h"

#include "data/ClientRepository.h"
#include "data/CatalogRepository.h"
#include "data/DbError.h"
#include "services/OrderService.h"

#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLocale>
#include <algorithm>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QIntValidator>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVariant>
#include <QVBoxLayout>

#include <limits>
#include <stdexcept>

namespace {

class OrderStatusDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem cell(option);
        initStyleOption(&cell, index);
        const auto text = cell.text;
        cell.text.clear();
        const auto* style = cell.widget ? cell.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &cell, painter, cell.widget);

        const auto status = static_cast<gm::OrderStatus>(
            index.siblingAtColumn(0).data(Qt::UserRole + 1).toInt());
        QColor background;
        QColor foreground;
        switch (status) {
        case gm::OrderStatus::Accepted:   background = 0xe2edfc; foreground = 0x214c82; break;
        case gm::OrderStatus::InProgress: background = 0xffefcf; foreground = 0x754a05; break;
        case gm::OrderStatus::Ready:      background = 0xd8f2e7; foreground = 0x0b5b43; break;
        case gm::OrderStatus::Issued:     background = 0xe7edf3; foreground = 0x354e67; break;
        case gm::OrderStatus::Cancelled:  background = 0xf8e4e6; foreground = 0x8c3541; break;
        }

        auto font = cell.font;
        font.setWeight(QFont::DemiBold);
        const QFontMetrics metrics(font);
        const int width = qMin(metrics.horizontalAdvance(text) + 22, cell.rect.width() - 18);
        if (width <= 22)
            return;
        const int height = qMin(metrics.height() + 8, cell.rect.height() - 4);
        const QRect badge(cell.rect.x() + 9, cell.rect.y() + (cell.rect.height() - height) / 2,
                          width, height);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(background);
        painter->drawRoundedRect(badge, height / 2.0, height / 2.0);
        painter->setFont(font);
        painter->setPen(foreground);
        painter->drawText(badge, Qt::AlignCenter, metrics.elidedText(text, Qt::ElideRight, width - 18));
        painter->restore();
    }
};

QString carLabel(const QString& plate, const QString& brand, const QString& model)
{
    return QStringLiteral("%1 %2 %3").arg(plate, brand, model).simplified();
}

} // namespace

OrdersView::OrdersView(QSqlDatabase db, QWidget* parent)
    : QWidget(parent), m_db(db), m_table(new QTableWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);
    auto* add = new QPushButton(QStringLiteral("Новый заказ"), this);
    add->setProperty("appearance", QStringLiteral("primary"));
    auto* filters = new QHBoxLayout;
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(QStringLiteral("Поиск по номеру, клиенту, автомобилю или обращению"));
    m_status = new QComboBox(this);

    m_status->addItem(QStringLiteral("Все статусы"));

    for (auto status : {gm::OrderStatus::Accepted, gm::OrderStatus::InProgress,
                        gm::OrderStatus::Ready, gm::OrderStatus::Issued, gm::OrderStatus::Cancelled})
        m_status->addItem(gm::order_status::displayName(status), static_cast<int>(status));
        m_filterDate = new QCheckBox(QStringLiteral("Дата создания"), this);
    
    m_date = new QDateEdit(QDate::currentDate(), this);
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    m_date->setEnabled(false);
    filters->addWidget(m_search, 1);
    filters->addWidget(m_status);
    filters->addWidget(m_filterDate);
    filters->addWidget(m_date);
    layout->addLayout(filters);

    auto* actions = new QHBoxLayout;
    auto* edit = new QPushButton(QStringLiteral("Изменить"), this);
    auto* remove = new QPushButton(QStringLiteral("Удалить"), this);
    remove->setProperty("appearance", QStringLiteral("danger"));
    auto* transition = new QPushButton(QStringLiteral("Сменить статус"), this);
    auto* composition = new QPushButton(QStringLiteral("Состав заказа"), this);
    auto* print = new QPushButton(QStringLiteral("Печать"), this);
    
    actions->addWidget(add);
    actions->addWidget(edit);
    actions->addWidget(remove);
    actions->addWidget(transition);
    actions->addWidget(composition);
    actions->addWidget(print);
    actions->addStretch();
    layout->addLayout(actions);
    layout->addWidget(m_table);

    m_table->setColumnCount(5);
    m_table->setItemDelegateForColumn(4, new OrderStatusDelegate(m_table));
    m_table->setHorizontalHeaderLabels({QStringLiteral("Номер"), QStringLiteral("Дата"),
        QStringLiteral("Клиент"), QStringLiteral("Автомобиль"), QStringLiteral("Статус")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);

    const auto updateActions = [this, edit, remove, transition, composition, print] {
        const auto* item = m_table->item(m_table->currentRow(), 0);
        const bool selected = selectedId() != 0;
        const auto status = selected
            ? static_cast<gm::OrderStatus>(item->data(Qt::UserRole + 1).toInt())
            : gm::OrderStatus::Cancelled;
        edit->setEnabled(selected && gm::order_status::isOpen(status));
        transition->setEnabled(selected && !gm::order_status::allowedTransitions(status).isEmpty());
        remove->setEnabled(selected && status != gm::OrderStatus::Issued);
        composition->setEnabled(selected);
        print->setEnabled(selected);
    };

    connect(m_table, &QTableWidget::itemSelectionChanged, this, updateActions);
    connect(add, &QPushButton::clicked, this, [this] { editOrder(0); });
    connect(edit, &QPushButton::clicked, this, [this] {
        if (const auto id = selectedId())
            editOrder(id);
    });
    connect(remove, &QPushButton::clicked, this, &OrdersView::deleteSelected);
    connect(transition, &QPushButton::clicked, this, &OrdersView::changeSelectedStatus);
    connect(composition, &QPushButton::clicked, this, &OrdersView::showComposition);
    connect(print, &QPushButton::clicked, this, [this] {
        if (const auto id = selectedId())
            documents::previewOrder(this, m_db, id);
    });
    connect(m_search, &QLineEdit::textChanged, this, &OrdersView::reload);
    connect(m_status, &QComboBox::currentIndexChanged, this, &OrdersView::reload);
    connect(m_date, &QDateEdit::dateChanged, this, &OrdersView::reload);
    connect(m_filterDate, &QCheckBox::toggled, m_date, &QDateEdit::setEnabled);
    connect(m_filterDate, &QCheckBox::toggled, this, &OrdersView::reload);
    updateActions();
    reload();
}

void OrdersView::reload()
{
    try {
        const auto orders = gm::OrderRepository(m_db).list();
        const auto needle = gm::ClientRepository::makeSearchName(m_search->text());
        const auto status = m_status->currentData();
        m_table->setRowCount(0);
        for (const auto& entry : orders) {
            const auto date = entry.order.createdAt.toLocalTime();
            if (status.isValid() && status.toInt() != static_cast<int>(entry.order.status))
                continue;
            if (m_filterDate->isChecked() && date.date() != m_date->date())
                continue;
            const auto number = QString::number(entry.order.id);
            const auto vehicle = carLabel(entry.carPlate, entry.carBrand, entry.carModel);
            const QStringList searchable{number, entry.clientName, vehicle, entry.order.complaint};
            if (std::none_of(searchable.cbegin(), searchable.cend(), [&](const QString& field) {
                return gm::ClientRepository::makeSearchName(field).contains(needle);
            }))
                continue;

            const int row = m_table->rowCount();
            m_table->insertRow(row);
            
            const QStringList cells{number, date.toString(QStringLiteral("dd.MM.yyyy HH:mm")),
                entry.clientName, vehicle, gm::order_status::displayName(entry.order.status)};
            for (int column = 0; column < cells.size(); ++column)
                m_table->setItem(row, column, new QTableWidgetItem(cells.at(column)));
            auto* item = m_table->item(row, 0);
            item->setData(Qt::UserRole, entry.order.id);
            item->setData(Qt::UserRole + 1, static_cast<int>(entry.order.status));
        }
    } catch (const gm::DbError& error) {
        QMessageBox::warning(this, QStringLiteral("Заказ-наряды"), error.message());
    }
}

void OrdersView::editOrder(qint64 id)
{
    std::optional<gm::Order> existing;
    if (id) {
        try {
            existing = gm::OrderRepository(m_db).findById(id);
        } catch (const gm::DbError& error) {
            QMessageBox::warning(this, QStringLiteral("Заказ-наряды"), error.message());
            return;
        }
        if (!existing || gm::order_status::isFinal(existing->status)) {
            reload();
            return;
        }
    }
    QDialog dialog(this);
    dialog.setWindowTitle(existing ? QStringLiteral("Изменить заказ №%1").arg(id) : QStringLiteral("Новый заказ"));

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
    if (existing) {
        clients->setCurrentIndex(clients->findData(existing->clientId));
        cars->setCurrentIndex(cars->findData(existing->carId));
        complaint->setPlainText(existing->complaint);
        if (existing->mileage)
            mileage->setText(mileage->validator()->locale().toString(*existing->mileage));
    }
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
            gm::OrderService service(m_db);
            const auto clientId = clients->currentData().toLongLong();
            const auto carId = cars->currentData().toLongLong();
            if (existing) {
                auto order = *existing;
                order.clientId = clientId;
                order.carId = carId;
                order.complaint = complaint->toPlainText();
                order.mileage = distance;
                if (!service.editOrder(order)) {
                    QMessageBox::warning(&dialog, dialog.windowTitle(),
                        QStringLiteral("Заказ изменился или больше недоступен. Откройте его заново."));
                    dialog.reject();
                    reload();
                    return;
                }
            } else {
                service.createOrder(clientId, carId, complaint->toPlainText(), distance);
            }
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

qint64 OrdersView::selectedId() const
{
    const auto* item = m_table->item(m_table->currentRow(), 0);
    return item && item->isSelected() ? item->data(Qt::UserRole).toLongLong() : 0;
}

void OrdersView::deleteSelected()
{
    const auto id = selectedId();
    if (!id || QMessageBox::question(this, QStringLiteral("Удаление заказа"),
        QStringLiteral("Удалить заказ №%1?").arg(id),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    try {
        if (!gm::OrderRepository(m_db).remove(id))
            QMessageBox::warning(this, QStringLiteral("Удаление заказа"),
                QStringLiteral("Удаление доступно для невыданных заказов без запчастей и движений склада."));
        reload();
    } catch (const gm::DbError& error) {
        QMessageBox::warning(this, QStringLiteral("Удаление заказа"), error.message());
    }
}

void OrdersView::changeSelectedStatus()
{
    const auto id = selectedId();
    if (!id)
        return;

    const auto from = static_cast<gm::OrderStatus>(
        m_table->item(m_table->currentRow(), 0)->data(Qt::UserRole + 1).toInt());
    const auto allowed = gm::order_status::allowedTransitions(from);
    
    if (allowed.isEmpty())
        return;
    
    QStringList choices;
    for (const auto target : allowed)
        choices.append(gm::order_status::displayName(target));
    bool accepted = false;
    const auto label = QInputDialog::getItem(this, QStringLiteral("Смена статуса"),
        QStringLiteral("Новый статус заказа №%1").arg(id), choices, 0, false, &accepted);
    const auto index = choices.indexOf(label);
    if (!accepted || index < 0)
        return;
    try {
        if (!gm::OrderService(m_db).changeStatus(id, from, allowed.at(index)))
            QMessageBox::warning(this, QStringLiteral("Смена статуса"),
                QStringLiteral("Заказ изменился. Выберите актуальный статус и повторите попытку."));
        reload();
    } catch (const gm::DbError& error) {
        QMessageBox::warning(this, QStringLiteral("Смена статуса"), error.message());
    }
}

void OrdersView::showComposition()
{
    const auto id = selectedId();
    if (!id)
        return;

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Состав заказа №%1").arg(id));
    dialog.resize(780, 420);
    
    auto* layout = new QVBoxLayout(&dialog);
    auto* actions = new QHBoxLayout;
    auto* addService = new QPushButton(QStringLiteral("Добавить работу"), &dialog);
    auto* addPart = new QPushButton(QStringLiteral("Добавить запчасть"), &dialog);
    auto* remove = new QPushButton(QStringLiteral("Удалить строку"), &dialog);

    actions->addWidget(addService);
    actions->addWidget(addPart);
    actions->addWidget(remove);
    actions->addStretch();
    layout->addLayout(actions);
    auto* lines = new QTableWidget(0, 5, &dialog);

    lines->setHorizontalHeaderLabels({QStringLiteral("Тип"), QStringLiteral("Название"),
        QStringLiteral("Количество"), QStringLiteral("Цена"), QStringLiteral("Сумма")});
    lines->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    lines->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    lines->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lines->setSelectionBehavior(QAbstractItemView::SelectRows);
    lines->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(lines);

    auto* total = new QLabel(&dialog);
    layout->addWidget(total, 0, Qt::AlignRight);
    auto* close = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(close, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(close);

    gm::CatalogRepository catalog(m_db);
    bool editable = false;

    const auto refresh = [&] {
        const auto order = gm::OrderRepository(m_db).findById(id);
        if (!order)
            throw gm::DbError(QStringLiteral("Заказ больше недоступен."));
        
            editable = gm::order_status::isOpen(order->status);
        addService->setEnabled(editable);
        addPart->setEnabled(editable);
        lines->setRowCount(0);
        remove->setEnabled(false);
        
        gm::money::Kopecks sum = 0;
        
        const auto append = [&](const auto& line, bool part) {

            const auto max = std::numeric_limits<gm::money::Kopecks>::max();
            if (line.quantity <= 0 || line.price < 0 || line.price > (max - sum) / line.quantity)
                throw gm::DbError(QStringLiteral("Сумма заказа превышает допустимое значение."));
            const auto amount = line.total();
            sum += amount;
            const QStringList cells{part ? QStringLiteral("Запчасть") : QStringLiteral("Работа"),
                line.name, QString::number(line.quantity), gm::money::format(line.price),
                gm::money::format(amount)};
            const int row = lines->rowCount();
            lines->insertRow(row);
            for (int column = 0; column < cells.size(); ++column)
                lines->setItem(row, column, new QTableWidgetItem(cells.at(column)));
            lines->item(row, 0)->setData(Qt::UserRole, line.id);
            lines->item(row, 0)->setData(Qt::UserRole + 1, part);
        };

        for (const auto& line : catalog.orderServices(id))
            append(line, false);
        for (const auto& line : catalog.orderParts(id))
            append(line, true);
        total->setText(QStringLiteral("Итого %1").arg(gm::money::format(sum)));
    };
    const auto report = [&](const gm::DbError& error) {
        QMessageBox::warning(&dialog, dialog.windowTitle(), error.message());
    };
    const auto addLine = [&](bool part) {
        try {
            QDialog picker(&dialog);
            picker.setWindowTitle(part ? QStringLiteral("Добавить запчасть") : QStringLiteral("Добавить работу"));
            auto* form = new QFormLayout(&picker);
            auto* choices = new QComboBox(&picker);

            if (part) {
                for (const auto& item : catalog.parts()) {
                    if (item.isActive && item.quantity > 0)
                        choices->addItem(QStringLiteral("%1 · %2 · %3 · остаток %4")
                            .arg(item.name, item.article, gm::money::format(item.price)).arg(item.quantity), item.id);
                }
            } else {
                for (const auto& item : catalog.services()) {
                    if (item.isActive)
                        choices->addItem(QStringLiteral("%1 · %2").arg(item.name, gm::money::format(item.price)), item.id);
                }
            }
            if (choices->count() == 0) {
                QMessageBox::information(&dialog, picker.windowTitle(), part
                    ? QStringLiteral("На складе нет доступных запчастей.")
                    : QStringLiteral("Сначала добавьте услугу в каталог."));
                return;
            }
            auto* quantity = new QSpinBox(&picker);
            quantity->setRange(1, std::numeric_limits<int>::max());
            form->addRow(QStringLiteral("Позиция"), choices);
            form->addRow(QStringLiteral("Количество"), quantity);
            auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &picker);
            form->addRow(buttons);
            connect(buttons, &QDialogButtonBox::accepted, &picker, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
            if (picker.exec() == QDialog::Accepted) {
                catalog.addOrderLine(id, choices->currentData().toLongLong(), quantity->value(), part);
                refresh();
            }
        } catch (const gm::DbError& error) {
            report(error);
        }
    };
    connect(addService, &QPushButton::clicked, &dialog, [&] { addLine(false); });
    connect(addPart, &QPushButton::clicked, &dialog, [&] { addLine(true); });
    connect(lines, &QTableWidget::itemSelectionChanged, &dialog, [&] {
        remove->setEnabled(editable && !lines->selectedItems().isEmpty());
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        const auto* item = lines->item(lines->currentRow(), 0);
        if (!item || !item->isSelected())
            return;
        try {
            catalog.removeOrderLine(id, item->data(Qt::UserRole).toLongLong(),
                                    item->data(Qt::UserRole + 1).toBool());
            refresh();
        } catch (const gm::DbError& error) {
            report(error);
        }
    });
    try {
        refresh();
        dialog.exec();
    } catch (const gm::DbError& error) {
        QMessageBox::warning(this, dialog.windowTitle(), error.message());
    }
}
