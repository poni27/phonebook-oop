#include "gui/config.hpp"
#include "gui/contact_dialog.hpp"
#include "gui/main_window.hpp"
#include "storage/file_store.hpp"
#include "storage/postgres_store.hpp"

#include <QtTest>
#include <QtWidgets>

namespace {
void writeIni(const QString& path, const QByteArray& values) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(values) != values.size())
        throw std::runtime_error("Не удалось создать тестовый конфиг.");
}

using PgConnection = std::unique_ptr<PGconn, decltype(&PQfinish)>;
using PgResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

PgResult sql(PGconn* db, const std::string& statement) {
    PgResult r(PQexec(db, statement.c_str()), &PQclear);
    if (!r || (PQresultStatus(r.get()) != PGRES_COMMAND_OK && PQresultStatus(r.get()) != PGRES_TUPLES_OK))
        throw std::runtime_error(PQerrorMessage(db));
    return r;
}

// Тест создаёт уникальную схему и ограничивает ею search_path всех своих подключений.
class TestSchema {
public:
    explicit TestSchema(const QByteArray& dbName) {
        const char* keys[] = {"dbname", "connect_timeout", nullptr};
        const char* vals[] = {dbName.constData(), "5", nullptr};
        db.reset(PQconnectdbParams(keys, vals, 0));
        if (PQstatus(db.get()) != CONNECTION_OK) throw std::runtime_error(PQerrorMessage(db.get()));
        sql(db.get(), "CREATE SCHEMA " + name);
        sql(db.get(), "SET search_path TO " + name);
        qputenv("PGOPTIONS", "-c search_path=" + QByteArray::fromStdString(name));
    }
    ~TestSchema() {
        if (oldOptions.isNull()) qunsetenv("PGOPTIONS");
        else qputenv("PGOPTIONS", oldOptions);
        const auto cmd = "DROP SCHEMA " + name + " CASCADE";
        PQclear(PQexec(db.get(), cmd.c_str()));
    }
    PgConnection db{nullptr, &PQfinish};
private:
    const QByteArray oldOptions = qgetenv("PGOPTIONS");
    const std::string name = "pbtest_" + QUuid::createUuid().toString(QUuid::Id128).toStdString();
};

void modalContact(const std::function<void(ContactDialog&)>& action) {
    QTimer::singleShot(0, [action] {
        auto* dialog = dynamic_cast<ContactDialog*>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        QTimer::singleShot(3000, dialog, &QDialog::reject);
        action(*dialog);
    });
}

void save(ContactDialog& dialog) {
    dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();
}

void exerciseWindow(const QString& config) {
    ContactId annaId = 0;
    {
        auto storage = openConfiguredStore(config, true);
        PhoneBook book(*storage.store);
        auto other = book.add({"Борис","Яшин","","","","b@mail.ru",{{PhoneKind::Home,"89990000000"}}});
        MainWindow window(book, storage.description);
        window.show();
        auto* table = window.findChild<QTableWidget*>("contacts");
        auto* search = window.findChild<QLineEdit*>("search");
        auto* edit = window.findChild<QPushButton*>("editContact");
        auto* add = window.findChild<QPushButton*>("newContact");
        QVERIFY(table && search && edit && add);
        QCOMPARE(table->rowCount(), 1);
        modalContact([](ContactDialog& dialog) {
            save(dialog);
            QVERIFY(dialog.isVisible());
            QVERIFY(!dialog.findChild<QLabel*>("validationError")->text().isEmpty());
            dialog.findChild<QLineEdit*>("firstName")->setText(" Анна ");
            dialog.findChild<QLineEdit*>("lastName")->setText("Иванова");
            dialog.findChild<QLineEdit*>("email")->setText(" anna7 @ mail.ru ");
            dialog.findChild<QLineEdit*>("address")->setText("Улица О'Брайена, д. 5");
            dialog.findChild<QLineEdit*>("birthDate")->setText("29.02.2000");
            dialog.findChild<QPushButton*>("addPhone")->click();
            auto* phones = dialog.findChild<QTableWidget*>("phoneRows");
            qobject_cast<QLineEdit*>(phones->cellWidget(0, 1))->setText("8(812)123-45-67");
            qobject_cast<QLineEdit*>(phones->cellWidget(1, 1))->setText("89117001234");
            save(dialog);
        });
        add->click();
        QCOMPARE(table->rowCount(), 2);
        annaId = table->item(0,0)->data(Qt::UserRole).toLongLong();
        QVERIFY(annaId != other);
        auto d = book.get(annaId).data;
        QCOMPARE(d.email, std::string("anna7@mail.ru"));
        QCOMPARE(d.address, std::string("Улица О'Брайена, д. 5"));
        QCOMPARE(d.birthDate, std::string("2000-02-29"));
        QCOMPARE(d.phones.size(), std::size_t(2));
        QCOMPARE(d.phones[1].kind, PhoneKind::Work);
        auto* header = table->horizontalHeader();
        QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(header->sectionViewportPosition(1)+12, header->height()/2));
        QCOMPARE(table->item(0,0)->data(Qt::UserRole).toLongLong(), qlonglong(other));
        search->setText("8(911)700-12-34");
        QTRY_COMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0,0)->data(Qt::UserRole).toLongLong(), qlonglong(annaId));
        auto* menu = window.findChild<QMenu*>();
        QVERIFY(menu);
        for (auto* a : menu->actions())
            if (a->data().toInt() != int(Field::LastName) && a->data().toInt() != int(Field::Email))
                a->trigger();
        QCOMPARE(table->rowCount(), 0);
        search->setText("ANNA7");
        QTRY_COMPARE(table->rowCount(), 1);
        search->setText("ЯШИН");
        QTRY_COMPARE(table->item(0,0)->text(), QString::number(other));
        search->clear();
        QTRY_COMPARE(table->rowCount(), 2);
        table->selectRow(1);
        modalContact([](ContactDialog& dialog) {
            dialog.findChild<QLineEdit*>("lastName")->setText("Миронова");
            dialog.findChild<QLineEdit*>("birthDate")->clear();
            dialog.findChild<QLineEdit*>("middleName")->setText("Сергеевна");
            auto* phones = dialog.findChild<QTableWidget*>("phoneRows");
            qobject_cast<QPushButton*>(phones->cellWidget(0,2))->click();
            qobject_cast<QComboBox*>(phones->cellWidget(0,0))->setCurrentIndex(2);
            save(dialog);
        });
        edit->click();
        QCOMPARE(book.get(annaId).data.lastName, std::string("Миронова"));
    }
    auto reopened = openConfiguredStore(config, true);
    PhoneBook book(*reopened.store);
    const auto d = book.get(annaId).data;
    QVERIFY(d.birthDate.empty());
    QCOMPARE(d.middleName, std::string("Сергеевна"));
    QCOMPARE(d.phones.size(), std::size_t(1));
    QCOMPARE(d.phones[0].number, std::string("+79117001234"));
    QCOMPARE(d.phones[0].kind, PhoneKind::Service);
    MainWindow window(book, reopened.description);
    window.show();
    auto* table = window.findChild<QTableWidget*>("contacts");
    auto* remove = window.findChild<QPushButton*>("deleteContact");
    table->selectRow(0);
    for (auto choice : {QMessageBox::No, QMessageBox::Yes}) {
        QTimer::singleShot(0, [choice] {
            auto* question = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(question);
            question->button(choice)->click();
        });
        remove->click();
        QCOMPARE(table->rowCount(), choice == QMessageBox::No ? 2 : 1);
    }
    QCOMPARE(book.list().size(), std::size_t(1));
}

