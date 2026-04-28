#include "depositcalcwidget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QColorDialog>
#include <QSplitter>
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <cmath>
#include "utils.h"

static const QVector<QColor> kPalette = {
    "#1565C0", "#AD1457", "#2E7D32", "#E65100",
    "#4527A0", "#006064", "#827717", "#37474F"
};

DepositCalcWidget::DepositCalcWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
}

void DepositCalcWidget::setupUi()
{
    // ── Форма ввода ──────────────────────────────────────────────────────────
    m_nameEdit = new QLineEdit("Вклад 1");

    m_principalSpin = new QDoubleSpinBox;
    m_principalSpin->setRange(100, 1e9);
    m_principalSpin->setDecimals(2);
    m_principalSpin->setSuffix(" руб.");
    m_principalSpin->setValue(100000);

    m_rateSpin = new QDoubleSpinBox;
    m_rateSpin->setRange(0.01, 100);
    m_rateSpin->setDecimals(2);
    m_rateSpin->setSuffix(" %");
    m_rateSpin->setValue(10.0);

    m_monthsSpin = new QSpinBox;
    m_monthsSpin->setRange(1, 360);
    m_monthsSpin->setSuffix(" мес.");
    m_monthsSpin->setValue(12);

    m_compoundBox = new QComboBox;
    m_compoundBox->addItem("Без капитализации",   0);
    m_compoundBox->addItem("Ежемесячно",          12);
    m_compoundBox->addItem("Ежеквартально",        4);
    m_compoundBox->addItem("Дважды в год",         2);
    m_compoundBox->addItem("Ежегодно",             1);
    m_compoundBox->setCurrentIndex(1);

    m_topupSpin = new QDoubleSpinBox;
    m_topupSpin->setRange(0, 1e9);
    m_topupSpin->setDecimals(2);
    m_topupSpin->setSuffix(" руб./мес.");
    m_topupSpin->setValue(0);

    auto* form = new QFormLayout;
    form->addRow("Название:",        m_nameEdit);
    form->addRow("Сумма вклада:",    m_principalSpin);
    form->addRow("Ставка (год.):",   m_rateSpin);
    form->addRow("Срок:",            m_monthsSpin);
    form->addRow("Капитализация:",   m_compoundBox);
    form->addRow("Пополнение/мес.:", m_topupSpin);

    auto* addBtn = new QPushButton("➕ Добавить к сравнению");
    auto* removeBtn = new QPushButton("🗑 Удалить выбранный");
    auto* calcBtn   = new QPushButton("📊 Пересчитать");

    connect(addBtn,    &QPushButton::clicked, this, &DepositCalcWidget::addScenario);
    connect(removeBtn, &QPushButton::clicked, this, &DepositCalcWidget::removeScenario);
    connect(calcBtn,   &QPushButton::clicked, this, &DepositCalcWidget::recalculate);

    auto* inputGroup = new QGroupBox("Параметры вклада");
    auto* igLay = new QVBoxLayout(inputGroup);
    igLay->addLayout(form);
    igLay->addWidget(addBtn);

    // ── Таблица сценариев ────────────────────────────────────────────────────
    m_scenarioTable = new QTableWidget(0, 7);
    m_scenarioTable->setHorizontalHeaderLabels({
        "Название", "Сумма", "Ставка", "Срок", "Капит.", "Пополн.", "Итог"
    });
    m_scenarioTable->horizontalHeader()->setStretchLastSection(false);
    m_scenarioTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_scenarioTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_scenarioTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_scenarioTable->verticalHeader()->setVisible(false);

    auto* scenarioGroup = new QGroupBox("Сценарии сравнения");
    auto* sgLay = new QVBoxLayout(scenarioGroup);
    sgLay->addWidget(m_scenarioTable);
    auto* btnRow = new QHBoxLayout;
    btnRow->addWidget(removeBtn);
    btnRow->addWidget(calcBtn);
    btnRow->addStretch();
    sgLay->addLayout(btnRow);

    // ── График ───────────────────────────────────────────────────────────────
    auto* chart = new QChart;
    chart->setTitle("Рост суммы вклада");
    chart->legend()->setVisible(true);
    m_chartView = new QChartView(chart);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    m_chartView->setMinimumHeight(300);

    // ── Компоновка ───────────────────────────────────────────────────────────
    auto* leftPanel = new QWidget;
    auto* leftLay   = new QVBoxLayout(leftPanel);
    leftLay->addWidget(inputGroup);
    leftLay->addWidget(scenarioGroup);
    leftLay->addStretch();

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(leftPanel);
    splitter->addWidget(m_chartView);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter);
}

double DepositCalcWidget::calcValue(const DepositScenario& s, int month) const
{
    double r = s.annualRate / 100.0;
    double value = s.principal;

    if (s.compoundPerYear == 0) {
        // Простые проценты + пополнения (пополнения начинаются после первого месяца)
        value = s.principal * (1.0 + r * month / 12.0);
        // Пополнения считаем как внесённые в конце месяца, первое пополнение — после первого месяца,
        // поэтому перебираем m = 2..month (всего month-1 пополнений)
        for (int m = 2; m <= month; ++m)
            value += s.monthlyTopup * (1.0 + r * (month - m) / 12.0);
    } else {
        // Правильная обработка частоты капитализации:
        // вычисляем эффективную месячную ставку исходя из номинальной годовой и числа капитализаций в году
        double mPerYear = static_cast<double>(s.compoundPerYear);
        // месячная эффективная ставка, соответствующая данной частоте капитализации
        double monthlyRate = std::pow(1.0 + r / mPerYear, mPerYear / 12.0) - 1.0;
        value = s.principal;
        // Применяем капитализацию помесячно. Пополнение происходит в конце месяца, первое пополнение — после первого месяца.
        for (int m = 0; m < month; ++m) {
            value = value * (1.0 + monthlyRate);
            // m == 0 — это конец первого месяца; чтобы избежать лишнего первого пополнения,
            // добавляем пополнение только если m >= 1 (т.е. начиная со второго прохода),
            // что даёт ровно month-1 пополнений за период month.
            if (m >= 1)
                value += s.monthlyTopup;
        }
    }
    return value;
}

