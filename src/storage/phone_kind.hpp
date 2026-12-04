#pragma once
#include "core/contact.hpp"
#include <stdexcept>

inline const char* kindToken(PhoneKind kind) {
    switch (kind) {
        case PhoneKind::Work: return "work";
        case PhoneKind::Home: return "home";
        case PhoneKind::Service: return "service";
    }
    throw std::invalid_argument("Неизвестный тип номера.");
}

inline PhoneKind readKind(const std::string& token) {
    if (token == "work") return PhoneKind::Work;
    if (token == "home") return PhoneKind::Home;
    if (token == "service") return PhoneKind::Service;
    throw std::invalid_argument("Неизвестный тип номера в хранилище.");
}
