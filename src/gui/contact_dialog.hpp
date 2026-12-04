#pragma once
#include "core/contact.hpp"
#include <QDialog>

class QFormLayout;
class QLabel;
class QLineEdit;
class QTableWidget;

class ContactDialog final : public QDialog {
public:
    explicit ContactDialog(const ContactData* initial, QWidget* parent = nullptr);
    const ContactData& data() const { return normalized_; }
protected:
    void accept() override;
private:
    QLineEdit *first_, *last_, *middle_, *address_, *birth_, *email_;
    QTableWidget* phones_;
    QLabel* error_;
    ContactData normalized_;
    void addPhone(PhoneKind kind, const QString& number);
};
