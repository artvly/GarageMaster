#include "CatalogView.h"

#include "data/DbError.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVariant>
#include <QVBoxLayout>

#include <limits>

namespace {

gm::Id selectedId(QTableWidget* table)
{
    const auto* item = table->item(table->currentRow(), 0);
    return item && item->isSelected() ? item->data(Qt::UserRole).toLongLong() : 0;
}

void appendRow(QTableWidget* table, gm::Id id, gm::money::Kopecks price, const QStringList& values)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int column = 0; column < values.size(); ++column)
        table->setItem(row, column, new QTableWidgetItem(values.at(column)));
    table->item(row, 0)->setData(Qt::UserRole, id);
    table->item(row, 0)->setData(Qt::UserRole + 1, price);
}

void showError(QWidget* parent, const gm::DbError& error)
{
    QMessageBox::warning(parent, QStringLiteral("Ошибка сохранения данных"), error.message());
}

} // namespace

CatalogView::CatalogView(QSqlDatabase db, bool stock, QWidget* parent)
    : QWidget(parent), m_catalog(db), m_stock(stock), m_table(new QTableWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    auto* buttons = new QHBoxLayout;
    auto* add = new QPushButton(QStringLiteral("Добавить"), this);
    add->setProperty("appearance", QStringLiteral("primary"));
    auto* change = new QPushButton(QStringLiteral("Изменить"), this);
    auto* action = new QPushButton(stock ? QStringLiteral("Приход") : QStringLiteral("Удалить"), this);
    if (!stock)
        action->setProperty("appearance", QStringLiteral("danger"));
    buttons->addWidget(add);
    buttons->addWidget(change);
    buttons->addWidget(action);
    buttons->addStretch();
    layout->addLayout(buttons);
    layout->addWidget(m_table);
    m_table->setColumnCount(stock ? 4 : 2);
    m_table->setHorizontalHeaderLabels(stock
        ? QStringList{QStringLiteral("Название"), QStringLiteral("Артикул"),
                      QStringLiteral("Цена"), QStringLiteral("Остаток")}
        : QStringList{QStringLiteral("Название"), QStringLiteral("Цена")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);

    change->setEnabled(false);
    action->setEnabled(false);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this, change, action] {
        const bool selected = selectedId(m_table) != 0;
        change->setEnabled(selected);
        action->setEnabled(selected);
    });
    connect(add, &QPushButton::clicked, this, [this] { edit(false); });
    connect(change, &QPushButton::clicked, this, [this] { edit(true); });
    connect(action, &QPushButton::clicked, this,
            stock ? &CatalogView::receivePart : &CatalogView::removeService);
    reload();
}

void CatalogView::reload()
{
    try {
        m_table->setRowCount(0);
        if (m_stock) {
            for (const auto& part : m_catalog.parts())
                appendRow(m_table, part.id, part.price, {part.name, part.article,
                    gm::money::format(part.price), QString::number(part.quantity)});
        } else {
            for (const auto& service : m_catalog.services())
                appendRow(m_table, service.id, service.price, {service.name, gm::money::format(service.price)});
        }
    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}

void CatalogView::edit(bool existing)
{
    const auto id = existing ? selectedId(m_table) : 0;
    if (existing && !id)
        return;

    QDialog dialog(this);
    dialog.setWindowTitle(m_stock ? QStringLiteral("Запчасть") : QStringLiteral("Услуга"));
    auto* form = new QFormLayout(&dialog);
    auto* name = new QLineEdit(&dialog);
    auto* price = new QLineEdit(&dialog);
    auto* article = m_stock ? new QLineEdit(&dialog) : nullptr;
    form->addRow(QStringLiteral("Название"), name);
    if (article)
        form->addRow(QStringLiteral("Артикул"), article);
    form->addRow(QStringLiteral("Цена, ₽"), price);
    if (existing) {
        const int row = m_table->currentRow();
        const auto* item = m_table->item(row, 0);
        name->setText(item->text());
        price->setText(gm::money::format(item->data(Qt::UserRole + 1).toLongLong(), false));
        if (article)
            article->setText(m_table->item(row, 1)->text());
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const auto amount = gm::money::parse(price->text());
        const auto title = name->text().trimmed();
        if (title.isEmpty() || !amount) {
            QMessageBox::warning(&dialog, dialog.windowTitle(),
                QStringLiteral("Введите название и неотрицательную цену с точностью до копеек."));
            return;
        }
        try {
            if (article) {
                gm::Part part;
                part.id = id;
                part.name = title;
                part.article = article->text();
                part.price = *amount;
                m_catalog.savePart(part);
            } else {
                m_catalog.saveService({id, title, *amount});
            }
            dialog.accept();
        } catch (const gm::DbError& error) {
            showError(&dialog, error);
        }
    });
    if (dialog.exec() == QDialog::Accepted)
        reload();
}

void CatalogView::removeService()
{
    const auto id = selectedId(m_table);
    if (!id || QMessageBox::question(this, QStringLiteral("Удаление услуги"),
            QStringLiteral("Удалить выбранную услугу из каталога?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    try {
        m_catalog.removeService(id);
        reload();
    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}

void CatalogView::receivePart()
{
    const auto id = selectedId(m_table);
    if (!id)
        return;
    bool accepted = false;
    const int quantity = QInputDialog::getInt(this, QStringLiteral("Приход запчастей"),
        QStringLiteral("Количество"), 1, 1, std::numeric_limits<int>::max(), 1, &accepted);
    if (!accepted)
        return;
    try {
        m_catalog.receivePart(id, quantity);
        reload();
    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}
