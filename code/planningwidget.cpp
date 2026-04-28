#include "planningwidget.h"
#include "datamanager.h"
#include "utils.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QGroupBox>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QSplitter>

PlanningWidget::PlanningWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
    connect(DataManager::instance(), &DataManager::dataChanged,
            this, &PlanningWidget::refresh);
    refresh();
}

void PlanningWidget::setupUi()
{
    // ── Бюджеты по категориям ────────────────────────────────────────────────
    m_budgetContainer = new QWidget;
    m_budgetLayout    = new QVBoxLayout(m_budgetContainer);
    m_budgetLayout->setSpacing(6);
    m_budgetLayout->addStretch();

    auto* budgetScroll = new QScrollArea;
    budgetScroll->setWidget(m_budgetContainer);
    budgetScroll->setWidgetResizable(true);

    auto* budgetGroup = new QGroupBox("Бюджет по категориям (текущий месяц)");
    auto* bgLay = new QVBoxLayout(budgetGroup);
    bgLay->addWidget(budgetScroll);

    // ── Цели накоплений ──────────────────────────────────────────────────────
    m_goalContainer = new QWidget;
    m_goalLayout    = new QVBoxLayout(m_goalContainer);
    m_goalLayout->setSpacing(8);
    m_goalLayout->addStretch();

    auto* goalScroll = new QScrollArea;
    goalScroll->setWidget(m_goalContainer);
    goalScroll->setWidgetResizable(true);

    auto* addGoalBtn = new QPushButton("➕ Новая цель");
    connect(addGoalBtn, &QPushButton::clicked, this, &PlanningWidget::addGoal);

    auto* goalGroup = new QGroupBox("Финансовые цели");
    auto* ggLay = new QVBoxLayout(goalGroup);
    ggLay->addWidget(addGoalBtn);
    ggLay->addWidget(goalScroll);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(budgetGroup);
    splitter->addWidget(goalGroup);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter);
}

void PlanningWidget::refresh()
{
    refreshBudgets();
    refreshGoals();
}

