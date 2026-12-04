#pragma once
#include "core/store.hpp"
#include <libpq-fe.h>
#include <memory>

struct PostgresSettings {
    std::string host, port, database, user, password;
};

class PostgresContactStore final : public IContactStore {
public:
    explicit PostgresContactStore(const PostgresSettings& settings);
    std::vector<Contact> list() const override;
    ContactId add(const ContactData& data) override;
    void update(ContactId id, const ContactData& data) override;
    void remove(ContactId id) override;
private:
    std::unique_ptr<PGconn, decltype(&PQfinish)> db_{nullptr, &PQfinish};
};