QByteArray postgresIni(const QByteArray& database) {
    auto port = qgetenv("PGPORT");
    if (port.isEmpty()) port = "5432";
    return "[General]\nstorage=postgres\n[postgres]\ndatabase=" + database + "\nport=" + port + "\n";
}
}

class GuiTests : public QObject {
    Q_OBJECT
private slots:
    void config() {
        QTemporaryDir dir;
        const auto ini = dir.filePath("phonebook.ini");
        QVERIFY_EXCEPTION_THROWN(openConfiguredStore(ini, true), std::runtime_error);
        auto defaultStore = openConfiguredStore(ini, false);
        PhoneBook book(*defaultStore.store);
        book.add({"Анна","Ли","","","","a@x",{{PhoneKind::Work,"88121234567"}}});
        QVERIFY(QFileInfo::exists(dir.filePath("contacts.pb")));
        writeIni(ini, "[General]\nstorage=other\n");
        QVERIFY_EXCEPTION_THROWN(openConfiguredStore(ini, true), std::invalid_argument);
        writeIni(ini, "[General]\nstorage=postgres\n[postgres]\ndatabase=pb\nport=70000\n");
        QVERIFY_EXCEPTION_THROWN(openConfiguredStore(ini, true), std::invalid_argument);
    }
    void fileWorkflow() {
        QTemporaryDir dir;
        const auto ini = dir.filePath("settings.ini");
        writeIni(ini, "[General]\nstorage=file\n[file]\npath=shared.pb\n");
        exerciseWindow(ini);
        FileContactStore consoleFile(std::filesystem::u8path(dir.filePath("shared.pb").toStdString()));
        auto contacts = consoleFile.list();
        QCOMPARE(contacts.size(), std::size_t(1));
        QCOMPARE(contacts[0].data.firstName, std::string("Борис"));
    }
    void postgresWorkflow() {
        const auto db = qgetenv("PHONEBOOK_TEST_PGDATABASE");
        if (db.isEmpty()) QSKIP("Set PHONEBOOK_TEST_PGDATABASE to run against PostgreSQL.");
        TestSchema schema(db);
        QTemporaryDir dir;
        auto ini = dir.filePath("test.ini");
        writeIni(ini, postgresIni(db));
        exerciseWindow(ini);
        // Проверяем каскад и настоящий ROLLBACK после ошибки на втором телефоне.
        auto count = sql(schema.db.get(), "SELECT count(*) FROM phones");
        QCOMPARE(QByteArray(PQgetvalue(count.get(), 0, 0)), QByteArray("1"));
        sql(schema.db.get(), "ALTER TABLE phones ADD CHECK(number <> '+79990000001')");
        auto storage = openConfiguredStore(ini, true);
        PhoneBook book(*storage.store);
        const Contact original = book.list().at(0);
        auto bad = original.data;
        bad.firstName = "Новое";
        bad.phones.push_back({PhoneKind::Work, "89990000001"});
        QVERIFY_EXCEPTION_THROWN(book.update(original.id, bad), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(book.add(bad), std::runtime_error);
        auto after = book.list();
        QCOMPARE(after.size(), std::size_t(1));
        QCOMPARE(after[0].data.firstName, original.data.firstName);
        QCOMPARE(after[0].data.phones.size(), std::size_t(1));
        QCOMPARE(after[0].data.phones[0].number, original.data.phones[0].number);
    }
};

QTEST_MAIN(GuiTests)
#include "qt_tests.moc"
