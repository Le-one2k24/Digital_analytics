#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class DashboardWidget;
class PlanningWidget;
class DepositCalcWidget;
class AnalyticsWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void openCategories();
    void exportCSV();
    void importCSV();
    void aboutApp();

private:
    void setupMenuBar();
    void setupStatusBar();

    DashboardWidget*  m_dashboard   = nullptr;
    PlanningWidget*   m_planning    = nullptr;
    DepositCalcWidget* m_deposit    = nullptr;
    AnalyticsWidget*  m_analytics   = nullptr;
};

#endif // MAINWINDOW_H
