#include "contact_dialog.hpp"
#include "core/validator.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

ContactDialog::ContactDialog(const ContactData* initial, QWidget* parent) : QDialog(parent) {
    setWindowTitle(initial ? tr("Изменить контакт") : tr("Новый контакт"));
    resize(520, 545);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form);
    const ContactData empty;
    const auto& d = initial ? *initial : empty;
    auto edit = [&](const QString& label, const char* name, const std::string& value) {
        auto* field = new QLineEdit(QString::fromStdString(value));
        field->setObjectName(name);
        form->addRow(label, field);
        return field;
    };
    first_ = edit(tr("Имя *"), "firstName", d.firstName);
    last_ = edit(tr("Фамилия *"), "lastName", d.lastName);
    middle_ = edit(tr("Отчество"), "middleName", d.middleName);
    address_ = edit(tr("Адрес"), "address", d.address);
    birth_ = edit(tr("Дата рождения"), "birthDate", d.birthDate);
    birth_->setPlaceholderText(tr("ДД.ММ.ГГГГ или ГГГГ-ММ-ДД"));
    email_ = edit(tr("Email *"), "email", d.email);

    auto* caption = new QHBoxLayout;
    caption->addWidget(new QLabel(tr("Телефоны *")));
    caption->addStretch();
    auto* add = new QPushButton(tr("Добавить номер"));
    add->setAutoDefault(false);
    add->setObjectName("addPhone");
    caption->addWidget(add);
    layout->addLayout(caption);
    phones_ = new QTableWidget(0, 3);
    phones_->setObjectName("phoneRows");
    phones_->setHorizontalHeaderLabels({tr("Тип"), tr("Номер"), QString()});
    phones_->verticalHeader()->hide();
    phones_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    phones_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    phones_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    phones_->setShowGrid(false);
    layout->addWidget(phones_, 1);
    connect(add, &QPushButton::clicked, this, [this] {
        addPhone(PhoneKind::Work, {});
        phones_->cellWidget(phones_->rowCount()-1, 1)->setFocus();
    });
    for (const auto& ph : d.phones) addPhone(ph.kind, QString::fromStdString(ph.number));
    if (d.phones.empty()) addPhone(PhoneKind::Work, {});
    layout->addWidget(new QLabel(tr("* Обязательны имя, фамилия, email и хотя бы один номер.")));
    error_ = new QLabel;
    error_->setObjectName("validationError");
    error_->setTextFormat(Qt::PlainText);
    error_->setWordWrap(true);
    error_->hide();
    layout->addWidget(error_);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText(tr("Сохранить"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
    connect(buttons, &QDialogButtonBox::accepted, this, &ContactDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void ContactDialog::addPhone(PhoneKind kind, const QString& number) {
    int row = phones_->rowCount();
    phones_->insertRow(row);
    auto* type = new QComboBox;
    type->addItem(tr("Рабочий"), int(PhoneKind::Work));
    type->addItem(tr("Домашний"), int(PhoneKind::Home));
    type->addItem(tr("Служебный"), int(PhoneKind::Service));
    type->setCurrentIndex(type->findData(int(kind)));
    auto* input = new QLineEdit(number);
    input->setPlaceholderText("+7(812)123-45-67");
    auto* remove = new QPushButton(tr("Убрать"));
    remove->setAutoDefault(false);
    phones_->setCellWidget(row, 0, type);
    phones_->setCellWidget(row, 1, input);
    phones_->setCellWidget(row, 2, remove);
    connect(remove, &QPushButton::clicked, this, [this, remove] {
        for (int i = 0; i < phones_->rowCount(); ++i)
            if (phones_->cellWidget(i, 2) == remove) { phones_->removeRow(i); break; }
    });
}

void ContactDialog::accept() {
    ContactData d{first_->text().toStdString(), last_->text().toStdString(), middle_->text().toStdString(),
                  address_->text().toStdString(), birth_->text().toStdString(), email_->text().toStdString(), {}};
    try {
        for (int i = 0; i < phones_->rowCount(); ++i) {
            auto* type = qobject_cast<QComboBox*>(phones_->cellWidget(i, 0));
            auto* number = qobject_cast<QLineEdit*>(phones_->cellWidget(i, 1));
            d.phones.push_back({static_cast<PhoneKind>(type->currentData().toInt()), number->text().toStdString()});
        }
        normalized_ = ContactValidator::normalize(std::move(d));
        error_->hide();
        QDialog::accept();
    } catch (const std::exception& e) {
        error_->setText(QString::fromUtf8(e.what()));
        error_->show();
    }
}
