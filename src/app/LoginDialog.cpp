#include "LoginDialog.h"

#include "data/DbError.h"
#include "data/UserRepository.h"
#include "security/PasswordUpdate.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

namespace {

bool changeRequiredPassword(QSqlDatabase db, const gm::User& user, const QString& current, QWidget* parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("Смена временного пароля"));
    auto* layout = new QFormLayout(&dialog);
    layout->addRow(new QLabel(QStringLiteral("Задайте новый пароль для входа."), &dialog));
    auto* password = new QLineEdit(&dialog);
    auto* repeated = new QLineEdit(&dialog);

    password->setEchoMode(QLineEdit::Password);
    repeated->setEchoMode(QLineEdit::Password);
    layout->addRow(QStringLiteral("Новый пароль"), password);
    layout->addRow(QStringLiteral("Повторите пароль"), repeated);
    
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);

    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const auto next = password->text();
        if (next.trimmed().isEmpty() || next == current || next != repeated->text()) {
            QMessageBox::warning(&dialog, dialog.windowTitle(),
                QStringLiteral("Введите новый непустой пароль и повторите его. Он должен отличаться от временного."));
            return;
        }
        try {
            if (gm::security::updatePassword(db, user.id, current, next)) {
                dialog.accept();
                return;
            }
            QMessageBox::warning(&dialog, dialog.windowTitle(),
                QStringLiteral("Не удалось сменить пароль. Выполните вход заново."));
            dialog.reject();
        }
        catch (const gm::DbError& error) {
            QMessageBox::warning(&dialog, dialog.windowTitle(), error.message());
        }
    });
    return dialog.exec() == QDialog::Accepted;
}

} // namespace

std::optional<gm::User> auth::signIn(QSqlDatabase db)
{
    QDialog dialog;
    dialog.setWindowTitle(QStringLiteral("Вход в Гараж Мастер"));
    dialog.setMinimumWidth(420);
    auto* layout = new QFormLayout(&dialog);
    layout->setContentsMargins(26, 22, 26, 22);
    layout->setSpacing(12);
    auto* heading = new QLabel(QStringLiteral("Вход в Гараж Мастер"), &dialog);
    heading->setObjectName(QStringLiteral("signInTitle"));
    layout->addRow(heading);
    auto* login = new QLineEdit(&dialog);
    auto* password = new QLineEdit(&dialog);
    password->setEchoMode(QLineEdit::Password);
    layout->addRow(QStringLiteral("Логин"), login);
    layout->addRow(QStringLiteral("Пароль"), password);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Войти"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    layout->addRow(buttons);

    std::optional<gm::User> session;
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            auto user = gm::UserRepository(db).authenticate(login->text(), password->text());
            if (!user) {
                QMessageBox::warning(&dialog, dialog.windowTitle(), QStringLiteral("Не удалось войти с указанными данными."));
                password->clear();
                password->setFocus();
                return;
            }
            if (user->mustChangePassword && !changeRequiredPassword(db, *user, password->text(), &dialog)) {
                password->clear();
                return;
            }
            user->mustChangePassword = false;
            session = *user;
            dialog.accept();
        } catch (const gm::DbError& error) {
            QMessageBox::warning(&dialog, dialog.windowTitle(), error.message());
        }
    });
    dialog.exec();
    return session;
}
