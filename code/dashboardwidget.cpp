#include "dashboardwidget.h"
#include "datamanager.h"
#include "transactiondialog.h"
#include "utils.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QPushButton>
#include <QHeaderView>
#include <QMessageBox>
#include <QFont>
#include <QComboBox>
#include <QLineEdit>
#include <algorithm>

// ── Вспомогательная карточка ─────────────────────────────────────────────────
static QGroupBox* makeSummaryCard(const QString& title, QLabel*& valueLabel,
                                  const QString& color)
{
    auto* box = new QGroupBox(title);
    box->setStyleSheet(QString(
                           "QGroupBox { border: 2px solid %1; border-radius: 8px; padding: 8px; font-weight: bold; }"
                           "QGroupBox::title { color: %1; }").arg(color));
    valueLabel = new QLabel("0,00 руб.");
    QFont f = valueLabel->font();
    f.setPointSize(16); f.setBold(true);
    valueLabel->setFont(f);
    valueLabel->setAlignment(Qt::AlignCenter);
    valueLabel->setStyleSheet(QString("color: %1;").arg(color));
    auto* lay = new QVBoxLayout(box);
    lay->addWidget(valueLabel);
    return box;
}

// ── Конструктор ──────────────────────────────────────────────────────────────
DashboardWidget::DashboardWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
    connect(DataManager::instance(), &DataManager::dataChanged,
            this, &DashboardWidget::refresh);
    refresh();
}

void DashboardWidget::setupUi()
{
    // ── Карточки ─────────────────────────────────────────────────────────────
    auto* incomeCard   = makeSummaryCard("Доходы (месяц)",       m_incomeLabel,  "#388E3C");
    auto* expenseCard  = makeSummaryCard("Расходы (месяц)",      m_expenseLabel, "#D32F2F");
    auto* balanceCard  = makeSummaryCard("Остаток (месяц)",      m_balanceLabel, "#1565C0");
    auto* savingsCard  = makeSummaryCard("Свободные сбережения", m_savingsLabel, "#6A1B9A");

    auto* cardsLayout = new QHBoxLayout;
    cardsLayout->addWidget(incomeCard);
    cardsLayout->addWidget(expenseCard);
    cardsLayout->addWidget(balanceCard);
    cardsLayout->addWidget(savingsCard);

    // ── Плановая строка ───────────────────────────────────────────────────────
    m_plannerLabel = new QLabel(this);
    m_plannerLabel->setWordWrap(true);
    m_plannerLabel->setStyleSheet(
        "background: #FFF9C4; border: 1px solid #F9A825; border-radius: 6px; padding: 6px;");

    // ── Панель фильтров / сортировки ─────────────────────────────────────────
    m_sortCombo = new QComboBox(this);
    m_sortCombo->addItem("Сортировка: по дате ↓",   0);
    m_sortCombo->addItem("Сортировка: по дате ↑",   1);
    m_sortCombo->addItem("Сортировка: по сумме ↓",  2);
    m_sortCombo->addItem("Сортировка: по сумме ↑",  3);
    m_sortCombo->addItem("Сортировка: по категории",4);

    m_typeFilter = new QComboBox(this);
    m_typeFilter->addItem("Все операции", 0);
    m_typeFilter->addItem("Только доходы", 1);
    m_typeFilter->addItem("Только расходы", 2);

    m_catFilter = new QComboBox(this);
    m_catFilter->addItem("Все категории", -1);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("🔍 Поиск по описанию...");
    m_searchEdit->setFixedWidth(200);

    m_recurringFilter = new QComboBox(this);
    m_recurringFilter->addItem("Все",           0);
    m_recurringFilter->addItem("Только регулярные", 1);
    m_recurringFilter->addItem("Только разовые",    2);
    connect(m_recurringFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DashboardWidget::applyFilters);

    connect(m_sortCombo,  QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DashboardWidget::applyFilters);
    connect(m_typeFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DashboardWidget::applyFilters);
    connect(m_catFilter,  QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DashboardWidget::applyFilters);
    connect(m_searchEdit, &QLineEdit::textChanged,
            this, &DashboardWidget::applyFilters);

    auto* filterLayout = new QHBoxLayout;
    filterLayout->addWidget(m_sortCombo);
    filterLayout->addWidget(m_typeFilter);
    filterLayout->addWidget(m_catFilter);
    filterLayout->addWidget(m_recurringFilter);
    filterLayout->addWidget(m_searchEdit);
    filterLayout->addStretch();

    // ── Таблица ───────────────────────────────────────────────────────────────
    m_table = new QTableWidget(this);
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels(
        {"Дата", "Сумма", "Категория", "Описание", "Тип", "Регулярный"});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setSortingEnabled(false); // сортируем вручную

    // ── Кнопки ────────────────────────────────────────────────────────────────
    m_addBtn    = new QPushButton("➕ Добавить", this);
    m_editBtn   = new QPushButton("✏ Изменить",  this);
    m_deleteBtn = new QPushButton("🗑 Удалить",   this);
    m_editBtn->setEnabled(false);
    m_deleteBtn->setEnabled(false);

    connect(m_addBtn,    &QPushButton::clicked, this, &DashboardWidget::addTransaction);
    connect(m_editBtn,   &QPushButton::clicked, this, &DashboardWidget::editTransaction);
    connect(m_deleteBtn, &QPushButton::clicked, this, &DashboardWidget::deleteTransaction);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]{
        bool sel = !m_table->selectedItems().isEmpty();
        m_editBtn->setEnabled(sel);
        m_deleteBtn->setEnabled(sel);
    });

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addWidget(m_addBtn);
    btnLayout->addWidget(m_editBtn);
    btnLayout->addWidget(m_deleteBtn);
    btnLayout->addStretch();

    auto* tableGroup = new QGroupBox("Операции", this);
    auto* tgLay = new QVBoxLayout(tableGroup);
    tgLay->addLayout(btnLayout);
    tgLay->addLayout(filterLayout);
    tgLay->addWidget(m_table);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addLayout(cardsLayout);
    layout->addWidget(m_plannerLabel);
    layout->addWidget(tableGroup);
}

