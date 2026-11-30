#include "OrderPrint.h"

#include "data/CarRepository.h"
#include "data/CatalogRepository.h"
#include "data/ClientRepository.h"
#include "data/DbError.h"
#include "data/OrderRepository.h"

#include <QFile>
#include <QInputDialog>
#include <QMessageBox>
#include <QPageSize>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QTextDocument>

#include <limits>

namespace documents {

void previewOrder(QWidget* parent, QSqlDatabase db, gm::Id orderId)
{
    try {
        const auto order = gm::OrderRepository(db).findById(orderId);
        if (!order)
            throw gm::DbError(QStringLiteral("Заказ больше недоступен."));
        const auto client = gm::ClientRepository(db).findById(order->clientId);
        const auto car = gm::CarRepository(db).findById(order->carId);
        if (!client || !car)
            throw gm::DbError(QStringLiteral("Не найдены данные клиента или автомобиля."));

        const auto workOrderTitle = QStringLiteral("Заказ-наряд");
        const auto actTitle = QStringLiteral("Акт выполненных работ");
        QStringList forms{workOrderTitle};
        if (order->status == gm::OrderStatus::Ready || order->status == gm::OrderStatus::Issued)
            forms.append(actTitle);
        bool confirmed = false;
        const auto title = QInputDialog::getItem(parent, QStringLiteral("Печать"), QStringLiteral("Документ"),
                                                  forms, 0, false, &confirmed);
        if (!confirmed)
            return;

        const gm::CatalogRepository catalog(db);
        gm::money::Kopecks total = 0;
        QString rows;
        const auto append = [&](const auto& line, const QString& type) {
            const auto max = std::numeric_limits<gm::money::Kopecks>::max();
            if (line.quantity <= 0 || line.price < 0 || line.price > (max - total) / line.quantity)
                throw gm::DbError(QStringLiteral("Сумма заказа превышает допустимое значение."));
            total += line.total();
            rows += QStringLiteral("<tr><td>%1</td><td>%2</td><td align='right'>%3</td>"
                                   "<td align='right'>%4</td><td align='right'>%5</td></tr>")
                        .arg(type, line.name.toHtmlEscaped(), QString::number(line.quantity),
                             gm::money::format(line.price, false), gm::money::format(line.total(), false));
        };
        for (const auto& line : catalog.orderServices(orderId))
            append(line, QStringLiteral("Работа"));
        for (const auto& line : catalog.orderParts(orderId))
            append(line, QStringLiteral("Запчасть"));
        if (rows.isEmpty())
            rows = QStringLiteral("<tr><td colspan='5'>Состав заказа пуст</td></tr>");

        QFile source(QStringLiteral(":/documents/templates/order.html"));
        if (!source.open(QIODevice::ReadOnly))
            throw gm::DbError(QStringLiteral("Не удалось открыть шаблон печати."));
        const auto vehicle = QStringLiteral("%1 %2 %3").arg(car->plate, car->brand, car->model).simplified();
        const auto complaint = order->complaint.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
        const auto date = (title == actTitle && order->closedAt.isValid())
            ? order->closedAt.toLocalTime().date() : order->createdAt.toLocalTime().date();
        const auto contact = (client->fullName + QLatin1Char(' ') + client->phone).trimmed();
        const auto vehicleDetails = car->vin.isEmpty()
            ? vehicle : QStringLiteral("%1, VIN %2").arg(vehicle, car->vin);
        const auto details = order->mileage
            ? QStringLiteral("%1, пробег %2 км").arg(vehicleDetails).arg(*order->mileage) : vehicleDetails;

        QTextDocument document;
        document.setHtml(QString::fromUtf8(source.readAll()).arg(title, QString::number(orderId),
            date.toString(QStringLiteral("dd.MM.yyyy")), gm::order_status::displayName(order->status),
            contact.toHtmlEscaped(), details.toHtmlEscaped(), complaint, rows, gm::money::format(total)));
        QPrinter printer(QPrinter::HighResolution);
        printer.setPageSize(QPageSize(QPageSize::A4));
        printer.setDocName(QStringLiteral("%1 №%2").arg(title).arg(orderId));
        QPrintPreviewDialog preview(&printer, parent);
        preview.setWindowTitle(printer.docName());
        QObject::connect(&preview, &QPrintPreviewDialog::paintRequested, &preview,
                         [&document](QPrinter* target) { document.print(target); });
        preview.exec();
    } catch (const gm::DbError& error) {
        QMessageBox::warning(parent, QStringLiteral("Печать"), error.message());
    }
}

} // namespace documents