void DepositCalcWidget::addScenario()
{
    DepositScenario s;
    s.name            = m_nameEdit->text().trimmed();
    if (s.name.isEmpty()) s.name = QString("Вклад %1").arg(m_scenarios.size() + 1);
    s.principal       = m_principalSpin->value();
    s.annualRate      = m_rateSpin->value();
    s.months          = m_monthsSpin->value();
    s.compoundPerYear = m_compoundBox->currentData().toInt();
    s.monthlyTopup    = m_topupSpin->value();
    s.color           = kPalette[m_scenarios.size() % kPalette.size()];

    m_scenarios.append(s);
    recalculate();

    m_nameEdit->setText(QString("Вклад %1").arg(m_scenarios.size() + 1));
}

void DepositCalcWidget::removeScenario()
{
    int row = m_scenarioTable->currentRow();
    if (row < 0 || row >= m_scenarios.size()) return;
    m_scenarios.removeAt(row);
    recalculate();
}

void DepositCalcWidget::recalculate()
{
    // Обновляем таблицу
    m_scenarioTable->setRowCount(m_scenarios.size());
    for (int i = 0; i < m_scenarios.size(); ++i) {
        const auto& s = m_scenarios[i];
        double finalVal = calcValue(s, s.months);
        // Пополнения считаются начиная со второго месяца, поэтому их количество = max(0, months-1)
        int topupCount = s.monthlyTopup > 0 ? qMax(0, s.months - 1) : 0;
        double profit   = finalVal - s.principal - s.monthlyTopup * topupCount;

        auto setCell = [&](int col, const QString& text) {
            auto* item = new QTableWidgetItem(text);
            item->setBackground(s.color.lighter(180));
            m_scenarioTable->setItem(i, col, item);
        };
        setCell(0, s.name);
        setCell(1, QString("%1").arg(formatMoney(s.principal, 0)));
        setCell(2, QString("%1%").arg(s.annualRate, 0, 'f', 2));
        setCell(3, QString("%1 мес.").arg(s.months));

        // Отображаем капитализацию, исходя из s.compoundPerYear
        QString capText;
        switch (s.compoundPerYear) {
        case 0: capText = "Без капитализации"; break;
        case 12: capText = "Ежемесячно"; break;
        case 4: capText = "Ежеквартально"; break;
        case 2: capText = "Дважды в год"; break;
        case 1: capText = "Ежегодно"; break;
        default: capText = QString("Каждые %1/год").arg(s.compoundPerYear); break;
        }
        setCell(4, capText);

        setCell(5, s.monthlyTopup > 0
                       ? QString("+%1 руб.").arg(formatMoney(s.monthlyTopup, 0))
                       : "—");
        setCell(6, QString("%1 руб. (+%2)")
                       .arg(formatMoney(finalVal, 2))
                       .arg(formatMoney(profit, 2)));
    }

    // Перестраиваем график
    rebuildChart();
}

void DepositCalcWidget::rebuildChart()
{
    auto* chart = m_chartView->chart();
    chart->removeAllSeries();
    for (auto* axis : chart->axes()) chart->removeAxis(axis);

    if (m_scenarios.isEmpty()) return;

    int maxMonths = 0;
    double maxVal = 0;
    for (const auto& s : m_scenarios)
        maxMonths = qMax(maxMonths, s.months);

    for (const auto& s : m_scenarios) {
        auto* series = new QLineSeries;
        series->setName(s.name);
        QPen pen(s.color); pen.setWidth(2);
        series->setPen(pen);

        // Строим точки для каждого месяца (0..months)
        for (int m = 0; m <= s.months; ++m) {
            double v = calcValue(s, m);
            series->append(m, v);
            maxVal = qMax(maxVal, v);
        }
        chart->addSeries(series);
    }

    auto* axisX = new QValueAxis;
    axisX->setTitleText("Месяц");
    axisX->setRange(0, maxMonths);
    axisX->setLabelFormat("%d");
    chart->addAxis(axisX, Qt::AlignBottom);

    auto* axisY = new QValueAxis;
    axisY->setTitleText("Сумма (руб.)");
    double range = maxVal * 1.05;
    double rawStep = range / 6.0;
    double magnitude = std::pow(10.0, std::floor(std::log10(rawStep)));
    double niceStep = magnitude;
    if      (rawStep / magnitude >= 5.0) niceStep = magnitude * 5;
    else if (rawStep / magnitude >= 2.0) niceStep = magnitude * 2;
    double niceMax = std::ceil(range / niceStep) * niceStep;
    axisY->setRange(0, niceMax);
    axisY->setTickCount(static_cast<int>(niceMax / niceStep) + 1);
    axisY->setLabelFormat("%.0f");
    chart->addAxis(axisY, Qt::AlignLeft);

    for (auto* s : chart->series()) {
        s->attachAxis(axisX);
        s->attachAxis(axisY);
    }
}
