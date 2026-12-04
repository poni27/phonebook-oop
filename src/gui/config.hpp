#pragma once
#include "core/store.hpp"
#include <QString>
#include <memory>

struct ConfiguredStore {
    std::unique_ptr<IContactStore> store;
    QString description;
};

ConfiguredStore openConfiguredStore(const QString& configPath, bool requireFile);
