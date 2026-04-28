#ifndef TRANSACTIONDIALOG_H
#define TRANSACTIONDIALOG_H

#include <QDialog>
#include "transaction.h"

QT_BEGIN_NAMESPACE
class QDateEdit;
class QDoubleSpinBox;
class QComboBox;
class QLineEdit;
class QCheckBox;
class QLabel;
class QSpinBox;
QT_END_NAMESPACE

class TransactionDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TransactionDialog(QWidget* parent = nullptr);
    // Редактирование существующей транзакции
    explicit TransactionDialog(const Transaction& t, QWidget* parent = nullptr);

    Transaction transaction() const;

private slots:
    void onCategoryChanged();
    void validate();

private:
    void setupUi();
    void populateCategories();
    void setTransaction(const Transaction& t);

    QDateEdit*      m_dateEdit     = nullptr;
    QDoubleSpinBox* m_amountEdit   = nullptr;
    QComboBox*      m_categoryBox  = nullptr;
    QLineEdit*      m_descEdit     = nullptr;
    QCheckBox*      m_recurringBox = nullptr;
    QLabel*         m_budgetWarn   = nullptr;

    // Новые элементы для правил повторения
    QComboBox*      m_recurBox     = nullptr;
    QSpinBox*       m_recurDays    = nullptr;
    QDateEdit*      m_recurEnd     = nullptr;

    Transaction m_transaction;
    bool m_editMode = false;
};

#endif // TRANSACTIONDIALOG_H
