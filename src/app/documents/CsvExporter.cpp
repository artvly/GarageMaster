#include "CsvExporter.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QSaveFile>

namespace documents {

void exportCsv(QWidget* parent, const QString& filename, const QStringList& headers,
               const QList<QStringList>& rows)
{
    auto path = QFileDialog::getSaveFileName(parent, QStringLiteral("Экспорт CSV"), filename,
                                            QStringLiteral("Таблица CSV (*.csv)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive))
        path += QStringLiteral(".csv");

    QSaveFile file(path);
    const auto writeRow = [&](const QStringList& fields) {
        QStringList escaped;
        for (auto field : fields) {
            const auto trimmed = field.trimmed();
            if (!trimmed.isEmpty() && QStringLiteral("=+-@").contains(trimmed.front()))
                field.prepend(QLatin1Char('\''));
            field.replace(QStringLiteral("\""), QStringLiteral("\"\""));
            escaped.append(QLatin1Char('"') + field + QLatin1Char('"'));
        }
        const auto bytes = (escaped.join(QLatin1Char(';')) + QStringLiteral("\r\n")).toUtf8();
        return file.write(bytes) == bytes.size();
    };

    bool ok = file.open(QIODevice::WriteOnly) && file.write("\xEF\xBB\xBF", 3) == 3 && writeRow(headers);
    for (const auto& row : rows) {
        if (!ok)
            break;
        ok = writeRow(row);
    }
    if (!ok || !file.commit())
        QMessageBox::warning(parent, QStringLiteral("Экспорт CSV"), file.errorString());
}

} // namespace documents
