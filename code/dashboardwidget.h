#ifndef DASHBOARDWIDGET_H
#define DASHBOARDWIDGET_H

#include <QWidget>

QT_BEGIN_NAMESPACE
class QLabel;
class QTableWidget;
class QPushButton;
class QComboBox;
class QLineEdit;
QT_END_NAMESPACE

class DashboardWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardWidget(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void addTransaction();
    void editTransaction();
    void deleteTransaction();
    void applyFilters();

private:
    void setupUi();
    void refreshSummary();
    void refreshTable();

    QLabel*       m_incomeLabel   = nullptr;
    QLabel*       m_expenseLabel  = nullptr;
    QLabel*       m_balanceLabel  = nullptr;
    QLabel*       m_savingsLabel  = nullptr;   // свободные сбережения
    QLabel*       m_plannerLabel  = nullptr;
    QTableWidget* m_table         = nullptr;
    QPushButton*  m_addBtn        = nullptr;
    QPushButton*  m_editBtn       = nullptr;
    QPushButton*  m_deleteBtn     = nullptr;

    // Фильтры / сортировка
    QComboBox*    m_sortCombo      = nullptr;
    QComboBox*    m_typeFilter     = nullptr;
    QComboBox*    m_catFilter      = nullptr;
    QComboBox*    m_recurringFilter = nullptr;
    QLineEdit*    m_searchEdit     = nullptr;
};

#endif // DASHBOARDWIDGET_H