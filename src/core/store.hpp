#pragma once
#include "contact.hpp"

class IContactStore {
public:
    virtual ~IContactStore() = default;
    virtual std::vector<Contact> list() const = 0;
    virtual ContactId add(const ContactData& data) = 0;
    virtual void update(ContactId id, const ContactData& data) = 0;
    virtual void remove(ContactId id) = 0;
};