// ── refresh ───────────────────────────────────────────────────────────────────
void DashboardWidget::refresh()
{
    refreshSummary();
    // Пересобираем список категорий в фильтре
    int savedCat = m_catFilter->currentData().toInt();
    m_catFilter->blockSignals(true);
    m_catFilter->clear();
    m_catFilter->addItem("Все категории", -1);
    for (const auto& c : DataManager::instance()->categories())
        m_catFilter->addItem(c.name, c.id);
    // Восстанавливаем выбор
    for (int i = 0; i < m_catFilter->count(); ++i)
        if (m_catFilter->itemData(i).toInt() == savedCat)
        { m_catFilter->setCurrentIndex(i); break; }
    m_catFilter->blockSignals(false);

    refreshTable();
}

void DashboardWidget::refreshSummary()
{
    auto* dm = DataManager::instance();
    QDate today = QDate::currentDate();
    double income  = dm->totalIncome (today.year(), today.month());
    double expense = dm->totalExpense(today.year(), today.month());
    double balance = income - expense;

    auto fmt = [](double v){ return formatMoney(v, 2) + " руб."; };
    m_incomeLabel ->setText(fmt(income));
    m_expenseLabel->setText(fmt(expense));
    m_balanceLabel->setText(fmt(balance));
    m_balanceLabel->setStyleSheet(
        balance >= 0 ? "color: #1565C0; font-size: 16px; font-weight: bold;"
                     : "color: #D32F2F; font-size: 16px; font-weight: bold;");

    double free = dm->freeSavings();
    m_savingsLabel->setText(fmt(free));
    m_savingsLabel->setStyleSheet(
        free >= 0 ? "color: #6A1B9A; font-size: 16px; font-weight: bold;"
                  : "color: #D32F2F; font-size: 16px; font-weight: bold;");

    double recurringTotal = 0;
    for (const auto& t : dm->transactions())
        if (t.isRecurring) recurringTotal += t.amount;
    double projected = dm->avgMonthlyIncome(3) - dm->avgMonthlyExpense(3);

    m_plannerLabel->setText(
        QString("📅 Плановый остаток на месяц: <b>%1</b>   "
                "| Регулярные платежи: <b>%2</b>   "
                "| Среднемесячный прогноз (3 мес.): <b>%3</b>")
            .arg(fmt(income - expense - recurringTotal))
            .arg(fmt(recurringTotal))
            .arg(fmt(projected)));
}

