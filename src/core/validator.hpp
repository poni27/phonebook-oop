#pragma once
#include "contact.hpp"

class ContactValidator {
public:
    static std::string name(const std::string& value, const std::string& label, bool required);
    static std::string address(const std::string& value);
    static std::string email(const std::string& value);
    static std::string birthDate(const std::string& value);
    static std::string phone(const std::string& value);
    static ContactData normalize(ContactData data);
};
