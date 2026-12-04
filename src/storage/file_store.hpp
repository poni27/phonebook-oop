#pragma once
#include "core/store.hpp"
#include <filesystem>

class FileContactStore final : public IContactStore {
public:
    explicit FileContactStore(std::filesystem::path path);
    std::vector<Contact> list() const override;
    ContactId add(const ContactData& data) override;
    void update(ContactId id, const ContactData& data) override;
    void remove(ContactId id) override;
private:
    std::filesystem::path path_;
};