void DashboardWidget::refreshTable()
{
    auto* dm = DataManager::instance();
    QVector<Transaction> list = dm->transactions();

    // ── Фильтрация ────────────────────────────────────────────────────────────
    int     typeMode      = m_typeFilter->currentData().toInt();
    int     catMode       = m_catFilter->currentData().toInt();
    int     recurringMode = m_recurringFilter->currentData().toInt();
    QString searchTxt     = m_searchEdit->text().trimmed().toLower();

    list.erase(std::remove_if(list.begin(), list.end(), [&](const Transaction& t) {
                   auto* cat = dm->findCategory(t.categoryId);
                   if (typeMode == 1 && !(cat && cat->isIncome))       return true;
                   if (typeMode == 2 &&  (cat && cat->isIncome))       return true;
                   if (catMode != -1 && t.categoryId != catMode)       return true;
                   if (recurringMode == 1 && !t.isRecurring)           return true;
                   if (recurringMode == 2 &&  t.isRecurring)           return true;
                   if (!searchTxt.isEmpty() &&
                       !t.description.toLower().contains(searchTxt))   return true;
                   return false;
               }), list.end());

    // ── Сортировка ────────────────────────────────────────────────────────────
    int sortMode = m_sortCombo->currentData().toInt();
    std::sort(list.begin(), list.end(), [&](const Transaction& a, const Transaction& b){
        switch (sortMode) {
        case 0: return a.date > b.date;
        case 1: return a.date < b.date;
        case 2: return a.amount > b.amount;
        case 3: return a.amount < b.amount;
        case 4: {
            auto* ca = dm->findCategory(a.categoryId);
            auto* cb = dm->findCategory(b.categoryId);
            QString na = ca ? ca->name : "";
            QString nb = cb ? cb->name : "";
            return na < nb;
        }
        default: return a.date > b.date;
        }
    });

    // ── Заполнение таблицы ────────────────────────────────────────────────────
    m_table->setRowCount(list.size());

    for (int row = 0; row < list.size(); ++row) {
        const auto& t = list[row];
        auto* cat = dm->findCategory(t.categoryId);

        // Нормализуем цвет фона через HSL:
        QColor catBg;
        if (cat) {
            QColor hsl = cat->color.toHsl();
            int h = hsl.hslHue();
            int s = qMin(hsl.hslSaturation(), 220); // не слишком серый
            int l = 210; // фиксированная светлота (~82%)
            catBg = QColor::fromHsl(h >= 0 ? h : 0, s, l);
        } else {
            catBg = QColor(225, 225, 225);
        }

        auto makeItem = [&](const QString& text, bool colorCatCell = false) {
            auto* item = new QTableWidgetItem(text);
            item->setData(Qt::UserRole, t.id);
            if (colorCatCell) {
                item->setBackground(catBg);
                item->setForeground(QColor(Qt::black));
            }
            return item;
        };

        m_table->setItem(row, 0, makeItem(t.date.toString("dd.MM.yyyy")));
        m_table->setItem(row, 1, makeItem(formatMoney(t.amount, 2)));
        m_table->setItem(row, 2, makeItem(cat ? cat->name : "—", true));
        m_table->setItem(row, 3, makeItem(t.description));
        m_table->setItem(row, 4, makeItem(cat ? (cat->isIncome ? "Доход" : "Расход") : "—"));
        m_table->setItem(row, 5, makeItem(t.isRecurring ? "✔" : ""));
    }
}

// ── Слоты кнопок ─────────────────────────────────────────────────────────────
void DashboardWidget::applyFilters() { refreshTable(); }

void DashboardWidget::addTransaction()
{
    TransactionDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted)
        DataManager::instance()->addTransaction(dlg.transaction());
}

void DashboardWidget::editTransaction()
{
    auto selected = m_table->selectedItems();
    if (selected.isEmpty()) return;
    int id = selected.first()->data(Qt::UserRole).toInt();
    for (const auto& t : DataManager::instance()->transactions()) {
        if (t.id == id) {
            TransactionDialog dlg(t, this);
            if (dlg.exec() == QDialog::Accepted)
                DataManager::instance()->updateTransaction(dlg.transaction());
            return;
        }
    }
}

void DashboardWidget::deleteTransaction()
{
    auto selected = m_table->selectedItems();
    if (selected.isEmpty()) return;
    int id = selected.first()->data(Qt::UserRole).toInt();
    if (QMessageBox::question(this, "Удалить операцию",
                              "Удалить выбранную операцию?") == QMessageBox::Yes)
        DataManager::instance()->deleteTransaction(id);
}
