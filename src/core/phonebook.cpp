#include "phonebook.hpp"
#include "text.hpp"
#include "validator.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
const std::vector<Field> allFields = {Field::Id, Field::LastName, Field::FirstName, Field::MiddleName,
                                      Field::Address, Field::BirthDate, Field::Email, Field::Phone};

std::string fieldValue(const Contact& contact, Field field) {
    const auto& d = contact.data;
    switch (field) {
        case Field::Id: return std::to_string(contact.id);
        case Field::LastName: return d.lastName;
        case Field::FirstName: return d.firstName;
        case Field::MiddleName: return d.middleName;
        case Field::Address: return d.address;
        case Field::BirthDate: return d.birthDate;
        case Field::Email: return d.email;
        case Field::Phone: return d.phones.front().number;
    }
    throw std::invalid_argument("Неизвестное поле.");
}

bool matches(const Contact& contact, Field field, const std::wstring& needle) {
    if (field == Field::Phone) {
        for (const auto& phone : contact.data.phones)
            if (text::lower(phone.number).find(needle) != std::wstring::npos) return true;
        return false;
    }
    return text::lower(fieldValue(contact, field)).find(needle) != std::wstring::npos;
}

std::wstring sortKey(const Contact& contact, Field field) {
    auto key = text::lower(fieldValue(contact, field));
    std::replace(key.begin(), key.end(), L'ё', L'е');
    return key;
}
}

ContactId PhoneBook::add(ContactData data) {
    return store_.add(ContactValidator::normalize(std::move(data)));
}

void PhoneBook::update(ContactId id, ContactData data) {
    store_.update(id, ContactValidator::normalize(std::move(data)));
}

void PhoneBook::remove(ContactId id) {
    store_.remove(id);
}

Contact PhoneBook::get(ContactId id) const {
    for (const auto& contact : store_.list())
        if (contact.id == id) return contact;
    throw std::invalid_argument("Контакт с таким ID не найден.");
}

std::vector<Contact> PhoneBook::list(const Query& query) const {
    auto result = store_.list();
    const auto term = text::trim(query.text);
    if (!term.empty()) {
        const auto needle = text::lower(term);
        const auto& fields = query.fields.empty() ? allFields : query.fields;
        std::wstring phoneNeedle = needle;
        std::wstring dateNeedle = needle;
        if (term.front() == '+' || term.front() == '8') {
            try { phoneNeedle = text::lower(ContactValidator::phone(term)); }
            catch (const std::invalid_argument&) {} // Частичный номер ищем как подстроку.
        }
        if (term.find('.') != std::string::npos) {
            try { dateNeedle = text::lower(ContactValidator::birthDate(term)); }
            catch (const std::invalid_argument&) {}
        }
        auto rejected = [&](const Contact& c) {
            return std::none_of(fields.begin(), fields.end(), [&](Field field) {
                if (field == Field::Phone) return matches(c, field, phoneNeedle);
                if (field == Field::BirthDate) return matches(c, field, dateNeedle);
                return matches(c, field, needle);
            });
        };
        result.erase(std::remove_if(result.begin(), result.end(), rejected), result.end());
    }

    std::sort(result.begin(), result.end(), [&](const Contact& a, const Contact& b) {
        if (query.sortBy == Field::Id) return query.descending ? a.id > b.id : a.id < b.id;
        const auto left = sortKey(a, query.sortBy);
        const auto right = sortKey(b, query.sortBy);
        if (left == right) return a.id < b.id;
        return query.descending ? left > right : left < right;
    });
    return result;
}
