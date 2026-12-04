#include "file_store.hpp"
#include "file_lock.hpp"
#include "core/validator.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace fs = std::filesystem;

namespace {
struct Snapshot {
    ContactId lastId = 0;
    std::vector<Contact> contacts;
};

const char* kindToken(PhoneKind kind) {
    switch (kind) {
        case PhoneKind::Work: return "work";
        case PhoneKind::Home: return "home";
        case PhoneKind::Service: return "service";
    }
    throw std::invalid_argument("Неизвестный тип номера.");
}

PhoneKind readKind(const std::string& token) {
    if (token == "work") return PhoneKind::Work;
    if (token == "home") return PhoneKind::Home;
    if (token == "service") return PhoneKind::Service;
    throw std::invalid_argument("Неизвестный тип номера в файле.");
}

Contact readContact(std::istringstream& row) {
    Contact c{};
    auto& d = c.data;
    if (!(row >> c.id >> std::quoted(d.firstName) >> std::quoted(d.lastName) >> std::quoted(d.middleName)
              >> std::quoted(d.address) >> std::quoted(d.birthDate) >> std::quoted(d.email)))
        throw std::invalid_argument("Не хватает полей контакта.");
    std::string type, number;
    while (row >> type) {
        if (!(row >> std::quoted(number))) throw std::invalid_argument("Пропущен номер телефона.");
        d.phones.push_back({readKind(type), number});
    }
    d = ContactValidator::normalize(std::move(d));
    return c;
}

Snapshot readFile(const fs::path& path) {
    Snapshot snapshot;
    if (!fs::exists(path)) return snapshot;
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Не удалось открыть файл справочника.");
    std::string line, magic, extra;
    if (!std::getline(input, line)) throw std::runtime_error("Отсутствует заголовок файла справочника.");
    std::istringstream header(line);
    int version = 0;
    if (!(header >> magic >> version >> snapshot.lastId) || magic != "PHONEBOOK" || version != 1
        || snapshot.lastId < 0 || (header >> extra))
        throw std::runtime_error("Неизвестная версия или повреждённый заголовок файла справочника.");

    std::set<ContactId> seen;
    std::size_t lineNumber = 1;
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream row(line);
        try {
            auto c = readContact(row);
            if (c.id <= 0 || c.id > snapshot.lastId || !seen.insert(c.id).second)
                throw std::invalid_argument("Некорректный или повторяющийся ID.");
            snapshot.contacts.push_back(std::move(c));
        } catch (const std::invalid_argument& error) {
            throw std::runtime_error("Ошибка в строке " + std::to_string(lineNumber) + ": " + error.what());
        }
    }
    if (!input.eof() || input.bad()) throw std::runtime_error("Не удалось дочитать файл справочника.");
    return snapshot;
}

void writeFile(const fs::path& path, const Snapshot& snapshot) {
    fs::path temp = path;
    temp += ".tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Не удалось создать временный файл справочника.");
    try {
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out << "PHONEBOOK 1 " << snapshot.lastId << '\n';
        for (const auto& c : snapshot.contacts) {
            const auto& d = c.data;
            out << c.id << ' ' << std::quoted(d.firstName) << ' ' << std::quoted(d.lastName)
                << ' ' << std::quoted(d.middleName) << ' ' << std::quoted(d.address)
                << ' ' << std::quoted(d.birthDate) << ' ' << std::quoted(d.email);
            for (const auto& ph : d.phones)
                out << ' ' << kindToken(ph.kind) << ' ' << std::quoted(ph.number);
            out << '\n';
        }
        out.close();
        fs::rename(temp, path);
    } catch (...) {
        out.exceptions(std::ios::goodbit);
        if (out.is_open()) out.close();
        std::error_code ignored;
        fs::remove(temp, ignored);
        throw;
    }
}

auto locate(Snapshot& snapshot, ContactId id) {
    auto item = std::find_if(snapshot.contacts.begin(), snapshot.contacts.end(),
                             [id](const Contact& c) { return c.id == id; });
    if (item == snapshot.contacts.end()) throw std::invalid_argument("Контакт с таким ID не найден.");
    return item;
}
}

FileContactStore::FileContactStore(fs::path path) : path_(std::move(path)) {}

std::vector<Contact> FileContactStore::list() const {
    const FileLock lock(path_);
    return readFile(path_).contacts;
}

ContactId FileContactStore::add(const ContactData& data) {
    const FileLock lock(path_);
    auto snapshot = readFile(path_);
    if (snapshot.lastId == std::numeric_limits<ContactId>::max())
        throw std::overflow_error("Свободные ID закончились.");
    snapshot.contacts.push_back({++snapshot.lastId, data});
    writeFile(path_, snapshot);
    return snapshot.lastId;
}

void FileContactStore::update(ContactId id, const ContactData& data) {
    const FileLock lock(path_);
    auto snapshot = readFile(path_);
    locate(snapshot, id)->data = data;
    writeFile(path_, snapshot);
}

void FileContactStore::remove(ContactId id) {
    const FileLock lock(path_);
    auto snapshot = readFile(path_);
    snapshot.contacts.erase(locate(snapshot, id));
    writeFile(path_, snapshot);
}
