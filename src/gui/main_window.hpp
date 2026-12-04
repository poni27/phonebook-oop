#pragma once
#include "core/phonebook.hpp"
#include <QMainWindow>
#include <optional>

class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QTableWidget;

class MainWindow final : public QMainWindow {
public:
    MainWindow(PhoneBook& book, const QString& storage, QWidget* parent = nullptr);
private:
    PhoneBook& book_;
    Query query_;
    QTableWidget* table_;
    QLineEdit* search_;
    QMenu* fieldMenu_;
    QPushButton *edit_, *remove_;
    QLabel* count_;
    std::optional<ContactId> selectedId() const;
    void reload(std::optional<ContactId> select = {});
    void editContact(std::optional<ContactId> id);
    void deleteSelected();
};
