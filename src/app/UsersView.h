#pragma once

#include "data/UserRepository.h"

#include <QWidget>

class QTableWidget;

class UsersView : public QWidget
{
public:
    UsersView(QSqlDatabase db, gm::Id administratorId, QWidget* parent = nullptr);

private:
    void reload();
    void edit(const gm::User& user);
    void removeSelected();
    gm::User selectedUser() const;

    gm::UserRepository m_users;
    gm::Id m_administratorId;
    QTableWidget* m_table;
    QList<gm::User> m_rows;
};
