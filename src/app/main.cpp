#include "MainWindow.h"
#include "LoginDialog.h"

#include "data/BackupService.h"
#include "data/Bootstrap.h"
#include "data/ClientRepository.h"
#include "data/Database.h"
#include "data/DbError.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    QFile appearance(QStringLiteral(":/appearance/garage.qss"));
    if (appearance.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(appearance.readAll()));
    QApplication::setOrganizationName(QStringLiteral("GarageMaster"));
    QApplication::setApplicationName(QStringLiteral("GarageMaster"));
    QApplication::setApplicationDisplayName(QStringLiteral("Гараж Мастер"));
    QApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION_STRING));

    // %APPDATA%\GarageMaster\GarageMaster\ в Windows
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString dbPath = QDir(dataDir).filePath(QStringLiteral("garage.sqlite"));
    const QString backupDir = QSettings().value(QStringLiteral("backup/directory"),
        QDir(dataDir).filePath(QStringLiteral("backups"))).toString();

    gm::Database db;
    if (!db.open(dbPath)) {
        QMessageBox::critical(nullptr, QApplication::applicationDisplayName(),
                              QStringLiteral("Не удалось открыть базу данных:\n%1").arg(db.lastError()));
        return 1;
    }

    QString error;
    gm::bootstrap::ensureDefaultAdmin(db.connection(), &error);
    if (!error.isEmpty()) {
        QMessageBox::critical(nullptr, QApplication::applicationDisplayName(), error);
        return 1;
    }

    // Дозаполнение ключа поиска у клиентов, созданных до миграции 002.
    // Обычно ничего не делает. Исключение ловим здесь: цикл событий Qt ещё не запущен.
    try {
        gm::ClientRepository(db.connection()).rebuildSearchNames();
    } catch (const gm::DbError& e) {
        QMessageBox::critical(nullptr, QApplication::applicationDisplayName(), e.message());
        return 1;
    }

    const auto user = auth::signIn(db.connection());
    if (!user)
        return 0;

    MainWindow window(db, *user, backupDir);
    window.show();
    const int rc = QApplication::exec();

    // Автоматическое копирование выполняется после завершения рабочей сессии.
    gm::BackupService backup(db.connection());
    const auto directory = window.backupDirectory();
    if (backup.createBackup(directory, gm::BackupService::Kind::Automatic).isEmpty()) {
        QMessageBox::warning(nullptr, QApplication::applicationDisplayName(),
            QStringLiteral("Не удалось создать автоматическую копию в %1:\n%2")
                .arg(directory, backup.lastError()));
    } else {
        gm::BackupService::rotate(directory, 10, gm::BackupService::Kind::Automatic);
    }

    return rc;
}
