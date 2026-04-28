#ifndef PLANNINGWIDGET_H
#define PLANNINGWIDGET_H

#include <QWidget>

QT_BEGIN_NAMESPACE
class QScrollArea;
class QVBoxLayout;
QT_END_NAMESPACE

class PlanningWidget : public QWidget
{
    Q_OBJECT
public:
    explicit PlanningWidget(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void addGoal();
    void editGoal();
    void deleteGoal();

private:
    void setupUi();
    void refreshBudgets();
    void refreshGoals();
    void editGoalById(int id);
    void deleteGoalById(int id);
    void depositToGoalById(int id);

    QWidget*    m_budgetContainer = nullptr;
    QVBoxLayout* m_budgetLayout   = nullptr;
    QWidget*    m_goalContainer   = nullptr;
    QVBoxLayout* m_goalLayout     = nullptr;
};

#endif // PLANNINGWIDGET_H