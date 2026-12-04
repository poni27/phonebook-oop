#pragma once
#include "store.hpp"

enum class Field { Id, LastName, FirstName, MiddleName, Address, BirthDate, Email, Phone };
struct Query {
    std::string text;
    std::vector<Field> fields; // Пустой список означает поиск по всем полям.
    Field sortBy = Field::LastName;
    bool descending = false;
};

class PhoneBook {
public:
    explicit PhoneBook(IContactStore& store) : store_(store) {}
    ContactId add(ContactData data);
    void update(ContactId id, ContactData data);
    void remove(ContactId id);
    Contact get(ContactId id) const;
    std::vector<Contact> list(const Query& query = {}) const;
private:
    IContactStore& store_;
};
