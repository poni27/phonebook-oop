#include "menu.hpp"
#include "core/text.hpp"
#include "core/validator.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
enum class Stop { Back, End };
const std::array<Field, 8> fields = {Field::Id, Field::LastName, Field::FirstName, Field::MiddleName,
                                     Field::Address, Field::BirthDate, Field::Email, Field::Phone};
const char* fieldMenu = "1 ID, 2 фамилия, 3 имя, 4 отчество, 5 адрес, 6 дата, 7 email, 8 телефон";
const char* kindName(PhoneKind kind) {
    switch (kind) {
        case PhoneKind::Work: return "рабочий";
        case PhoneKind::Home: return "домашний";
        case PhoneKind::Service: return "служебный";
    }
    throw std::invalid_argument("Неизвестный тип номера.");
}

ContactId positiveNumber(const std::string& value) {
    ContactId n = 0;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, n);
    if (parsed.ec != std::errc{} || parsed.ptr != end || n <= 0)
        throw std::invalid_argument("Введите целое положительное число.");
    return n;
}

Field parseField(const std::string& s) {
    const auto n = positiveNumber(s);
    if (n > static_cast<ContactId>(fields.size())) throw std::invalid_argument("Выберите поле от 1 до 8.");
    return fields[static_cast<std::size_t>(n - 1)];
}
}

std::string ConsoleMenu::read(const std::string& prompt) {
    while (true) {
        output_ << prompt << ' ' << std::flush;
        std::string line;
        if (!std::getline(input_, line)) throw Stop::End;
        try {
            line = text::trim(line);
        } catch (const std::invalid_argument& error) {
            output_ << error.what() << '\n';
            continue;
        }
        if (line == "/back") throw Stop::Back;
        return line;
    }
}

std::string ConsoleMenu::field(const std::string& label, const std::string& current, bool editing, bool optional,
                               const std::function<std::string(const std::string&)>& validate) {
    const auto prompt = editing ? label + " [" + current + "]:" : label + ":";
    while (true) {
        auto value = read(prompt);
        if (editing && value.empty()) return current;
        if (editing && optional && value == "-") value.clear();
        try { return validate(value); }
        catch (const std::invalid_argument& e) { output_ << e.what() << '\n'; }
    }
}

std::vector<PhoneNumber> ConsoleMenu::phones(const std::vector<PhoneNumber>& current) {
    std::vector<PhoneNumber> result;
    if (!current.empty()) {
        output_ << "Сейчас:";
        for (const auto& ph : current) output_ << ' ' << kindName(ph.kind) << ' ' << ph.number;
        output_ << "\nEnter оставляет эти номера. Чтобы заменить список, введите тип первого номера.\n";
    }
    for (;;) {
        auto type = read("Тип (1 рабочий, 2 домашний, 3 служебный, Enter — закончить):");
        if (type.empty()) {
            if (!result.empty()) return result;
            if (!current.empty()) return current;
            output_ << "Нужен хотя бы один телефон.\n";
            continue;
        }
        PhoneKind kind;
        if (type == "1") kind = PhoneKind::Work;
        else if (type == "2") kind = PhoneKind::Home;
        else if (type == "3") kind = PhoneKind::Service;
        else { output_ << "Выберите тип от 1 до 3.\n"; continue; }
        result.push_back({kind, field("Номер", "", false, false, ContactValidator::phone)});
    }
}

ContactData ConsoleMenu::card(const ContactData* previous) {
    const bool editing = previous != nullptr;
    ContactData d = editing ? *previous : ContactData{};
    if (editing) output_ << "Enter сохраняет прежнее значение. Для очистки необязательного поля введите -.\n";
    d.firstName = field("Имя", d.firstName, editing, false, [](const auto& s) {
        return ContactValidator::name(s, "Имя", true);
    });
    d.lastName = field("Фамилия", d.lastName, editing, false, [](const auto& s) {
        return ContactValidator::name(s, "Фамилия", true);
    });
    d.middleName = field("Отчество", d.middleName, editing, true, [](const auto& s) {
        return ContactValidator::name(s, "Отчество", false);
    });
    d.address = field("Адрес", d.address, editing, true, ContactValidator::address);
    d.birthDate = field("Дата рождения (ДД.ММ.ГГГГ)", d.birthDate, editing, true, ContactValidator::birthDate);
    d.email = field("Email", d.email, editing, false, ContactValidator::email);
    d.phones = phones(d.phones);
    return d;
}

void ConsoleMenu::show(const std::vector<Contact>& contacts) {
    if (contacts.empty()) { output_ << "Контакты не найдены.\n"; return; }
    for (const auto& c : contacts) {
        const auto& d = c.data;
        output_ << '#' << c.id << ' ' << d.lastName << ' ' << d.firstName;
        if (!d.middleName.empty()) output_ << ' ' << d.middleName;
        output_ << "\n  Email: " << d.email;
        if (!d.birthDate.empty()) output_ << "\n  Дата рождения: " << d.birthDate;
        if (!d.address.empty()) output_ << "\n  Адрес: " << d.address;
        for (const auto& ph : d.phones) output_ << "\n  Телефон (" << kindName(ph.kind) << "): " << ph.number;
        output_ << '\n';
    }
}

void ConsoleMenu::edit() {
    auto existing = book_.get(positiveNumber(read("ID для изменения:")));
    auto updated = card(&existing.data);
    book_.update(existing.id, std::move(updated));
    output_ << "Изменения сохранены.\n";
}

void ConsoleMenu::remove() {
    auto existing = book_.get(positiveNumber(read("ID для удаления:")));
    show({existing});
    if (text::lower(read("Удалить этот контакт? Введите да для подтверждения:")) == L"да") {
        book_.remove(existing.id);
        output_ << "Контакт удалён.\n";
    } else output_ << "Удаление отменено.\n";
}

void ConsoleMenu::search() {
    Query query = view_;
    output_ << fieldMenu << '\n';
    auto selection = read("Поля через пробел или запятую (Enter — все):");
    std::replace(selection.begin(), selection.end(), ',', ' ');
    std::istringstream parts(selection);
    std::string token;
    while (parts >> token) query.fields.push_back(parseField(token));
    query.text = read("Что найти:");
    show(book_.list(query));
}

void ConsoleMenu::sort() {
    output_ << fieldMenu << '\n';
    const auto order = parseField(read("Поле сортировки:"));
    const auto direction = read("1 по возрастанию (Enter), 2 по убыванию:");
    if (!direction.empty() && direction != "1" && direction != "2")
        throw std::invalid_argument("Направление сортировки должно быть 1 или 2.");
    view_.sortBy = order;
    view_.descending = direction == "2";
    show(book_.list(view_));
}

void ConsoleMenu::run() {
    output_ << "Телефонный справочник. /back возвращает в меню без сохранения ввода.\n";
    for (;;) {
        try {
            output_ << "\n1 Список   2 Добавить   3 Изменить   4 Удалить   5 Найти   6 Сортировать   0 Выход\n";
            const auto command = read("Выбор:");
            if (command == "0") return;
            if (command == "1") show(book_.list(view_));
            else if (command == "2") {
                const auto id = book_.add(card());
                output_ << "Контакт добавлен. ID: " << id << '\n';
            } else if (command == "3") edit();
            else if (command == "4") remove();
            else if (command == "5") search();
            else if (command == "6") sort();
            else output_ << "Выберите пункт меню от 0 до 6.\n";
        } catch (Stop stop) {
            if (stop == Stop::End) return;
            output_ << "Ввод отменён.\n";
        } catch (const std::exception& e) {
            output_ << "Ошибка: " << e.what() << '\n';
        }
    }
}
