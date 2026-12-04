#include "main_window.hpp"
#include "contact_dialog.hpp"

#include <QAction>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <array>

namespace {
struct Column { Field field; const char* title; };
constexpr std::array<Column, 8> columns{{
    {Field::Id, "ID"}, {Field::LastName, "Фамилия"}, {Field::FirstName, "Имя"},
    {Field::MiddleName, "Отчество"}, {Field::Address, "Адрес"}, {Field::BirthDate, "Дата рождения"},
    {Field::Email, "Email"}, {Field::Phone, "Телефоны"}
}};

QStringList cells(const Contact& contact) {
    const auto& d = contact.data;
    QStringList numbers;
    for (const auto& ph : d.phones) {
        QString kind;
        switch (ph.kind) {
            case PhoneKind::Work: kind = "Раб."; break;
            case PhoneKind::Home: kind = "Дом."; break;
            case PhoneKind::Service: kind = "Служ."; break;
        }
        numbers << kind + " " + QString::fromStdString(ph.number);
    }
    return {QString::number(contact.id), QString::fromStdString(d.lastName), QString::fromStdString(d.firstName),
            QString::fromStdString(d.middleName), QString::fromStdString(d.address),
            QString::fromStdString(d.birthDate), QString::fromStdString(d.email), numbers.join("\n")};
}
}

MainWindow::MainWindow(PhoneBook& book, const QString& storage, QWidget* parent)
    : QMainWindow(parent), book_(book) {
    setWindowTitle(tr("Телефонный справочник"));
    resize(1120, 610);
    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(18, 16, 18, 10);
    layout->setSpacing(10);
    auto* actions = new QHBoxLayout;
    auto* title = new QLabel(tr("Контакты"));
    auto font = title->font();
    font.setPointSize(21);
    font.setBold(true);
    title->setFont(font);
    actions->addWidget(title);
    actions->addStretch();
    auto* add = new QPushButton(tr("Новый контакт"));
    add->setObjectName("newContact");
    edit_ = new QPushButton(tr("Изменить"));
    edit_->setObjectName("editContact");
    remove_ = new QPushButton(tr("Удалить"));
    remove_->setObjectName("deleteContact");
    for (auto* button : {add, edit_, remove_}) actions->addWidget(button);
    layout->addLayout(actions);
    auto* filters = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setObjectName("search");
    search_->setPlaceholderText(tr("Поиск по контактам"));
    search_->setClearButtonEnabled(true);
    filters->addWidget(search_, 1);
    auto* scope = new QToolButton;
    scope->setText(tr("Поля поиска"));
    scope->setPopupMode(QToolButton::InstantPopup);
    fieldMenu_ = new QMenu(scope);
    for (const auto& col : columns) {
        auto* action = fieldMenu_->addAction(QString::fromUtf8(col.title));
        action->setCheckable(true);
        action->setChecked(true);
        action->setData(int(col.field));
    }
    scope->setMenu(fieldMenu_);
    filters->addWidget(scope);
    layout->addLayout(filters);
    table_ = new QTableWidget(0, int(columns.size()));
    table_->setObjectName("contacts");
    QStringList titles;
    for (const auto& col : columns) titles << QString::fromUtf8(col.title);
    table_->setHorizontalHeaderLabels(titles);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->verticalHeader()->hide();
    auto* header = table_->horizontalHeader();
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(true);
    header->setSortIndicator(1, Qt::AscendingOrder);
    header->setStretchLastSection(true);
    const int widths[] = {50,135,110,120,165,125,155,175};
    for (int i = 0; i < table_->columnCount(); ++i) table_->setColumnWidth(i, widths[i]);
    layout->addWidget(table_, 1);
    setCentralWidget(central);
    count_ = new QLabel;
    count_->setObjectName("count");
    count_->setTextFormat(Qt::PlainText);
    statusBar()->addWidget(count_, 1);
    auto* source = new QLabel(storage);
    source->setTextFormat(Qt::PlainText);
    source->setToolTip(storage);
    statusBar()->addPermanentWidget(source);

    connect(add, &QPushButton::clicked, this, [this] { editContact({}); });
    connect(edit_, &QPushButton::clicked, this, [this] { if (auto id = selectedId()) editContact(id); });
    connect(remove_, &QPushButton::clicked, this, &MainWindow::deleteSelected);
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this] { if (auto id = selectedId()) editContact(id); });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        const bool selected = selectedId().has_value();
        edit_->setEnabled(selected);
        remove_->setEnabled(selected);
    });
    connect(header, &QHeaderView::sortIndicatorChanged, this, [this](int col, Qt::SortOrder order) {
        query_.sortBy = columns.at(col).field;
        query_.descending = order == Qt::DescendingOrder;
        reload(selectedId());
    });
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(160);
    connect(search_, &QLineEdit::textChanged, timer, [timer] { timer->start(); });
    connect(timer, &QTimer::timeout, this, [this] { reload(selectedId()); });
    connect(fieldMenu_, &QMenu::triggered, this, [this](QAction* changed) {
        // Хотя бы одно поле должно участвовать в поиске.
        bool any = false;
        for (auto* a : fieldMenu_->actions()) any |= a->isChecked();
        if (!any) changed->setChecked(true);
        reload(selectedId());
    });
    reload();
}

