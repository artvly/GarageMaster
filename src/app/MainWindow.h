#pragma once

#include "domain/Entities.h"

#include <QMainWindow>

namespace gm { class Database; }

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(gm::Database& db, gm::User user, QString backupDir, QWidget* parent = nullptr);
    QString backupDirectory() const { return m_backupDir; }

private slots:
    void makeBackup();
    void chooseBackupDirectory();
    void showAbout();

private:
    void buildMenu();
    void buildTabs();

    gm::Database& m_db;
    gm::User m_user;
    QString m_backupDir;
};
