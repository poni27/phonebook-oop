#include "menu.hpp"
#include "storage/file_store.hpp"

#include <iostream>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    const std::string usage = "Запуск: phonebook-console [--file путь-к-файлу]\n";
    if (argc == 2 && std::string(argv[1]) == "--help") {
        std::cout << usage;
        return 0;
    }
    if (argc != 1 && !(argc == 3 && std::string(argv[1]) == "--file" && argv[2][0] != '\0')) {
        std::cerr << usage;
        return 2;
    }
    try {
        FileContactStore store(argc == 3 ? argv[2] : "contacts.pb");
        store.list(); // Сразу сообщаем о повреждённом файле до ввода новых данных.
        PhoneBook book(store);
        ConsoleMenu(book, std::cin, std::cout).run();
    } catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << '\n';
        return 1;
    }
}
