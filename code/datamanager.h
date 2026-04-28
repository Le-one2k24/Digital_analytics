#ifndef DATAMANAGER_H
#define DATAMANAGER_H

#include <QObject>
#include <QVector>
#include <QMap>
#include "category.h"
#include "transaction.h"
#include "savingsgoal.h"

class DataManager : public QObject
{
    Q_OBJECT
public:
    static DataManager* instance();

    // ─── Категории ───────────────────────────────────────────────────────────
    const QVector<Category>& categories() const;
    Category* findCategory(int id);
    void addCategory(Category cat);
    void updateCategory(const Category& cat);
    void deleteCategory(int id);

    // ─── Транзакции ──────────────────────────────────────────────────────────
    const QVector<Transaction>& transactions() const;
    void addTransaction(Transaction t);
    void updateTransaction(const Transaction& t);
    void deleteTransaction(int id);

    // Обработка регулярных транзакций: генерирует экземпляры до указанной даты (включительно)
    void processRecurringTransactions(const QDate& upTo = QDate::currentDate());

    // ─── Цели накоплений ─────────────────────────────────────────────────────
    const QVector<SavingsGoal>& goals() const;
    void addGoal(SavingsGoal g);
    void updateGoal(const SavingsGoal& g);
    void deleteGoal(int id);

    // ─── Аналитика ───────────────────────────────────────────────────────────
    double totalIncome (int year, int month) const;
    double totalExpense(int year, int month) const;
    double totalIncome (const QDate& from, const QDate& to) const;
    double totalExpense(const QDate& from, const QDate& to) const;
    QMap<int, double> expensesByCategory(int year, int month) const;
    QMap<int, double> expensesByCategory(const QDate& from, const QDate& to) const;
    double budgetUsed(int categoryId, int year, int month) const;
    // Расходы по категории + все её подкатегории
    double budgetUsedWithChildren(int categoryId, int year, int month) const;
    // Сумма лимитов прямых подкатегорий
    double childrenBudgetSum(int parentId) const;
    // Свободные сбережения = доходы − расходы за всё время − сумма currentAmount целей
    double freeSavings() const;
    // Средние расходы/доходы за последние N месяцев
    double avgMonthlyExpense(int lastMonths = 3) const;
    double avgMonthlyIncome (int lastMonths = 3) const;

    // ─── CSV ─────────────────────────────────────────────────────────────────
    bool exportCSV(const QString& path) const;
    bool importCSV(const QString& path);

signals:
    void dataChanged();

private:
    explicit DataManager(QObject* parent = nullptr);
    static DataManager* m_instance;

    QVector<Category>    m_categories;
    QVector<Transaction> m_transactions;
    QVector<SavingsGoal> m_goals;
    int m_nextCatId   = 1;
    int m_nextTransId = 1;
    int m_nextGoalId  = 1;

    void seedDefaultCategories();
};

#endif // DATAMANAGER_H
