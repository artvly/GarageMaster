#include "UsersView.h"

#include "data/DbError.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

void showError(QWidget* parent, const QString& message)
{
    QMessageBox::warning(parent, QStringLiteral("Пользователи"), message);
}

} // namespace

UsersView::UsersView(QSqlDatabase db, gm::Id administratorId, QWidget* parent)
    : QWidget(parent), m_users(db), m_administratorId(administratorId), m_table(new QTableWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    auto* actions = new QHBoxLayout;
    auto* add = new QPushButton(QStringLiteral("Добавить пользователя"), this);
    add->setProperty("appearance", QStringLiteral("primary"));
    auto* change = new QPushButton(QStringLiteral("Изменить"), this);
    auto* remove = new QPushButton(QStringLiteral("Удалить"), this);
    remove->setProperty("appearance", QStringLiteral("danger"));

    actions->addWidget(add);
    actions->addWidget(change);
    actions->addWidget(remove);
    actions->addStretch();
    layout->addLayout(actions);
    layout->addWidget(m_table);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Логин"), QStringLiteral("Имя"),
        QStringLiteral("Роль"), QStringLiteral("Состояние")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);

    change->setEnabled(false);
    remove->setEnabled(false);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this, change, remove] {
        const auto user = selectedUser();
        change->setEnabled(user.id != 0);
        remove->setEnabled(user.id != 0 && user.id != m_administratorId);
    });
    connect(add, &QPushButton::clicked, this, [this] { edit({}); });
    connect(change, &QPushButton::clicked, this, [this] {
        const auto user = selectedUser();
        if (user.id)
            edit(user);
    });
    connect(remove, &QPushButton::clicked, this, &UsersView::removeSelected);
    reload();
}

gm::User UsersView::selectedUser() const
{
    const auto selected = m_table->selectionModel()->selectedRows();
    return selected.isEmpty() ? gm::User{} : m_rows.value(selected.first().row());
}

void UsersView::reload()
{
    try {
        const auto rows = m_users.list();
        m_table->clearSelection();
        m_rows = rows;
        m_table->setRowCount(m_rows.size());
        for (int row = 0; row < m_table->rowCount(); ++row) {
            const auto& user = m_rows.at(row);
            const QStringList values{user.login, user.fullName,
                user.role == gm::Role::Admin ? QStringLiteral("Администратор") : QStringLiteral("Менеджер"),
                user.isActive ? QStringLiteral("Активен") : QStringLiteral("Отключён")};
            for (int column = 0; column < values.size(); ++column)
                m_table->setItem(row, column, new QTableWidgetItem(values.at(column)));
        }
    } catch (const gm::DbError& error) {
        showError(this, error.message());
    }
}

void UsersView::edit(const gm::User& user)
{
    QDialog dialog(this);
    dialog.setWindowTitle(user.id ? QStringLiteral("Изменить пользователя") : QStringLiteral("Новый пользователь"));

    auto* layout = new QFormLayout(&dialog);
    auto* login = new QLineEdit(user.login, &dialog);
    auto* name = new QLineEdit(user.fullName, &dialog);
    auto* role = new QComboBox(&dialog);

    role->addItems({QStringLiteral("Менеджер"), QStringLiteral("Администратор")});
    role->setCurrentIndex(user.role == gm::Role::Admin ? 1 : 0);
    auto* active = new QCheckBox(QStringLiteral("Может входить"), &dialog);
    active->setChecked(user.isActive);
    auto* password = new QLineEdit(&dialog);
    password->setEchoMode(QLineEdit::Password);

    if (user.id)
        password->setPlaceholderText(QStringLiteral("Заполните для сброса пароля"));
    if (user.id == m_administratorId) {
        role->setEnabled(false);
        active->setEnabled(false);
        password->setEnabled(false);
    }
    
    layout->addRow(QStringLiteral("Логин"), login);
    layout->addRow(QStringLiteral("Имя"), name);
    layout->addRow(QStringLiteral("Роль"), role);
    layout->addRow(active);
    layout->addRow(QStringLiteral("Временный пароль"), password);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);

    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        gm::User edited{user.id, login->text(), name->text(),
            role->currentIndex() == 1 ? gm::Role::Admin : gm::Role::Manager, active->isChecked()};
        try {
            if (!m_users.save(m_administratorId, edited, password->text())) {
                showError(&dialog, QStringLiteral("Проверьте логин, имя, временный пароль и права доступа."));
                return;
            }
            dialog.accept();
        } catch (const gm::DbError& error) {
            showError(&dialog, error.message());
        }
    });
    
    if (dialog.exec() == QDialog::Accepted)
        reload();
}

void UsersView::removeSelected()
{
    const auto user = selectedUser();
    if (!user.id || user.id == m_administratorId ||
        QMessageBox::question(this, QStringLiteral("Удаление пользователя"),
            QStringLiteral("Удалить учётную запись «%1»?").arg(user.login),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    try {
        if (!m_users.remove(m_administratorId, user.id))
            showError(this, QStringLiteral("Учётная запись уже удалена или доступ к операции закрыт."));
        reload();
    } catch (const gm::DbError& error) {
        showError(this, error.message());
    }
}
