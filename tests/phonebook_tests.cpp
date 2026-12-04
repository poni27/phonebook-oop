#include "console/menu.hpp"
#include "core/validator.hpp"
#include "storage/file_store.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
namespace {
void require(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}

template<class Action>
void mustFail(Action action, const std::string& label) {
    try { action(); }
    catch (const std::exception&) { return; }
    throw std::runtime_error("Должна быть ошибка: " + label);
}

struct TempDirectory {
    fs::path path;
    TempDirectory() {
        const auto seed = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int i = 0;; ++i) {
            path = fs::temp_directory_path() / ("phonebook-test-" + std::to_string(seed) + "-" + std::to_string(i));
            if (fs::create_directory(path)) break;
        }
    }
    ~TempDirectory() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

ContactData sample() {
    return {"  Анна-Мария ", "Ёлкина", "", R"(ул. Мира, дом "А"\1)", "29.02.2000", " anna7 @ mail.ru ",
            {{PhoneKind::Work, "8(812)123-45-67"}, {PhoneKind::Work, "+78120000002"}}};
}

void validation() {
    auto valid = ContactValidator::normalize(sample());
    require(valid.firstName == "Анна-Мария" && valid.email == "anna7@mail.ru", "Нормализация имени и email");
    require(valid.birthDate == "2000-02-29", "Високосный год");
    require(ContactValidator::name("Ли 2", "Имя", true) == "Ли 2", "Внутренний пробел и цифра");
    require(ContactValidator::name(" ", "Отчество", false).empty(), "Необязательное отчество");
    for (auto s : {"", "-Анна", "Анна-", "1Анна", "Анна!"})
        mustFail([&] { ContactValidator::name(s, "Имя", true); }, s);
    for (auto s : {"+78121234567", "88121234567", "+7(812)1234567", "8(812)1234567",
                   "+7(812)123-45-67", "8(812)123-45-67"})
        require(ContactValidator::phone(s) == "+78121234567", s);
    for (auto s : {"+7812123456", "+18121234567", "8(812)123-4567", "8(8121234567", "8(812)1234567x"})
        mustFail([&] { ContactValidator::phone(s); }, s);
    for (auto s : {"", "a@@b", "@mail.ru", "я@mail.ru", "a.b@mail.ru", "a @ mail..ru", "a b@mail.ru"})
        mustFail([&] { ContactValidator::email(s); }, s);
    auto now = std::time(nullptr);
    std::ostringstream today;
    today << std::put_time(std::localtime(&now), "%Y-%m-%d");
    mustFail([&] { ContactValidator::birthDate(today.str()); }, "сегодня");
    for (auto s : {"29.02.1900", "2021-02-29", "31.04.2000", "0000-01-01", "2000-13-01",
                   "2000-01-00", "31.12.9999"})
        mustFail([&] { ContactValidator::birthDate(s); }, s);
    require(ContactValidator::birthDate("").empty(), "Пустая дата");
    mustFail([] { ContactValidator::address("Москва\n10"); }, "Многострочный адрес");
    valid.phones.clear();
    mustFail([&] { ContactValidator::normalize(valid); }, "Пустой список телефонов");
}

void storage() {
    TempDirectory dir;
    auto file = dir.path / "контакты с пробелами.pb";
    FileContactStore store(file);
    PhoneBook book(store);
    require(book.list().empty(), "Новый справочник");
    auto id = book.add(sample());
    auto second = book.add(sample());
    FileContactStore another(file);
    PhoneBook reopened(another);
    auto d = reopened.get(id).data;
    require(d.address == sample().address && d.phones.size() == 2 &&
            d.phones[1].kind == PhoneKind::Work && d.phones[1].number == "+78120000002", "Перезапуск и экранирование");
    d.phones = {{PhoneKind::Service, "88121234567"}};
    d.address.clear();
    d.lastName = "Другая";
    reopened.update(id, d);
    require(book.get(id).data.lastName == "Другая" && book.get(id).data.address.empty() &&
            book.get(id).data.phones.front().kind == PhoneKind::Service, "Изменение с прежним ID");
    auto invalid = d;
    invalid.email = "без адреса";
    mustFail([&] { book.update(id, invalid); }, "Отменить неправильную запись");
    require(book.get(id).data.email == "anna7@mail.ru", "Старая карточка сохранилась");
    mustFail([&] { book.update(999, d); }, "Изменение неизвестного ID");
    mustFail([&] { book.remove(999); }, "Удаление неизвестного ID");
    fs::create_directory(file.string() + ".tmp");
    mustFail([&] { book.remove(second); }, "Ошибка записи временного файла");
    require(book.list().size() == 2, "Ошибка записи не повредила файл");
    fs::remove(file.string() + ".tmp");
    book.remove(second);
    require(reopened.add(sample()) > second, "ID удалённых контактов не переиспользуются");
    std::ofstream(file, std::ios::trunc) << "PHONEBOOK 1 4\n1 \"обрыв\n";
    mustFail([&] { book.add(sample()); }, "Повреждённая карточка");
    std::ifstream in(file);
    std::ostringstream unchanged;
    unchanged << in.rdbuf();
    require(unchanged.str() == "PHONEBOOK 1 4\n1 \"обрыв\n", "Содержимое повреждённого файла сохранилось");
}

void queries() {
    TempDirectory dir;
    FileContactStore store(dir.path / "q.pb");
    PhoneBook book(store);
    auto a = sample();
    const auto idA = book.add(a);
    auto b = a;
    b.firstName = "Олег";
    b.lastName = "Андреев";
    b.address = "Ёлкина улица";
    b.birthDate = "1980-03-20";
    b.phones = {{PhoneKind::Home, "89005550000"}};
    const auto idB = book.add(b);
    require(book.list().front().id == idB, "По умолчанию сортировка по фамилии");
    Query q;
    q.text = "ёЛКИНА";
    q.fields = {Field::FirstName, Field::LastName};
    require(book.list(q).size() == 1 && book.list(q).front().id == idA, "Фильтр выбранных полей");
    q.fields.push_back(Field::Address);
    require(book.list(q).size() == 2, "Совпадение по любому из двух полей");
    q = {"8(812)000-00-02", {Field::Phone}};
    require(book.list(q).size() == 1 && book.list(q).front().id == idA, "Поиск по второму телефону");
    q = {"29.02.2000", {Field::BirthDate}};
    require(book.list(q).size() == 1, "Поиск даты в формате ввода");
    q = {"", {}, Field::BirthDate, true};
    require(book.list(q).front().id == idA, "Сортировка дат по убыванию");
    for (int i=0; i<10; ++i) book.add(a);
    q.sortBy = Field::Id;
    require(book.list(q).front().id == 12, "Числовая сортировка ID");
}

std::string session(PhoneBook& book, const std::string& input) {
    std::istringstream in(input);
    std::ostringstream out;
    ConsoleMenu(book, in, out).run();
    return out.str();
}

void console() {
    TempDirectory dir;
    FileContactStore store(dir.path / "menu.pb");
    PhoneBook book(store);
    session(book, "2\nАнна\n/back\n0\n");
    session(book, "2\nАнна\n");
    require(book.list().empty(), "Отмена и EOF посередине карточки");
    auto added = session(book, "2\n1Имя\nАнна\nИванова\n\n\n\n a @ mail.ru \n1\nx\n8(812)123-45-67\n\n1\n0\n");
    require(added.find("Контакт добавлен. ID: 1") != std::string::npos, "Повтор ввода поля");
    require(added.find("#1 Иванова Анна") != std::string::npos, "Отображение карточки");
    session(book, "3\n1\nАнна-Мария\n\nСергеевна\nНовый адрес\n29.02.2000\nb@mail.ru\n3\n89998887766\n\n0\n");
    auto updated = book.get(1).data;
    require(updated.firstName == "Анна-Мария" && updated.lastName == "Иванова" &&
            updated.middleName == "Сергеевна" && updated.address == "Новый адрес" &&
            updated.birthDate == "2000-02-29" && updated.email == "b@mail.ru" &&
            updated.phones.size() == 1 && updated.phones[0].kind == PhoneKind::Service, "Редактирование карточки");
    session(book, "3\n1\n\n\n-\n-\n-\n\n\n5\n2,7\nB@MAIL.RU\n6\n1\n2\n4\n1\nнет\n0\n");
    auto cleared = book.get(1).data;
    require(cleared.address.empty() && cleared.birthDate.empty() && cleared.middleName.empty(), "Очистка полей");
    require(cleared.phones.front().number == "+79998887766", "Enter сохраняет список номеров");
    session(book, "4\n1\nда\n0\n");
    require(book.list().empty(), "Подтверждённое удаление");
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    try {
        const std::string group = argv[1];
        if (group == "validation") validation();
        else if (group == "storage") storage();
        else if (group == "queries") queries();
        else if (group == "console") console();
        else return 2;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
