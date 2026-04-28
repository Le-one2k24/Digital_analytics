#include "transactiondialog.h"
#include "datamanager.h"

#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDialogButtonBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>
#include <QSpinBox>

TransactionDialog::TransactionDialog(QWidget* parent)
    : QDialog(parent)
{
    m_editMode = false;
    setupUi();
    m_dateEdit->setDate(QDate::currentDate());
}

TransactionDialog::TransactionDialog(const Transaction& t, QWidget* parent)
    : QDialog(parent)
{
    m_editMode = true;
    setupUi();
    setTransaction(t);
}

void TransactionDialog::setupUi()
{
    setWindowTitle(m_editMode ? "Редактировать операцию" : "Добавить операцию");
    setMinimumWidth(420);

    auto* form = new QFormLayout;

    m_dateEdit = new QDateEdit(this);
    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat("dd.MM.yyyy");
    form->addRow("Дата:", m_dateEdit);

    m_amountEdit = new QDoubleSpinBox(this);
    m_amountEdit->setRange(0.01, 1e9);
    m_amountEdit->setDecimals(2);
    m_amountEdit->setSuffix(" руб.");
    m_amountEdit->setValue(0.0);
    form->addRow("Сумма:", m_amountEdit);

    m_categoryBox = new QComboBox(this);
    populateCategories();
    form->addRow("Категория:", m_categoryBox);

    m_descEdit = new QLineEdit(this);
    m_descEdit->setPlaceholderText("Необязательно");
    form->addRow("Описание:", m_descEdit);

    m_recurringBox = new QCheckBox("Регулярный платёж (подписка)", this);
    form->addRow("", m_recurringBox);

    // --- Новая секция: правила повторения ---
    m_recurBox = new QComboBox(this);
    m_recurBox->addItem("Нет", static_cast<int>(RecNone));
    m_recurBox->addItem("Ежемесячно", static_cast<int>(RecMonthly));
    m_recurBox->addItem("Раз в 3 месяца", static_cast<int>(RecEvery3Months));
    m_recurBox->addItem("Ежегодно", static_cast<int>(RecYearly));
    m_recurBox->addItem("Пользовательский (дни)", static_cast<int>(RecCustomDays));
    form->addRow("Повторять:", m_recurBox);

    m_recurDays = new QSpinBox(this);
    m_recurDays->setRange(1, 3650);
    m_recurDays->setSuffix(" дн.");
    m_recurDays->setValue(30);
    m_recurDays->setVisible(false);
    form->addRow("Каждые (дней):", m_recurDays);

    m_recurEnd = new QDateEdit(this);
    m_recurEnd->setCalendarPopup(true);
    m_recurEnd->setDisplayFormat("dd.MM.yyyy");
    m_recurEnd->setDate(QDate::currentDate().addYears(1));
    m_recurEnd->setVisible(false);
    form->addRow("До даты (опционально):", m_recurEnd);

    m_budgetWarn = new QLabel(this);
    m_budgetWarn->setStyleSheet("color: #e65100; font-weight: bold;");
    m_budgetWarn->setWordWrap(true);
    m_budgetWarn->hide();
    form->addRow("", m_budgetWarn);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &TransactionDialog::validate);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // Сигналы для обновления предупреждения
    connect(m_amountEdit, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &TransactionDialog::onCategoryChanged);
    connect(m_categoryBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &TransactionDialog::onCategoryChanged);
    connect(m_dateEdit, &QDateEdit::dateChanged, this, &TransactionDialog::onCategoryChanged);
    connect(m_recurBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [&](int idx){
        int val = m_recurBox->currentData().toInt();
        bool custom = (val == static_cast<int>(RecCustomDays));
        m_recurDays->setVisible(custom);
        m_recurEnd->setVisible(true); // всегда показываем возможность окончания
    });

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(buttons);
}

