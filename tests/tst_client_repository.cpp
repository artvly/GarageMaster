#include "data/ClientRepository.h"
#include "data/Database.h"
#include "data/DbError.h"

#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using gm::Client;
using gm::ClientRepository;

namespace {

Client makeClient(const QString& name, const QString& phone = {})
{
    Client c;
    c.fullName = name;
    c.phone = phone;
    return c;
}

QStringList names(const QList<Client>& clients)
{
    QStringList result;
    for (const auto& c : clients)
        result << c.fullName;
    return result;
}

} // namespace

class TestClientRepository : public QObject
{
    Q_OBJECT

private slots:
    // Каждый тест получает новую пустую БД.
    void init()
    {
        QVERIFY(m_dir.isValid());
        m_db = std::make_unique<gm::Database>(QStringLiteral("clients_test"));
        const QString path = m_dir.filePath(QStringLiteral("db_%1.sqlite").arg(++m_counter));
        QVERIFY2(m_db->open(path), qPrintable(m_db->lastError()));
        m_repo = std::make_unique<ClientRepository>(m_db->connection());
    }

    void cleanup()
    {
        m_repo.reset();
        m_db.reset();
    }

    void addAndFind()
    {
        Client c = makeClient(QStringLiteral("  Иванов Иван  "), QStringLiteral("+7 900 111-22-33"));
        c.email = QStringLiteral("ivanov@example.com");
        const gm::Id id = m_repo->add(c);
        QVERIFY(id > 0);

        const auto found = m_repo->findById(id);
        QVERIFY(found.has_value());
        QCOMPARE(found->id, id);
        QCOMPARE(found->fullName, QStringLiteral("Иванов Иван")); // пробелы по краям обрезаны
        QCOMPARE(found->phone, QStringLiteral("+7 900 111-22-33"));
        QCOMPARE(found->email, QStringLiteral("ivanov@example.com"));
        QVERIFY(found->note.isEmpty());
    }

    void emptyFieldsStoredAsNull()
    {
        const gm::Id id = m_repo->add(makeClient(QStringLiteral("Петров"), QStringLiteral("   ")));
        QSqlQuery q(m_db->connection());
        QVERIFY(q.exec(QStringLiteral("SELECT phone IS NULL, email IS NULL FROM clients WHERE id = %1").arg(id)));
        QVERIFY(q.next());
        QVERIFY(q.value(0).toBool());
        QVERIFY(q.value(1).toBool());
    }

    void findMissingReturnsNullopt()
    {
        QVERIFY(!m_repo->findById(12345).has_value());
    }

    void update()
    {
        const gm::Id id = m_repo->add(makeClient(QStringLiteral("Сидоров")));
        Client c = *m_repo->findById(id);
        c.fullName = QStringLiteral("Сидоров Сидор");
        c.phone = QStringLiteral("8 999 000-00-00");
        QVERIFY(m_repo->update(c));

        const auto found = m_repo->findById(id);
        QCOMPARE(found->fullName, QStringLiteral("Сидоров Сидор"));
        QCOMPARE(found->phone, QStringLiteral("8 999 000-00-00"));
        // Ключ поиска обновился вместе с ФИО
        QCOMPARE(names(m_repo->search(QStringLiteral("сидор"))), QStringList{QStringLiteral("Сидоров Сидор")});
    }

    void updateMissingReturnsFalse()
    {
        Client c = makeClient(QStringLiteral("Никто"));
        c.id = 999;
        QVERIFY(!m_repo->update(c));
    }

    void remove()
    {
        const gm::Id id = m_repo->add(makeClient(QStringLiteral("Удаляемый")));
        QVERIFY(m_repo->remove(id));
        QVERIFY(!m_repo->findById(id).has_value());
        QVERIFY(!m_repo->remove(id)); // второй раз — уже нечего удалять
    }

    void removeClientWithCarThrows()
    {
        const gm::Id id = m_repo->add(makeClient(QStringLiteral("С машиной")));
        QSqlQuery q(m_db->connection());
        QVERIFY(q.exec(QStringLiteral("INSERT INTO cars (client_id, plate) VALUES (%1, 'А001АА77')").arg(id)));

        QVERIFY_THROWS_EXCEPTION(gm::DbError, m_repo->remove(id));
        QVERIFY(m_repo->findById(id).has_value()); // клиент остался
    }

    void addInvalidThrows()
    {
        // CHECK (length(trim(full_name)) > 0) в схеме
        QVERIFY_THROWS_EXCEPTION(gm::DbError, m_repo->add(makeClient(QStringLiteral("   "))));
    }

