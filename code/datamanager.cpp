#include "datamanager.h"

#include <QFile>
#include <QTextStream>
#include <QDate>
#include <algorithm>

DataManager* DataManager::m_instance = nullptr;

DataManager* DataManager::instance()
{
    if (!m_instance)
        m_instance = new DataManager();
    return m_instance;
}

DataManager::DataManager(QObject* parent)
    : QObject(parent)
{
    seedDefaultCategories();
    // При старте генерируем экземпляры регулярных транзакций до текущей даты
    processRecurringTransactions(QDate::currentDate());
}

void DataManager::seedDefaultCategories()
{
    // Доходы
    Category salary; salary.id = m_nextCatId++; salary.name = "Зарплата";
    salary.isIncome = true; salary.color = QColor("#4CAF50");
    m_categories.append(salary);

    Category freelance; freelance.id = m_nextCatId++; freelance.name = "Фриланс";
    freelance.isIncome = true; freelance.color = QColor("#81C784");
    m_categories.append(freelance);

    // Расходы — корневые
    Category food; food.id = m_nextCatId++; food.name = "Питание";
    food.isIncome = false; food.color = QColor("#FF7043");
    m_categories.append(food);

    Category transport; transport.id = m_nextCatId++; transport.name = "Транспорт";
    transport.isIncome = false; transport.color = QColor("#42A5F5");
    m_categories.append(transport);

    // Подкатегории транспорта
    Category gas; gas.id = m_nextCatId++; gas.name = "Бензин";
    gas.isIncome = false; gas.parentId = transport.id; gas.color = QColor("#90CAF9");
    m_categories.append(gas);

    Category taxi; taxi.id = m_nextCatId++; taxi.name = "Такси";
    taxi.isIncome = false; taxi.parentId = transport.id; taxi.color = QColor("#BBDEFB");
    m_categories.append(taxi);

    Category maintenance; maintenance.id = m_nextCatId++; maintenance.name = "Обслуживание";
    maintenance.isIncome = false; maintenance.parentId = transport.id; maintenance.color = QColor("#64B5F6");
    m_categories.append(maintenance);

    Category entertainment; entertainment.id = m_nextCatId++; entertainment.name = "Развлечения";
    entertainment.isIncome = false; entertainment.color = QColor("#AB47BC");
    m_categories.append(entertainment);

    Category utilities; utilities.id = m_nextCatId++; utilities.name = "ЖКХ";
    utilities.isIncome = false; utilities.color = QColor("#FFA726");
    m_categories.append(utilities);

    Category health; health.id = m_nextCatId++; health.name = "Здоровье";
    health.isIncome = false; health.color = QColor("#EF5350");
    m_categories.append(health);

    Category subscriptions; subscriptions.id = m_nextCatId++; subscriptions.name = "Подписки";
    subscriptions.isIncome = false; subscriptions.color = QColor("#26C6DA");
    m_categories.append(subscriptions);
}

// ─── Категории ───────────────────────────────────────────────────────────────

const QVector<Category>& DataManager::categories() const { return m_categories; }

Category* DataManager::findCategory(int id)
{
    for (auto& c : m_categories)
        if (c.id == id) return &c;
    return nullptr;
}

void DataManager::addCategory(Category cat)
{
    cat.id = m_nextCatId++;
    m_categories.append(cat);
    emit dataChanged();
}

void DataManager::updateCategory(const Category& cat)
{
    for (auto& c : m_categories)
        if (c.id == cat.id) { c = cat; break; }
    emit dataChanged();
}

void DataManager::deleteCategory(int id)
{
    m_categories.erase(
        std::remove_if(m_categories.begin(), m_categories.end(),
                       [id](const Category& c){ return c.id == id; }),
        m_categories.end());
    // Убираем ссылки на удалённую категорию в транзакциях
    for (auto& t : m_transactions)
        if (t.categoryId == id) t.categoryId = -1;
    emit dataChanged();
}

// ─── Транзакции ──────────────────────────────────────────────────────────────

const QVector<Transaction>& DataManager::transactions() const { return m_transactions; }

void DataManager::addTransaction(Transaction t)
{
    t.id = m_nextTransId++;
    m_transactions.append(t);

    // Если это исходная регулярная транзакция — сгенерировать экземпляры до текущей даты
    if (t.recurrenceType != RecNone && t.recurrenceGenerateInstances) {
        processRecurringTransactions(QDate::currentDate());
    }

    emit dataChanged();
}

