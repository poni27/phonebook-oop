#include "config.hpp"
#include "storage/file_store.hpp"
#include "storage/postgres_store.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <stdexcept>

ConfiguredStore openConfiguredStore(const QString& configPath, bool requireFile) {
    const QFileInfo file(configPath);
    if ((requireFile || file.exists()) && (!file.isFile() || !file.isReadable()))
        throw std::runtime_error("Не удалось открыть конфиг: " + file.absoluteFilePath().toStdString());
    QSettings ini(file.absoluteFilePath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    const auto backend = ini.value("storage", file.exists() ? "" : "file").toString().trimmed();
    if (ini.status() != QSettings::NoError) throw std::runtime_error("Ошибка чтения INI-файла.");
    if (backend == "file") {
        const auto name = ini.value("file/path", "contacts.pb").toString().trimmed();
        if (name.isEmpty()) throw std::invalid_argument("Укажите file/path в конфиге.");
        const auto path = QDir::cleanPath(file.absoluteDir().absoluteFilePath(name));
        return {std::make_unique<FileContactStore>(std::filesystem::u8path(path.toStdString())), path};
    }
    if (backend != "postgres") throw std::invalid_argument("В разделе [General] укажите storage=file или storage=postgres.");
    auto get = [&](const char* key) { return ini.value(key).toString().toStdString(); };
    bool valid = false;
    const auto port = ini.value("postgres/port", 5432).toInt(&valid);
    if (!valid || port < 1 || port > 65535) throw std::invalid_argument("Порт PostgreSQL должен быть от 1 до 65535.");
    PostgresSettings pg{get("postgres/host"), std::to_string(port), get("postgres/database"),
                        get("postgres/user"), get("postgres/password")};
    if (pg.database.empty()) throw std::invalid_argument("Укажите postgres/database в конфиге.");
    return {std::make_unique<PostgresContactStore>(pg), "PostgreSQL · " + QString::fromStdString(pg.database)};
}