void TransactionDialog::populateCategories()
{
    m_categoryBox->clear();
    auto* dm = DataManager::instance();
    const auto& cats = dm->categories();

    // Собираем корневые категории, затем сразу за каждой — её дочерние
    for (const auto& parent : cats) {
        if (parent.parentId != -1) continue;
        QString prefix = parent.isIncome ? "➕ " : "➖ ";
        m_categoryBox->addItem(prefix + parent.name, parent.id);

        for (const auto& child : cats) {
            if (child.parentId != parent.id) continue;
            QString childPrefix = child.isIncome ? "  ↳ ➕ " : "  ↳ ➖ ";
            m_categoryBox->addItem(childPrefix + child.name, child.id);
        }
    }
}

void TransactionDialog::setTransaction(const Transaction& t)
{
    m_transaction = t;
    m_dateEdit->setDate(t.date);
    m_amountEdit->setValue(t.amount);
    m_descEdit->setText(t.description);
    m_recurringBox->setChecked(t.isRecurring);

    // recurrence fields
    m_recurBox->setCurrentIndex(0);
    for (int i = 0; i < m_recurBox->count(); ++i) {
        if (m_recurBox->itemData(i).toInt() == static_cast<int>(t.recurrenceType)) {
            m_recurBox->setCurrentIndex(i);
            break;
        }
    }
    m_recurDays->setValue(t.recurrenceDays > 0 ? t.recurrenceDays : 30);
    if (t.recurrenceEnd.isValid()) m_recurEnd->setDate(t.recurrenceEnd);

    for (int i = 0; i < m_categoryBox->count(); ++i) {
        if (m_categoryBox->itemData(i).toInt() == t.categoryId) {
            m_categoryBox->setCurrentIndex(i);
            break;
        }
    }
}

void TransactionDialog::onCategoryChanged()
{
    int catId = m_categoryBox->currentData().toInt();
    auto* cat = DataManager::instance()->findCategory(catId);
    if (!cat || cat->isIncome || cat->monthlyBudget <= 0) {
        m_budgetWarn->hide();
        return;
    }

    // Используем дату транзакции (может быть будущая)
    QDate target = m_dateEdit->date();
    double used = DataManager::instance()->budgetUsed(catId, target.year(), target.month());
    double newAmount = m_amountEdit->value();

    if (used + newAmount > cat->monthlyBudget) {
        m_budgetWarn->setText(QString(
                                  "⚠ Превышение лимита по категории «%1»!\n"
                                  "Месяц: %4\n"
                                  "Израсходовано: %2 / %3 руб.")
                                  .arg(cat->name)
                                  .arg(used + newAmount, 0, 'f', 2)
                                  .arg(cat->monthlyBudget, 0, 'f', 2)
                                  .arg(QDate(target.year(), target.month(), 1).toString("MM.yyyy")));
        m_budgetWarn->show();
    } else {
        m_budgetWarn->hide();
    }
}

void TransactionDialog::validate()
{
    if (m_amountEdit->value() <= 0) {
        QMessageBox::warning(this, "Ошибка", "Сумма должна быть больше нуля.");
        return;
    }
    if (m_categoryBox->currentIndex() < 0) {
        QMessageBox::warning(this, "Ошибка", "Выберите категорию.");
        return;
    }
    accept();
}

Transaction TransactionDialog::transaction() const
{
    Transaction t = m_transaction;
    t.date        = m_dateEdit->date();
    t.amount      = m_amountEdit->value();
    t.categoryId  = m_categoryBox->currentData().toInt();
    t.description = m_descEdit->text().trimmed();
    t.isRecurring = m_recurringBox->isChecked();

    // recurrence fields
    t.recurrenceType = static_cast<RecurrenceType>(m_recurBox->currentData().toInt());
    t.recurrenceDays = m_recurDays->value();
    if (m_recurEnd->date().isValid()) t.recurrenceEnd = m_recurEnd->date();
    t.recurrenceGenerateInstances = t.recurrenceType != RecNone;

    return t;
}