void DataManager::updateTransaction(const Transaction& t)
{
    for (auto& tr : m_transactions)
        if (tr.id == t.id) { tr = t; break; }

    // Если обновлена регулярная транзакция — пересоздать экземпляры (простая стратегия: не удаляем старые, но не дублируем)
    if (t.recurrenceType != RecNone && t.recurrenceGenerateInstances) {
        processRecurringTransactions(QDate::currentDate());
    }

    emit dataChanged();
}

void DataManager::deleteTransaction(int id)
{
    m_transactions.erase(
        std::remove_if(m_transactions.begin(), m_transactions.end(),
                       [id](const Transaction& t){ return t.id == id; }),
        m_transactions.end());
    emit dataChanged();
}

// Генерация экземпляров регулярных транзакций
void DataManager::processRecurringTransactions(const QDate& upTo)
{
    if (upTo.isNull()) return;
    // Собираем исходные регулярные транзакции (те, у которых recurrenceType != RecNone и recurrenceGenerateInstances == true)
    QVector<Transaction> originals;
    for (const auto& t : m_transactions) {
        if (t.recurrenceType != RecNone && t.recurrenceGenerateInstances && t.recurringParentId == -1) {
            originals.append(t);
        }
    }

    // Для каждого исходного генерируем недостающие экземпляры
    for (const auto& orig : originals) {
        QDate cur = orig.date;
        // Начинаем с первой даты после исходной (если хотим включать исходную — она уже есть)
        // Генерируем до upTo (включительно) и до recurrenceEnd (если задан)
        auto withinEnd = [&](const QDate& d)->bool {
            if (orig.recurrenceEnd.isValid()) return d <= orig.recurrenceEnd && d <= upTo;
            return d <= upTo;
        };

        // Вычисняем шаг в днях/месяцах в зависимости от типа
        while (true) {
            // Вычисляем следующую дату
            QDate next;
            switch (orig.recurrenceType) {
            case RecMonthly:
                next = cur.addMonths(1);
                break;
            case RecEvery3Months:
                next = cur.addMonths(3);
                break;
            case RecYearly:
                next = cur.addYears(1);
                break;
            case RecCustomDays:
                if (orig.recurrenceDays <= 0) next = QDate(); else next = cur.addDays(orig.recurrenceDays);
                break;
            default:
                next = QDate();
            }
            if (!next.isValid()) break;
            if (!withinEnd(next)) break;

            // Проверяем, не существует ли уже транзакция с recurringParentId == orig.id и такой датой
            bool exists = false;
            for (const auto& t : m_transactions) {
                if (t.recurringParentId == orig.id && t.date == next &&
                    qFuzzyCompare(static_cast<double>(t.amount) + 1.0, static_cast<double>(orig.amount) + 1.0) &&
                    t.categoryId == orig.categoryId &&
                    t.description == orig.description) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                Transaction gen = orig;
                gen.id = m_nextTransId++;
                gen.date = next;
                gen.isRecurring = true;
                gen.recurringParentId = orig.id;
                // У экземпляра не оставляем правило генерации (чтобы не рекурсировать)
                gen.recurrenceType = RecNone;
                gen.recurrenceDays = 0;
                gen.recurrenceEnd = QDate();
                gen.recurrenceGenerateInstances = false;
                m_transactions.append(gen);
            }
            cur = next;
        }
    }
}

// ─── Цели ───────────────────────────────────────────────────────────────────

const QVector<SavingsGoal>& DataManager::goals() const { return m_goals; }

void DataManager::addGoal(SavingsGoal g)
{
    g.id = m_nextGoalId++;
    m_goals.append(g);
    emit dataChanged();
}

void DataManager::updateGoal(const SavingsGoal& g)
{
    for (auto& goal : m_goals)
        if (goal.id == g.id) { goal = g; break; }
    emit dataChanged();
}

void DataManager::deleteGoal(int id)
{
    m_goals.erase(
        std::remove_if(m_goals.begin(), m_goals.end(),
                       [id](const SavingsGoal& g){ return g.id == id; }),
        m_goals.end());
    emit dataChanged();
}

// ─── Аналитика ───────────────────────────────────────────────────────────────

