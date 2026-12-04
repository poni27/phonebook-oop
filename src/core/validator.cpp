#include "validator.hpp"
#include "text.hpp"

#include <ctime>
#include <regex>
#include <stdexcept>

std::string ContactValidator::name(const std::string& value, const std::string& label, bool required) {
    const auto trimmed = text::trim(value);
    if (!required && trimmed.empty()) return {};
    // Проверяем форму имени регулярным выражением, распознавая буквы по Unicode-локали.
    std::string shape;
    for (wchar_t ch : text::decode(trimmed)) {
        if (std::isalpha(ch, text::unicodeLocale())) shape += 'L';
        else if (std::isdigit(ch, text::unicodeLocale())) shape += 'D';
        else if (ch == L' ' || ch == L'-') shape += static_cast<char>(ch);
        else shape += '?';
    }
    static const std::regex pattern("L([LD -]*[LD])?");
    if (!std::regex_match(shape, pattern))
        throw std::invalid_argument(label + ": начните с буквы. Допустимы буквы, цифры, пробел и дефис внутри имени.");
    return trimmed;
}

std::string ContactValidator::address(const std::string& value) {
    const auto trimmed = text::trim(value);
    static const std::regex oneLine(R"([^\x00-\x1F\x7F]*)");
    if (!std::regex_match(trimmed, oneLine))
        throw std::invalid_argument("Адрес должен занимать одну строку без управляющих символов.");
    return trimmed;
}

std::string ContactValidator::email(const std::string& value) {
    const auto trimmed = text::trim(value);
    const auto at = trimmed.find('@');
    static const std::regex pattern(R"([A-Za-z0-9]+@[A-Za-z0-9]+(\.[A-Za-z0-9]+)*)");
    if (at != std::string::npos) {
        const auto result = text::trim(trimmed.substr(0, at)) + "@" + text::trim(trimmed.substr(at + 1));
        if (std::regex_match(result, pattern)) return result;
    }
    throw std::invalid_argument("Email: введите адрес вида anna7@mail.ru.");
}

std::string ContactValidator::phone(const std::string& value) {
    const auto trimmed = text::trim(value);
    static const std::regex pattern(R"((\+7|8)([0-9]{10}|\([0-9]{3}\)([0-9]{7}|[0-9]{3}-[0-9]{2}-[0-9]{2})))");
    if (!std::regex_match(trimmed, pattern))
        throw std::invalid_argument("Телефон: введите номер вида +78121234567 или 8(812)123-45-67.");
    std::string digits;
    for (char ch : trimmed)
        if (ch >= '0' && ch <= '9') digits += ch;
    return "+7" + digits.substr(1);
}

std::string ContactValidator::birthDate(const std::string& value) {
    const auto trimmed = text::trim(value);
    if (trimmed.empty()) return {};
    static const std::regex display(R"(([0-9]{2})\.([0-9]{2})\.([0-9]{4}))");
    static const std::regex iso(R"([0-9]{4}-[0-9]{2}-[0-9]{2})");
    std::smatch parts;
    std::string date = trimmed;
    if (std::regex_match(trimmed, parts, display))
        date = parts[3].str() + "-" + parts[2].str() + "-" + parts[1].str();
    else if (!std::regex_match(trimmed, iso))
        throw std::invalid_argument("Дата рождения: введите ДД.ММ.ГГГГ или ГГГГ-ММ-ДД.");
    const int year = std::stoi(date.substr(0, 4));
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int days[] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 1 || month < 1 || month > 12 || day < 1 || day > days[month - 1])
        throw std::invalid_argument("Дата рождения: такой календарной даты нет.");
    const auto now = std::time(nullptr);
    const auto* today = std::localtime(&now);
    if (!today) throw std::runtime_error("Не удалось определить текущую дату.");
    const int todayKey = (today->tm_year + 1900) * 10000 + (today->tm_mon + 1) * 100 + today->tm_mday;
    if (year * 10000 + month * 100 + day >= todayKey)
        throw std::invalid_argument("Дата рождения должна быть раньше сегодняшней даты.");
    return date;
}

ContactData ContactValidator::normalize(ContactData data) {
    data.firstName = name(data.firstName, "Имя", true);
    data.lastName = name(data.lastName, "Фамилия", true);
    data.middleName = name(data.middleName, "Отчество", false);
    data.address = address(data.address);
    data.birthDate = birthDate(data.birthDate);
    data.email = email(data.email);
    if (data.phones.empty()) throw std::invalid_argument("Нужен хотя бы один телефон.");
    for (auto& entry : data.phones) {
        if (entry.kind != PhoneKind::Work && entry.kind != PhoneKind::Home && entry.kind != PhoneKind::Service)
            throw std::invalid_argument("Неизвестный тип телефона.");
        entry.number = phone(entry.number);
    }
    return data;
}
