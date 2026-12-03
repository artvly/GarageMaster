#include "ReportsView.h"
#include "CsvExporter.h"

#include "data/ClientRepository.h"
#include "data/DbError.h"
#include "data/OrderRepository.h"
#include "data/ReportRepository.h"

#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <limits>

namespace {

QString dateText(const QDateTime& value)
{
    return value.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm"));
}

QString amountText(gm::money::Kopecks value)
{
    auto text = gm::money::format(value, false);
    return text.remove(QChar(0x00A0));
}

void showError(QWidget* parent, const gm::DbError& error)
{
    QMessageBox::warning(parent, QStringLiteral("Отчёты и CSV"), error.message());
}

} // namespace

ReportsView::ReportsView(QSqlDatabase db, QWidget* parent)
    : QWidget(parent), m_db(db)
{
    auto* layout = new QVBoxLayout(this);
    auto* controls = new QHBoxLayout;
    const auto today = QDate::currentDate();
    m_type = new QComboBox(this);
    m_type->addItems({QStringLiteral("Выручка за период"), QStringLiteral("Выполненные работы")});
    m_from = new QDateEdit(QDate(today.year(), today.month(), 1), this);
    m_through = new QDateEdit(today, this);
    for (auto* date : {m_from, m_through}) {
        date->setCalendarPopup(true);
        date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    }
    controls->addWidget(m_type);
    controls->addWidget(new QLabel(QStringLiteral("С"), this));
    controls->addWidget(m_from);
    controls->addWidget(new QLabel(QStringLiteral("По"), this));
    controls->addWidget(m_through);
    auto* show = new QPushButton(QStringLiteral("Сформировать"), this);
    show->setProperty("appearance", QStringLiteral("primary"));
    controls->addWidget(show);
    controls->addStretch();
    layout->addLayout(controls);

    m_table = new QTableWidget(this);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(m_table);
    m_summary = new QLabel(this);
    layout->addWidget(m_summary);

    auto* actions = new QHBoxLayout;
    auto* report = new QPushButton(QStringLiteral("Отчёт в CSV"), this);
    auto* clients = new QPushButton(QStringLiteral("Клиенты в CSV"), this);
    auto* orders = new QPushButton(QStringLiteral("Заказ-наряды в CSV"), this);

    actions->addWidget(report);
    actions->addWidget(clients);
    actions->addWidget(orders);
    actions->addStretch();
    layout->addLayout(actions);
    
    connect(show, &QPushButton::clicked, this, &ReportsView::showReport);
    connect(report, &QPushButton::clicked, this, &ReportsView::exportReport);
    connect(clients, &QPushButton::clicked, this, &ReportsView::exportClients);
    connect(orders, &QPushButton::clicked, this, &ReportsView::exportOrders);
    const auto clear = [this] {
        m_table->setRowCount(0);
        m_table->setColumnCount(0);
        m_summary->clear();
    };
    connect(m_type, &QComboBox::currentIndexChanged, this, clear);
    connect(m_from, &QDateEdit::dateChanged, this, clear);
    connect(m_through, &QDateEdit::dateChanged, this, clear);
}

ReportsView::Report ReportsView::loadReport() const
{
    Report report;
    const gm::ReportRepository repo(m_db);
    const auto from = m_from->date();
    const auto through = m_through->date();

    report.headers = {QStringLiteral("Заказ")};
    
    if (m_type->currentIndex() == 0) {
        report.headers.append({QStringLiteral("Дата выдачи"), QStringLiteral("Сумма, ₽")});
        gm::money::Kopecks total = 0;
        for (const auto& row : repo.revenue(from, through)) {
            if (row.total > std::numeric_limits<gm::money::Kopecks>::max() - total)
                throw gm::DbError(QStringLiteral("Сумма за период слишком велика. Уменьшите период."));
            total += row.total;
            report.rows.append({QString::number(row.orderId), dateText(row.issuedAt), amountText(row.total)});
        }
        report.summary = QStringLiteral("Выручка за период %1").arg(gm::money::format(total));
    } else {
        report.headers.append({QStringLiteral("Дата выполнения"), QStringLiteral("Работа"),
                               QStringLiteral("Количество"), QStringLiteral("Сумма, ₽")});
        for (const auto& row : repo.completedWork(from, through))
            report.rows.append({QString::number(row.orderId), dateText(row.completedAt), row.name,
                                QString::number(row.quantity), amountText(row.total)});
        report.summary = QStringLiteral("Строк работ: %1").arg(report.rows.size());
    }
    return report;
}

void ReportsView::showReport()
{
    try {
        const auto report = loadReport();
        m_table->setColumnCount(report.headers.size());
        m_table->setHorizontalHeaderLabels(report.headers);
        m_table->setRowCount(report.rows.size());
        for (int row = 0; row < m_table->rowCount(); ++row)
            for (int col = 0; col < m_table->columnCount(); ++col)
                m_table->setItem(row, col, new QTableWidgetItem(report.rows.at(row).at(col)));
        m_summary->setText(report.summary);
    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}

void ReportsView::exportReport()
{
    try {
        const auto report = loadReport();
        const auto filename = m_type->currentIndex() == 0 ? QStringLiteral("revenue.csv")
                                                         : QStringLiteral("completed-work.csv");
        documents::exportCsv(this, filename, report.headers, report.rows);
    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}

void ReportsView::exportClients()
{
    try {
        QList<QStringList> rows;
        for (const auto& client : gm::ClientRepository(m_db).search(QString(), -1))
            rows.append({QString::number(client.id), client.fullName, client.phone, client.email, client.note});
        
            documents::exportCsv(this, QStringLiteral("clients.csv"), {QStringLiteral("Номер"), QStringLiteral("ФИО"),
            QStringLiteral("Телефон"), QStringLiteral("Email"), QStringLiteral("Примечание")}, rows);

    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}

void ReportsView::exportOrders()
{
    try {
        QList<QStringList> rows;

        
        for (const auto& entry : gm::OrderRepository(m_db).list()) {
            const auto& order = entry.order;
            rows.append({QString::number(order.id), dateText(order.createdAt), entry.clientName, entry.carPlate,
                entry.carBrand, entry.carModel, gm::order_status::displayName(order.status),
                order.mileage ? QString::number(*order.mileage) : QString(), order.complaint,
                dateText(order.closedAt)});
        }

        documents::exportCsv(this, QStringLiteral("orders.csv"), {QStringLiteral("Номер"),
            QStringLiteral("Дата создания"), QStringLiteral("Клиент"), QStringLiteral("Госномер"),
            QStringLiteral("Марка"), QStringLiteral("Модель"), QStringLiteral("Статус"),
            QStringLiteral("Пробег"), QStringLiteral("Обращение"), QStringLiteral("Дата закрытия")}, rows);

    } catch (const gm::DbError& error) {
        showError(this, error);
    }
}