    void searchIsCaseInsensitiveForCyrillic()
    {
        m_repo->add(makeClient(QStringLiteral("Иванов Иван")));
        m_repo->add(makeClient(QStringLiteral("Петров Пётр")));
        m_repo->add(makeClient(QStringLiteral("Smith John")));

        QCOMPARE(names(m_repo->search(QStringLiteral("иванов"))), QStringList{QStringLiteral("Иванов Иван")});
        QCOMPARE(names(m_repo->search(QStringLiteral("ИВАНОВ"))), QStringList{QStringLiteral("Иванов Иван")});
        QCOMPARE(names(m_repo->search(QStringLiteral("smith"))), QStringList{QStringLiteral("Smith John")});
        // «ё» и «е» не различаются в обе стороны
        QCOMPARE(names(m_repo->search(QStringLiteral("петр"))), QStringList{QStringLiteral("Петров Пётр")});
        QCOMPARE(names(m_repo->search(QStringLiteral("Пётр"))), QStringList{QStringLiteral("Петров Пётр")});
    }

    void searchByPhone()
    {
        m_repo->add(makeClient(QStringLiteral("Клиент А"), QStringLiteral("+7 906 590-21-43")));
        m_repo->add(makeClient(QStringLiteral("Клиент Б"), QStringLiteral("+7 999 000-00-00")));
        QCOMPARE(names(m_repo->search(QStringLiteral("590-21"))), QStringList{QStringLiteral("Клиент А")});
    }

    void searchEmptyReturnsAllSorted()
    {
        m_repo->add(makeClient(QStringLiteral("Яковлев")));
        m_repo->add(makeClient(QStringLiteral("абрамов")));
        m_repo->add(makeClient(QStringLiteral("Борисов")));
        // Сортировка по ключу поиска — регистр не влияет на порядок
        QCOMPARE(names(m_repo->search(QString())),
                 QStringList({QStringLiteral("абрамов"), QStringLiteral("Борисов"), QStringLiteral("Яковлев")}));
    }

    void searchRespectsLimit()
    {
        for (int i = 0; i < 5; ++i)
            m_repo->add(makeClient(QStringLiteral("Клиент %1").arg(i)));
        QCOMPARE(m_repo->search(QString(), 3).size(), 3);
    }

    void searchEscapesLikeWildcards()
    {
        m_repo->add(makeClient(QStringLiteral("ООО 100% Авто")));
        m_repo->add(makeClient(QStringLiteral("Иванов")));
        m_repo->add(makeClient(QStringLiteral("snake_case")));

        // Без экранирования «%» нашёл бы всех, а «_» — любой символ
        QCOMPARE(names(m_repo->search(QStringLiteral("%"))), QStringList{QStringLiteral("ООО 100% Авто")});
        QCOMPARE(names(m_repo->search(QStringLiteral("_"))), QStringList{QStringLiteral("snake_case")});
        QVERIFY(m_repo->search(QStringLiteral("\\")).isEmpty());
    }

    void searchIsSafeFromInjection()
    {
        m_repo->add(makeClient(QStringLiteral("Иванов")));
        QVERIFY(m_repo->search(QStringLiteral("' OR '1'='1")).isEmpty());
        QVERIFY(m_repo->search(QStringLiteral("x'); DROP TABLE clients; --")).isEmpty());
        QCOMPARE(m_repo->search(QString()).size(), 1); // таблица на месте
    }

    void rebuildSearchNamesFillsOldRows()
    {
        // Имитируем клиента, созданного до миграции 002: search_name пустой.
        QSqlQuery q(m_db->connection());
        QVERIFY(q.exec(QStringLiteral("INSERT INTO clients (full_name) VALUES ('Старый Клиент')")));
        QVERIFY(m_repo->search(QStringLiteral("старый")).isEmpty());

        QCOMPARE(m_repo->rebuildSearchNames(), 1);
        QCOMPARE(names(m_repo->search(QStringLiteral("старый"))), QStringList{QStringLiteral("Старый Клиент")});
        QCOMPARE(m_repo->rebuildSearchNames(), 0); // повторный вызов ничего не делает
    }

    void makeSearchName()
    {
        QCOMPARE(ClientRepository::makeSearchName(QStringLiteral("  ЁЛКИН   Пётр ")), QStringLiteral("елкин петр"));
    }

private:
    QTemporaryDir m_dir;
    int m_counter = 0;
    std::unique_ptr<gm::Database> m_db;
    std::unique_ptr<ClientRepository> m_repo;
};

QTEST_GUILESS_MAIN(TestClientRepository)
#include "tst_client_repository.moc"