void PlanningWidget::refreshBudgets()
{
    while (m_budgetLayout->count() > 1) {
        auto* item = m_budgetLayout->takeAt(0);
        if (item->widget()) delete item->widget();
        delete item;
    }

    auto* dm = DataManager::instance();
    QDate today = QDate::currentDate();
    int y = today.year(), mo = today.month();

    bool hasLimits = false;

    // Построим карту: корневые -> список дочерних
    QMap<int, QVector<Category>> childrenMap;
    QVector<Category> roots;
    for (const auto& cat : dm->categories()) {
        if (cat.parentId == -1) roots.append(cat);
        else childrenMap[cat.parentId].append(cat);
    }

    // Сначала корневые
    for (const auto& cat : roots) {
        if (cat.isIncome || cat.monthlyBudget <= 0) {
            // Но всё равно покажем информацию о лимитах подкатегорий рядом
            // (если у корня нет лимита, он не считается "hasLimits")
        } else {
            hasLimits = true;
        }

        // Для корневых — показываем только расходы/доходы самой категории (без подкатегорий)
        double usedRoot  = dm->budgetUsed(cat.id, y, mo);
        double limitRoot = cat.monthlyBudget;
        int    percentRoot = (limitRoot > 0) ? qMin(100, int(usedRoot / limitRoot * 100)) : 0;

        // Сумма лимитов подкатегорий и потрачено по ним (отдельно)
        double childLimitSum = dm->childrenBudgetSum(cat.id);
        double childUsedSum = 0;
        for (const auto& ch : childrenMap.value(cat.id)) {
            childUsedSum += dm->budgetUsed(ch.id, y, mo);
        }

        // Отступ для подкатегорий (корневые — без отступа)
        bool isChild = false;

        auto* row = new QWidget;
        auto* rowLay = new QHBoxLayout(row);
        rowLay->setContentsMargins(isChild ? 24 : 4, 2, 4, 2);
        rowLay->setSpacing(8);

        QPixmap px(12, 12); px.fill(cat.color);
        auto* colorLbl = new QLabel;
        colorLbl->setPixmap(px);
        colorLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

        // Название: для подкатегорий добавляем значок
        QString nameText = cat.name;
        auto* nameLbl = new QLabel(nameText);
        nameLbl->setFixedWidth(160);
        nameLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

        auto* bar = new QProgressBar;
        bar->setRange(0, 100);
        bar->setValue(percentRoot);
        bar->setTextVisible(false);
        bar->setFixedHeight(20);
        QString barColor;
        if (percentRoot >= 100)      barColor = "#D32F2F";
        else if (percentRoot >= 80)  barColor = "#FF8F00";
        else                         barColor = cat.color.name();
        bar->setStyleSheet(QString(
                               "QProgressBar { border: 1px solid #bbb; border-radius: 4px; background: #f0f0f0; }"
                               "QProgressBar::chunk { background: %1; border-radius: 3px; }").arg(barColor));

        // Для корневых пишем пометку что показаны только собственные расходы; подкатегории отображаются отдельно
        QString infoText = QString("%1 / %2 руб.  (%3%)")
                               .arg(usedRoot,  0, 'f', 0)
                               .arg(limitRoot, 0, 'f', 0)
                               .arg(percentRoot);
        if (childLimitSum > 0)
            infoText += QString("  [+ лимит подкат.: %1]").arg(childLimitSum, 0, 'f', 0);

        auto* infoLbl = new QLabel(infoText);
        infoLbl->setFixedWidth(320);
        infoLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        infoLbl->setStyleSheet(percentRoot >= 100 ? "color: #D32F2F; font-weight: bold;"
                                                  : "color: #333;");

        rowLay->addWidget(colorLbl);
        rowLay->addWidget(nameLbl);
        rowLay->addWidget(bar, 1);
        rowLay->addWidget(infoLbl);

        m_budgetLayout->insertWidget(m_budgetLayout->count() - 1, row);

        // Теперь добавим строки для дочерних категорий (если есть)
        for (const auto& ch : childrenMap.value(cat.id)) {
            if (ch.isIncome || ch.monthlyBudget <= 0) {
                // если лимит не задан — всё равно показываем
            } else {
                hasLimits = true;
            }
            double usedCh = dm->budgetUsed(ch.id, y, mo);
            double limitCh = ch.monthlyBudget;
            int percentCh = (limitCh > 0) ? qMin(100, int(usedCh / limitCh * 100)) : 0;

            auto* crow = new QWidget;
            auto* crowLay = new QHBoxLayout(crow);
            crowLay->setContentsMargins(24, 2, 4, 2);
            crowLay->setSpacing(8);

            QPixmap cpx(12, 12); cpx.fill(ch.color);
            auto* ccolorLbl = new QLabel;
            ccolorLbl->setPixmap(cpx);
            ccolorLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

            QString cnameText = QString("↳ %1").arg(ch.name);
            auto* cnameLbl = new QLabel(cnameText);
            cnameLbl->setFixedWidth(160);
            cnameLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
            cnameLbl->setStyleSheet("color: #555; font-size: 12px;");

            auto* cbar = new QProgressBar;
            cbar->setRange(0, 100);
            cbar->setValue(percentCh);
            cbar->setTextVisible(false);
            cbar->setFixedHeight(14);
            QString cbarColor;
            if (percentCh >= 100)      cbarColor = "#D32F2F";
            else if (percentCh >= 80)  cbarColor = "#FF8F00";
            else                       cbarColor = ch.color.name();
            cbar->setStyleSheet(QString(
                                    "QProgressBar { border: 1px solid #bbb; border-radius: 4px; background: #f0f0f0; }"
                                    "QProgressBar::chunk { background: %1; border-radius: 3px; }").arg(cbarColor));

            QString cinfoText = QString("%1 / %2 руб.  (%3%)")
                                    .arg(usedCh,  0, 'f', 0)
                                    .arg(limitCh, 0, 'f', 0)
                                    .arg(percentCh);

            auto* cinfoLbl = new QLabel(cinfoText);
            cinfoLbl->setFixedWidth(320);
            cinfoLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
            cinfoLbl->setStyleSheet(percentCh >= 100 ? "color: #D32F2F; font-weight: bold;"
                                                     : "color: #666; font-size: 12px;");

            crowLay->addWidget(ccolorLbl);
            crowLay->addWidget(cnameLbl);
            crowLay->addWidget(cbar, 1);
            crowLay->addWidget(cinfoLbl);

            m_budgetLayout->insertWidget(m_budgetLayout->count() - 1, crow);
        }
    }

    if (!hasLimits) {
        auto* hint = new QLabel("Лимиты не заданы. Задайте их в редакторе категорий.");
        hint->setStyleSheet("color: grey; font-style: italic;");
        m_budgetLayout->insertWidget(0, hint);
    }
}

