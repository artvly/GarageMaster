#include "MainWindow.h"
#include "ClientsView.h"
#include "OrdersView.h"
#include "CatalogView.h"
#include "UsersView.h"
#include "documents/ReportsView.h"

#include "data/BackupService.h"
#include "data/Database.h"

#include <QApplication>
#include <QFileDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>

MainWindow::MainWindow(gm::Database& db, gm::User user, QString backupDir, QWidget* parent)
    : QMainWindow(parent), m_db(db), m_user(std::move(user)), m_backupDir(std::move(backupDir))
{
    setWindowTitle(QApplication::applicationDisplayName());
    resize(1200, 760);
    buildMenu();
    buildTabs();
    statusBar()->showMessage(QStringLiteral("%1 · %2").arg(m_user.fullName,
        m_user.role == gm::Role::Admin ? QStringLiteral("Администратор") : QStringLiteral("Менеджер")));
}

void MainWindow::buildMenu()
{
    QMenu* file = menuBar()->addMenu(QStringLiteral("&Файл"));
    if (m_user.role == gm::Role::Admin) {
        file->addAction(QStringLiteral("Создать резервную копию…"), this, &MainWindow::makeBackup);
        file->addAction(QStringLiteral("Папка автоматических копий…"),
                        this, &MainWindow::chooseBackupDirectory);
        file->addSeparator();
    }
    QAction* quit = file->addAction(QStringLiteral("Выход"), this, &QWidget::close);
    quit->setShortcut(QKeySequence::Quit);

    QMenu* help = menuBar()->addMenu(QStringLiteral("&Справка"));
    help->addAction(QStringLiteral("О программе"), this, &MainWindow::showAbout);
}

void MainWindow::buildTabs()
{
    auto* tabs = new QTabWidget(this);

    tabs->addTab(new OrdersView(m_db.connection(), tabs), QStringLiteral("Заказ-наряды"));
    tabs->addTab(new ClientsView(m_db.connection(), tabs), QStringLiteral("Клиенты и автомобили"));
    auto* catalog = new CatalogView(m_db.connection(), false, tabs);
    auto* stock = new CatalogView(m_db.connection(), true, tabs);

    tabs->addTab(catalog, QStringLiteral("Каталог услуг"));
    tabs->addTab(stock, QStringLiteral("Склад"));
    
    connect(tabs, &QTabWidget::currentChanged, stock, [tabs, stock](int index) {
        if (tabs->widget(index) == stock)
            stock->reload();
    });
    if (m_user.role == gm::Role::Admin) {
        tabs->addTab(new ReportsView(m_db.connection(), tabs), QStringLiteral("Отчёты"));
        tabs->addTab(new UsersView(m_db.connection(), m_user.id, tabs), QStringLiteral("Пользователи"));
    }
    setCentralWidget(tabs);
}

void MainWindow::chooseBackupDirectory()
{
    const auto directory = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Папка автоматических резервных копий"), m_backupDir);
    if (directory.isEmpty())
        return;
    QSettings settings;
    settings.setValue(QStringLiteral("backup/directory"), directory);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("Не удалось сохранить папку копий."));
        return;
    }
    m_backupDir = directory;
    statusBar()->showMessage(QStringLiteral("Папка автоматических копий: %1").arg(directory), 8000);
}

void MainWindow::makeBackup()
{
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Папка для резервной копии"),
                                                          m_backupDir);
    if (dir.isEmpty())
        return;

    gm::BackupService backup(m_db.connection());
    const QString path = backup.createBackup(dir);
    if (path.isEmpty())
        QMessageBox::warning(this, windowTitle(),
                             QStringLiteral("Не удалось создать копию:\n%1").arg(backup.lastError()));
    else
        statusBar()->showMessage(QStringLiteral("Резервная копия сохранена: %1").arg(path), 8000);
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, QStringLiteral("О программе"),
                       QStringLiteral("<b>Гараж Мастер</b> %1<br>"
                                      "Учёт заказ-нарядов, клиентов и запчастей для СТО.<br><br>"
                                      "Курсовая работа, МГТУ им. Н.Э. Баумана, ИУ6.<br>"
                                      "Лицензия MIT.")
                           .arg(QApplication::applicationVersion()));
}
