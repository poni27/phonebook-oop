#pragma once
#include "core/phonebook.hpp"

#include <functional>
#include <iosfwd>

class ConsoleMenu {
public:
    ConsoleMenu(PhoneBook& book, std::istream& input, std::ostream& output)
        : book_(book), input_(input), output_(output) {}
    void run();
private:
    PhoneBook& book_;
    std::istream& input_;
    std::ostream& output_;
    Query view_;
    std::string read(const std::string& prompt);
    std::string field(const std::string& label, const std::string& current, bool editing, bool optional,
                      const std::function<std::string(const std::string&)>& validate);
    std::vector<PhoneNumber> phones(const std::vector<PhoneNumber>& current);
    ContactData card(const ContactData* previous = nullptr);
    void show(const std::vector<Contact>& contacts);
    void search();
    void sort();
    void edit();
    void remove();
};