void PlanningWidget::refreshGoals()
{
    while (m_goalLayout->count() > 1) {
        auto* item = m_goalLayout->takeAt(0);
        if (item->widget()) delete item->widget();
        delete item;
    }

    auto* dm = DataManager::instance();
    for (const auto& g : dm->goals()) {
        int percent = g.targetAmount > 0
                          ? qMin(100, int(g.currentAmount / g.targetAmount * 100))
                          : 0;

        // Расчёт нужной суммы в месяц
        QDate today = QDate::currentDate();
        int months = static_cast<int>(today.daysTo(g.deadline) / 30.4375);
        double monthlyNeeded = (months > 0)
                                   ? (g.targetAmount - g.currentAmount) / months
                                   : 0;

        auto* card = new QGroupBox(g.name);
        auto* cardLay = new QVBoxLayout(card);

        auto* bar = new QProgressBar;
        bar->setRange(0, 100);
        bar->setValue(percent);
        bar->setFormat(QString("%L1 / %L2 руб.  (%p%)")
                           .arg(g.currentAmount, 0, 'f', 0)
                           .arg(g.targetAmount,  0, 'f', 0));
        if (percent >= 100)
            bar->setStyleSheet("QProgressBar::chunk { background: #388E3C; }");

        QString info;
        if (months > 0)
            info = QString("Срок: %1  |  Нужно откладывать: %2 руб./мес.")
                       .arg(g.deadline.toString("dd.MM.yyyy"))
                       .arg(monthlyNeeded, 0, 'f', 2);
        else if (months == 0)
            info = "Срок истекает в этом месяце!";
        else
            info = "Срок истёк";

        auto* infoLbl = new QLabel(info);
        infoLbl->setStyleSheet("color: #555;");

        auto* btnRow = new QHBoxLayout;
        auto* depositBtn = new QPushButton("💰 Пополнить");
        auto* editBtn    = new QPushButton("✏ Изменить");
        auto* deleteBtn  = new QPushButton("🗑 Удалить");
        depositBtn->setStyleSheet("QPushButton { background: #E8F5E9; border: 1px solid #A5D6A7;"
                                  " border-radius: 4px; padding: 3px 8px; }"
                                  "QPushButton:hover { background: #C8E6C9; }");
        int goalId = g.id;
        connect(depositBtn, &QPushButton::clicked, this, [this, goalId]{ depositToGoalById(goalId); });
        connect(editBtn,    &QPushButton::clicked, this, [this, goalId]{ editGoalById(goalId); });
        connect(deleteBtn,  &QPushButton::clicked, this, [this, goalId]{ deleteGoalById(goalId); });
        btnRow->addWidget(depositBtn);
        btnRow->addWidget(editBtn);
        btnRow->addWidget(deleteBtn);
        btnRow->addStretch();

        cardLay->addWidget(bar);
        cardLay->addWidget(infoLbl);
        cardLay->addLayout(btnRow);

        m_goalLayout->insertWidget(m_goalLayout->count() - 1, card);
    }
    if (dm->goals().isEmpty()) {
        auto* hint = new QLabel("Целей нет. Нажмите «Новая цель», чтобы создать.");
        hint->setStyleSheet("color: grey; font-style: italic;");
        m_goalLayout->insertWidget(0, hint);
    }
}

// --- Реализации слотов и вспомогательных методов для PlanningWidget ---

static SavingsGoal execGoalDialog(QWidget* parent, const SavingsGoal& initial = {})
{
    QDialog dlg(parent);
    dlg.setWindowTitle(initial.id == 0 ? "Новая цель" : "Изменить цель");
    dlg.setMinimumWidth(340);

    auto* form = new QFormLayout;
    auto* nameEdit = new QLineEdit(initial.name);
    auto* targetSpin = new QDoubleSpinBox;
    targetSpin->setRange(1, 1e9); targetSpin->setDecimals(2);
    targetSpin->setSuffix(" руб."); targetSpin->setValue(initial.targetAmount);
    auto* currentSpin = new QDoubleSpinBox;
    currentSpin->setRange(0, 1e9); currentSpin->setDecimals(2);
    currentSpin->setSuffix(" руб."); currentSpin->setValue(initial.currentAmount);
    auto* deadlineEdit = new QDateEdit(
        initial.deadline.isValid() ? initial.deadline : QDate::currentDate().addYears(1));
    deadlineEdit->setCalendarPopup(true);
    deadlineEdit->setDisplayFormat("dd.MM.yyyy");

    form->addRow("Название:",         nameEdit);
    form->addRow("Целевая сумма:",     targetSpin);
    form->addRow("Уже накоплено:",     currentSpin);
    form->addRow("Срок:",              deadlineEdit);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(form);
    lay->addWidget(buttons);

    SavingsGoal result = initial;
    if (dlg.exec() == QDialog::Accepted) {
        result.name          = nameEdit->text().trimmed();
        result.targetAmount  = targetSpin->value();
        result.currentAmount = currentSpin->value();
        result.deadline      = deadlineEdit->date();
    } else {
        result.id = -999; // признак отмены
    }
    return result;
}

