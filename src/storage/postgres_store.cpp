#include "postgres_store.hpp"

#include "phone_kind.hpp"
#include <stdexcept>
#include <utility>

namespace {
using Result = std::unique_ptr<PGresult, decltype(&PQclear)>;

Result execute(PGconn* db, const char* sql, const std::vector<std::string>& values = {}) {
    std::vector<const char*> args;
    for (const auto& value : values) args.push_back(value.c_str());
    Result result(PQexecParams(db, sql, static_cast<int>(args.size()), nullptr,
                               args.data(), nullptr, nullptr, 0), &PQclear);
    if (!result || (PQresultStatus(result.get()) != PGRES_COMMAND_OK &&
                    PQresultStatus(result.get()) != PGRES_TUPLES_OK))
        throw std::runtime_error(std::string("PostgreSQL: ") + PQerrorMessage(db));
    return result;
}

class Transaction {
public:
    explicit Transaction(PGconn* db) : db_(db) { execute(db_, "BEGIN"); }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    ~Transaction() {
        if (active_) PQclear(PQexec(db_, "ROLLBACK"));
    }
    void commit() { execute(db_, "COMMIT"); active_ = false; }
private:
    PGconn* db_;
    bool active_ = true;
};

std::vector<std::string> fields(const ContactData& d) {
    return {d.firstName, d.lastName, d.middleName, d.address, d.birthDate, d.email};
}

void savePhones(PGconn* db, ContactId id, const std::vector<PhoneNumber>& phones) {
    for (std::size_t i = 0; i < phones.size(); ++i)
        execute(db, "INSERT INTO phones(contact_id,position,kind,number) VALUES($1,$2,$3,$4)",
                {std::to_string(id), std::to_string(i), kindToken(phones[i].kind), phones[i].number});
}

void requireOne(const Result& result) {
    if (PQntuples(result.get()) != 1) throw std::invalid_argument("Контакт с таким ID не найден.");
}
}

PostgresContactStore::PostgresContactStore(const PostgresSettings& s) {
    const char* keys[] = {"host", "port", "dbname", "user", "password", "connect_timeout", nullptr};
    const char* values[] = {s.host.c_str(), s.port.c_str(), s.database.c_str(), s.user.c_str(),
                            s.password.c_str(), "5", nullptr};
    db_.reset(PQconnectdbParams(keys, values, 0));
    if (!db_ || PQstatus(db_.get()) != CONNECTION_OK || PQsetClientEncoding(db_.get(), "UTF8") != 0)
        throw std::runtime_error(std::string("Подключение к PostgreSQL: ") +
                                 (db_ ? PQerrorMessage(db_.get()) : "не удалось создать соединение."));
    Transaction tx(db_.get());
    // Два первых запуска могут одновременно создавать таблицы в пустой базе.
    execute(db_.get(), "SELECT pg_advisory_xact_lock(735104220)");
    execute(db_.get(),
        "CREATE TABLE IF NOT EXISTS contacts ("
        "id BIGSERIAL PRIMARY KEY, first_name TEXT NOT NULL, last_name TEXT NOT NULL,"
        "middle_name TEXT NOT NULL, address TEXT NOT NULL, birth_date DATE, email TEXT NOT NULL)");
    execute(db_.get(),
        "CREATE TABLE IF NOT EXISTS phones ("
        "contact_id BIGINT NOT NULL REFERENCES contacts(id) ON DELETE CASCADE,"
        "position INTEGER NOT NULL CHECK(position>=0), kind TEXT NOT NULL CHECK(kind IN ('work','home','service')),"
        "number TEXT NOT NULL, PRIMARY KEY(contact_id,position))");
    tx.commit();
}

std::vector<Contact> PostgresContactStore::list() const {
    // Один SELECT читает карточки и телефоны из одного снимка базы.
    auto rows = execute(db_.get(),
        "SELECT c.id,c.first_name,c.last_name,c.middle_name,c.address,to_char(c.birth_date,'YYYY-MM-DD'),"
        "c.email,p.kind,p.number FROM contacts c LEFT JOIN phones p ON p.contact_id=c.id ORDER BY c.id,p.position");
    std::vector<Contact> contacts;
    for (int i = 0; i < PQntuples(rows.get()); ++i) {
        auto value = [&](int column) { return PQgetvalue(rows.get(), i, column); };
        const ContactId id = std::stoll(value(0));
        if (PQgetisnull(rows.get(), i, 7))
            throw std::runtime_error("В базе обнаружена карточка без телефона (ID " + std::to_string(id) + ").");
        if (contacts.empty() || contacts.back().id != id)
            contacts.push_back({id, {value(1),value(2),value(3),value(4),value(5),value(6),{}}});
        contacts.back().data.phones.push_back({readKind(value(7)), value(8)});
    }
    return contacts;
}

ContactId PostgresContactStore::add(const ContactData& d) {
    Transaction tx(db_.get());
    auto row = execute(db_.get(),
        "INSERT INTO contacts(first_name,last_name,middle_name,address,birth_date,email) "
        "VALUES($1,$2,$3,$4,NULLIF($5,'')::date,$6) RETURNING id", fields(d));
    const ContactId id = std::stoll(PQgetvalue(row.get(), 0, 0));
    savePhones(db_.get(), id, d.phones);
    tx.commit();
    return id;
}

void PostgresContactStore::update(ContactId id, const ContactData& d) {
    Transaction tx(db_.get());
    auto values = fields(d);
    values.push_back(std::to_string(id));
    requireOne(execute(db_.get(), "UPDATE contacts SET first_name=$1,last_name=$2,middle_name=$3,"
        "address=$4,birth_date=NULLIF($5,'')::date,email=$6 WHERE id=$7 RETURNING id", values));
    execute(db_.get(), "DELETE FROM phones WHERE contact_id=$1", {std::to_string(id)});
    savePhones(db_.get(), id, d.phones);
    tx.commit();
}

void PostgresContactStore::remove(ContactId id) {
    requireOne(execute(db_.get(), "DELETE FROM contacts WHERE id=$1 RETURNING id", {std::to_string(id)}));
}
