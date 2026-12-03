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
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(gm::Database& db, gm::User user, QString backupDir, QWidget* parent)
    : QMainWindow(parent), m_db(db), m_user(std::move(user)), m_backupDir(std::move(backupDir))
{
    setWindowTitle(QApplication::applicationDisplayName());
    resize(1200, 760);
    buildMenu();
    buildTabs();
    auto* bar = statusBar();
    auto* fade = new QGraphicsOpacityEffect(bar);
    fade->setOpacity(1);
    bar->setGraphicsEffect(fade);
    auto* animation = new QPropertyAnimation(fade, "opacity", bar);
    animation->setDuration(160);
    animation->setStartValue(0.45);
    animation->setEndValue(1.0);
    connect(bar, &QStatusBar::messageChanged, animation, [animation](const QString& message) {
        if (!message.isEmpty()) {
            animation->stop();
            animation->start();
        }
    });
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
    auto* content = new QWidget(this);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* header = new QFrame(content);
    header->setObjectName(QStringLiteral("workspaceHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(28, 17, 28, 17);
    auto* title = new QLabel(QApplication::applicationDisplayName(), header);
    title->setObjectName(QStringLiteral("workspaceTitle"));
    auto* account = new QLabel(header);
    account->setObjectName(QStringLiteral("workspaceAccount"));
    account->setTextFormat(Qt::PlainText);
    account->setText(QStringLiteral("%1 · %2").arg(m_user.fullName,
        m_user.role == gm::Role::Admin ? QStringLiteral("Администратор") : QStringLiteral("Менеджер")));
    headerLayout->addWidget(title);
    headerLayout->addStretch();
    headerLayout->addWidget(account);
    layout->addWidget(header);

    auto* workspace = new QWidget(content);
    auto* workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(22, 14, 22, 14);
    auto* tabs = new QTabWidget(workspace);
    tabs->setObjectName(QStringLiteral("workspaceTabs"));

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
    workspaceLayout->addWidget(tabs);
    layout->addWidget(workspace, 1);
    setCentralWidget(content);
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
