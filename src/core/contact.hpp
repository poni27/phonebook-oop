#pragma once

#include <cstdint>
#include <string>
#include <vector>

using ContactId = std::int64_t;

enum class PhoneKind { Work, Home, Service };
struct PhoneNumber {
    PhoneKind kind;
    std::string number;
};

struct ContactData {
    std::string firstName, lastName, middleName;
    std::string address, birthDate, email;
    std::vector<PhoneNumber> phones;
};

struct Contact {
    ContactId id;
    ContactData data;
};