void PlanningWidget::addGoal()
{
    auto g = execGoalDialog(this);
    if (g.id == -999 || g.name.isEmpty()) return;
    DataManager::instance()->addGoal(g);
}

void PlanningWidget::editGoal()
{
    // Этот слот не используется напрямую в UI (мы используем editGoalById),
    // но moc ожидает реализацию, поэтому оставляем пустой оболочкой.
    // Если хотите — можно открыть диалог редактирования для выбранной цели.
}

void PlanningWidget::deleteGoal()
{
    // Аналогично editGoal — оболочка для совместимости с moc.
}

void PlanningWidget::editGoalById(int id)
{
    auto* dm = DataManager::instance();
    for (const auto& g : dm->goals()) {
        if (g.id == id) {
            auto updated = execGoalDialog(this, g);
            if (updated.id != -999 && !updated.name.isEmpty()) {
                updated.id = id;
                dm->updateGoal(updated);
            }
            return;
        }
    }
}

void PlanningWidget::deleteGoalById(int id)
{
    auto ans = QMessageBox::question(this, "Удалить цель", "Удалить эту финансовую цель?");
    if (ans == QMessageBox::Yes)
        DataManager::instance()->deleteGoal(id);
}

void PlanningWidget::depositToGoalById(int id)
{
    auto* dm = DataManager::instance();
    const SavingsGoal* found = nullptr;
    for (const auto& g : dm->goals())
        if (g.id == id) { found = &g; break; }
    if (!found) return;

    // Текущие свободные сбережения = доходы - расходы за всё время
    QDate today = QDate::currentDate();
    double totalInc = dm->totalIncome (QDate(2000,1,1), today);
    double totalExp = dm->totalExpense(QDate(2000,1,1), today);
    double savings  = totalInc - totalExp;

    // Сколько уже распределено по другим целям
    double allocated = 0;
    for (const auto& g : dm->goals())
        allocated += g.currentAmount;
    double available = qMax(0.0, savings - allocated + found->currentAmount);

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Пополнить «%1»").arg(found->name));
    dlg.setMinimumWidth(360);

    auto* form = new QFormLayout;

    auto* availLbl = new QLabel(QString("<b>%1 руб.</b>").arg(available, 0, 'f', 2));
    availLbl->setStyleSheet("color: #1565C0;");
    form->addRow("Доступно сбережений:", availLbl);

    auto* curLbl = new QLabel(QString("%1 руб.").arg(found->currentAmount, 0, 'f', 2));
    form->addRow("Уже накоплено:", curLbl);

    auto* remainLbl = new QLabel(
        QString("%1 руб.").arg(qMax(0.0, found->targetAmount - found->currentAmount), 0, 'f', 2));
    form->addRow("Осталось до цели:", remainLbl);

    auto* amountSpin = new QDoubleSpinBox;
    amountSpin->setRange(0.01, qMax(available, 0.01));
    amountSpin->setDecimals(2);
    amountSpin->setSuffix(" руб.");
    amountSpin->setValue(qMin(available, found->targetAmount - found->currentAmount));
    form->addRow("Сумма пополнения:", amountSpin);

    // Подсказка: итог после пополнения
    auto* afterLbl = new QLabel;
    afterLbl->setStyleSheet("color: #388E3C; font-style: italic;");
    form->addRow("Станет накоплено:", afterLbl);

    auto updateAfter = [&]{
        double after = found->currentAmount + amountSpin->value();
        afterLbl->setText(QString("%1 руб.  (%2%)")
                              .arg(after, 0, 'f', 2)
                              .arg(found->targetAmount > 0
                                       ? int(after / found->targetAmount * 100) : 0));
    };
    updateAfter();
    QObject::connect(amountSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                     &dlg, [&](double){ updateAfter(); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(form);
    lay->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted) return;

    // Обновляем цель
    for (const auto& g : dm->goals()) {
        if (g.id == id) {
            SavingsGoal updated = g;
            updated.currentAmount += amountSpin->value();
            updated.currentAmount = qMin(updated.currentAmount, updated.targetAmount);
            dm->updateGoal(updated);
            break;
        }
    }
}