double DataManager::totalIncome(int year, int month) const
{
    return totalIncome(QDate(year, month, 1), QDate(year, month, 1).addMonths(1).addDays(-1));
}

double DataManager::totalExpense(int year, int month) const
{
    return totalExpense(QDate(year, month, 1), QDate(year, month, 1).addMonths(1).addDays(-1));
}

double DataManager::totalIncome(const QDate& from, const QDate& to) const
{
    double sum = 0;
    for (const auto& t : m_transactions) {
        if (t.date < from || t.date > to) continue;
        const Category* c = const_cast<DataManager*>(this)->findCategory(t.categoryId);
        if (c && c->isIncome) sum += t.amount;
    }
    return sum;
}

double DataManager::totalExpense(const QDate& from, const QDate& to) const
{
    double sum = 0;
    for (const auto& t : m_transactions) {
        if (t.date < from || t.date > to) continue;
        const Category* c = const_cast<DataManager*>(this)->findCategory(t.categoryId);
        if (c && !c->isIncome) sum += t.amount;
    }
    return sum;
}

QMap<int, double> DataManager::expensesByCategory(int year, int month) const
{
    return expensesByCategory(QDate(year, month, 1),
                              QDate(year, month, 1).addMonths(1).addDays(-1));
}

QMap<int, double> DataManager::expensesByCategory(const QDate& from, const QDate& to) const
{
    QMap<int, double> result;
    for (const auto& t : m_transactions) {
        if (t.date < from || t.date > to) continue;
        const Category* c = const_cast<DataManager*>(this)->findCategory(t.categoryId);
        if (c && !c->isIncome)
            result[t.categoryId] += t.amount;
    }
    return result;
}

double DataManager::budgetUsed(int categoryId, int year, int month) const
{
    double sum = 0;
    QDate from(year, month, 1);
    QDate to = from.addMonths(1).addDays(-1);
    for (const auto& t : m_transactions) {
        if (t.categoryId == categoryId && t.date >= from && t.date <= to)
            sum += t.amount;
    }
    return sum;
}

double DataManager::budgetUsedWithChildren(int categoryId, int year, int month) const
{
    double sum = budgetUsed(categoryId, year, month);
    // Прибавляем расходы всех прямых подкатегорий
    for (const auto& c : m_categories) {
        if (c.parentId == categoryId && !c.isIncome)
            sum += budgetUsed(c.id, year, month);
    }
    return sum;
}

double DataManager::childrenBudgetSum(int parentId) const
{
    double sum = 0;
    for (const auto& c : m_categories) {
        if (c.parentId == parentId && !c.isIncome)
            sum += c.monthlyBudget;
    }
    return sum;
}

double DataManager::freeSavings() const
{
    double totalInc = totalIncome(QDate(2000, 1, 1), QDate::currentDate());
    double totalExp = totalExpense(QDate(2000, 1, 1), QDate::currentDate());
    double allocated = 0;
    for (const auto& g : m_goals)
        allocated += g.currentAmount;
    return totalInc - totalExp - allocated;
}

double DataManager::avgMonthlyExpense(int lastMonths) const
{
    QDate today = QDate::currentDate();
    double total = 0;
    for (int i = 1; i <= lastMonths; ++i) {
        QDate d = today.addMonths(-i);
        total += totalExpense(d.year(), d.month());
    }
    return lastMonths > 0 ? total / lastMonths : 0;
}

double DataManager::avgMonthlyIncome(int lastMonths) const
{
    QDate today = QDate::currentDate();
    double total = 0;
    for (int i = 1; i <= lastMonths; ++i) {
        QDate d = today.addMonths(-i);
        total += totalIncome(d.year(), d.month());
    }
    return lastMonths > 0 ? total / lastMonths : 0;
}

// ─── CSV ─────────────────────────────────────────────────────────────────────

