#ifndef ANALYTICSWIDGET_H
#define ANALYTICSWIDGET_H

#include <QWidget>
#include <QtCharts/QChartView>

QT_BEGIN_NAMESPACE
class QComboBox;
class QDateEdit;
class QTabWidget;
QT_END_NAMESPACE

class AnalyticsWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AnalyticsWidget(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void onPeriodChanged();

private:
    void setupUi();
    void buildDynamicsChart();
    void buildPieChart();
    void buildBudgetVsActualChart();

    QComboBox*  m_periodCombo = nullptr;
    QDateEdit*  m_fromDate    = nullptr;
    QDateEdit*  m_toDate      = nullptr;

    QChartView* m_dynamicsView = nullptr;
    QChartView* m_pieView      = nullptr;
    QChartView* m_budgetView   = nullptr;
    QTabWidget* m_tabs         = nullptr;
};

#endif // ANALYTICSWIDGET_H