std::optional<ContactId> MainWindow::selectedId() const {
    auto rows = table_->selectionModel()->selectedRows(0);
    if (rows.isEmpty()) return {};
    return rows.front().data(Qt::UserRole).toLongLong();
}

void MainWindow::reload(std::optional<ContactId> select) {
    query_.text = search_->text().toStdString();
    query_.fields.clear();
    for (auto* action : fieldMenu_->actions())
        if (action->isChecked()) query_.fields.push_back(static_cast<Field>(action->data().toInt()));
    table_->setRowCount(0);
    edit_->setEnabled(false);
    remove_->setEnabled(false);
    try {
        const auto contacts = book_.list(query_);
        table_->setRowCount(static_cast<int>(contacts.size()));
        for (int row = 0; row < table_->rowCount(); ++row) {
            const auto& c = contacts[row];
            auto values = cells(c);
            for (int col = 0; col < values.size(); ++col) {
                auto* item = new QTableWidgetItem(values[col]);
                item->setToolTip(values[col]);
                if (col == 0) item->setData(Qt::UserRole, qlonglong(c.id));
                table_->setItem(row, col, item);
            }
            if (select && c.id == *select) table_->selectRow(row);
        }
        table_->resizeRowsToContents();
        count_->setText((query_.text.empty() ? tr("Контактов: %1") : tr("Найдено: %1")).arg(table_->rowCount()));
    } catch (const std::exception& e) {
        count_->setText(tr("Ошибка чтения: %1").arg(QString::fromUtf8(e.what())));
    }
}

void MainWindow::editContact(std::optional<ContactId> id) {
    try {
        ContactData initial;
        if (id) initial = book_.get(*id).data;
        ContactDialog dialog(id ? &initial : nullptr, this);
        while (dialog.exec() == QDialog::Accepted) {
            try {
                if (id) book_.update(*id, dialog.data());
                else id = book_.add(dialog.data());
            } catch (const std::exception& e) {
                QMessageBox::warning(this, tr("Ошибка сохранения"), QString::fromUtf8(e.what()));
                continue;
            }
            reload(id);
            break;
        }
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Ошибка чтения"), QString::fromUtf8(e.what()));
        reload();
    }
}

void MainWindow::deleteSelected() {
    const auto id = selectedId();
    if (!id) return;
    QMessageBox question(QMessageBox::Question, tr("Удаление контакта"),
                         tr("Удалить контакт № %1 и все его телефоны?").arg(*id),
                         QMessageBox::Yes | QMessageBox::No, this);
    question.button(QMessageBox::Yes)->setText(tr("Удалить"));
    question.button(QMessageBox::No)->setText(tr("Отмена"));
    question.setDefaultButton(QMessageBox::No);
    if (question.exec() != QMessageBox::Yes) return;
    try { book_.remove(*id); }
    catch (const std::exception& e) { QMessageBox::warning(this, tr("Ошибка удаления"), QString::fromUtf8(e.what())); }
    reload();
}
