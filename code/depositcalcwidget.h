#ifndef DEPOSITCALCWIDGET_H
#define DEPOSITCALCWIDGET_H

#include <QWidget>
#include <QVector>
#include <QString>
#include <QColor>
#include <QtCharts/QChartView>

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
class QSpinBox;
class QComboBox;
class QLineEdit;
class QTableWidget;
QT_END_NAMESPACE

struct DepositScenario {
    QString name;
    double  principal     = 0;
    double  annualRate    = 0;
    int     months        = 12;
    int     compoundPerYear = 12; // 0 = без капитализации
    double  monthlyTopup = 0;
    QColor  color;
};

class DepositCalcWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DepositCalcWidget(QWidget* parent = nullptr);

private slots:
    void addScenario();
    void removeScenario();
    void recalculate();

private:
    void setupUi();
    void rebuildChart();
    double calcValue(const DepositScenario& s, int month) const;

    QLineEdit*      m_nameEdit        = nullptr;
    QDoubleSpinBox* m_principalSpin   = nullptr;
    QDoubleSpinBox* m_rateSpin        = nullptr;
    QSpinBox*       m_monthsSpin      = nullptr;
    QComboBox*      m_compoundBox     = nullptr;
    QDoubleSpinBox* m_topupSpin       = nullptr;

    QTableWidget* m_scenarioTable = nullptr;
    QChartView*   m_chartView     = nullptr;

    QVector<DepositScenario> m_scenarios;
};

#endif // DEPOSITCALCWIDGET_H