bool DataManager::exportCSV(const QString& path) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    // Секция категорий
    out << "[CATEGORIES]\n";
    out << "id,name,parentId,colorR,colorG,colorB,isIncome,monthlyBudget\n";
    for (const auto& c : m_categories) {
        out << c.id << ","
            << "\"" << c.name << "\","
            << c.parentId << ","
            << c.color.red() << "," << c.color.green() << "," << c.color.blue() << ","
            << (c.isIncome ? 1 : 0) << ","
            << c.monthlyBudget << "\n";
    }

    // Секция транзакций (добавлены поля для регулярности)
    out << "[TRANSACTIONS]\n";
    out << "id,date,amount,categoryId,description,isRecurring,recurrenceType,recurrenceDays,recurrenceEnd,recurringParentId\n";
    for (const auto& t : m_transactions) {
        out << t.id << ","
            << t.date.toString("yyyy-MM-dd") << ","
            << t.amount << ","
            << t.categoryId << ","
            << "\"" << t.description << "\","
            << (t.isRecurring ? 1 : 0) << ","
            << static_cast<int>(t.recurrenceType) << ","
            << t.recurrenceDays << ","
            << (t.recurrenceEnd.isValid() ? t.recurrenceEnd.toString("yyyy-MM-dd") : QString("")) << ","
            << t.recurringParentId << "\n";
    }

    // Секция целей
    out << "[GOALS]\n";
    out << "id,name,targetAmount,currentAmount,deadline\n";
    for (const auto& g : m_goals) {
        out << g.id << ","
            << "\"" << g.name << "\","
            << g.targetAmount << ","
            << g.currentAmount << ","
            << g.deadline.toString("yyyy-MM-dd") << "\n";
    }

    return true;
}

bool DataManager::importCSV(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    m_categories.clear();
    m_transactions.clear();
    m_goals.clear();
    m_nextCatId = 1;
    m_nextTransId = 1;
    m_nextGoalId = 1;

    enum Section { None, Cats, Trans, Goals } section = None;
    bool firstLine = true;

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        if (line == "[CATEGORIES]")  { section = Cats;  firstLine = true; continue; }
        if (line == "[TRANSACTIONS]"){ section = Trans; firstLine = true; continue; }
        if (line == "[GOALS]")       { section = Goals; firstLine = true; continue; }

        if (firstLine) { firstLine = false; continue; } // пропускаем заголовок

        // Простой CSV-парсер с учётом кавычек
        QStringList fields;
        QString cur;
        bool inQuotes = false;
        for (QChar ch : line) {
            if (ch == '"') { inQuotes = !inQuotes; continue; }
            if (ch == ',' && !inQuotes) { fields.append(cur); cur.clear(); continue; }
            cur += ch;
        }
        fields.append(cur);

        if (section == Cats && fields.size() >= 8) {
            Category c;
            c.id           = fields[0].toInt();
            c.name         = fields[1];
            c.parentId     = fields[2].toInt();
            c.color        = QColor(fields[3].toInt(), fields[4].toInt(), fields[5].toInt());
            c.isIncome     = fields[6].toInt() != 0;
            c.monthlyBudget= fields[7].toDouble();
            m_categories.append(c);
            m_nextCatId = qMax(m_nextCatId, c.id + 1);
        }
        else if (section == Trans && fields.size() >= 6) {
            Transaction t;
            t.id          = fields[0].toInt();
            t.date        = QDate::fromString(fields[1], "yyyy-MM-dd");
            t.amount      = fields[2].toDouble();
            t.categoryId  = fields[3].toInt();
            t.description = fields[4];
            t.isRecurring = fields[5].toInt() != 0;

            // Дополнительные (опциональные) поля
            if (fields.size() >= 9) {
                t.recurrenceType = static_cast<RecurrenceType>(fields[6].toInt());
                t.recurrenceDays = fields[7].toInt();
                t.recurrenceEnd  = QDate::fromString(fields[8], "yyyy-MM-dd");
            }
            if (fields.size() >= 10) {
                t.recurringParentId = fields[9].toInt();
            }

            m_transactions.append(t);
            m_nextTransId = qMax(m_nextTransId, t.id + 1);
        }
        else if (section == Goals && fields.size() >= 5) {
            SavingsGoal g;
            g.id            = fields[0].toInt();
            g.name          = fields[1];
            g.targetAmount  = fields[2].toDouble();
            g.currentAmount = fields[3].toDouble();
            g.deadline      = QDate::fromString(fields[4], "yyyy-MM-dd");
            m_goals.append(g);
            m_nextGoalId = qMax(m_nextGoalId, g.id + 1);
        }
    }

    // После импорта генерируем экземпляры регулярных транзакций до текущей даты
    processRecurringTransactions(QDate::currentDate());

    emit dataChanged();
    return true;
}
