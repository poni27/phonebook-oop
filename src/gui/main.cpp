#include "config.hpp"
#include "main_window.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("phonebook-gui");
    QCommandLineParser parser;
    parser.setApplicationDescription("Телефонный справочник");
    parser.addHelpOption();
    QCommandLineOption config({"c", "config"}, "Путь к конфигу INI.", "файл", "phonebook.ini");
    parser.addOption(config);
    parser.process(app);
    try {
        auto storage = openConfiguredStore(parser.value(config), parser.isSet(config));
        PhoneBook book(*storage.store);
        MainWindow window(book, storage.description);
        window.show();
        return app.exec();
    } catch (const std::exception& e) {
        QMessageBox::critical(nullptr, "Не удалось открыть справочник", QString::fromUtf8(e.what()));
        return 1;
    }
}
