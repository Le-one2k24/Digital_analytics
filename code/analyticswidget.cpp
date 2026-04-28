#include "analyticswidget.h"
#include "datamanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QComboBox>
#include <QDateEdit>
#include <QTabWidget>
#include <QPushButton>
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <QtCharts/QValueAxis>
#include <QtCharts/QBarCategoryAxis>
#include <cmath>

// ── Вспомогательные ───────────────────────────────────────────────────────────

static QChartView* makeChartView()
{
    auto* cv = new QChartView(new QChart);
    cv->setRenderHint(QPainter::Antialiasing);
    cv->chart()->setAnimationOptions(QChart::SeriesAnimations);
    return cv;
}

struct NiceAxis { double minVal; double maxVal; int ticks; };
static NiceAxis niceAxis(double rawMin, double rawMax, int targetTicks = 6)
{
    if (qFuzzyIsNull(rawMax - rawMin)) rawMax = rawMin + 1.0;
    double range   = rawMax - rawMin;
    double rawStep = range / targetTicks;
    double mag     = std::pow(10.0, std::floor(std::log10(qMax(rawStep, 1e-9))));
    double step    = mag;
    if      (rawStep / mag >= 5.0) step = mag * 5;
    else if (rawStep / mag >= 2.0) step = mag * 2;
    double niceMin = std::floor(rawMin / step) * step;
    double niceMax = std::ceil (rawMax / step) * step;
    int    ticks   = qRound((niceMax - niceMin) / step) + 1;
    return { niceMin, niceMax, ticks };
}

static QValueAxis* applyNiceY(QChart* chart, double rawMin, double rawMax)
{
    auto na = niceAxis(rawMin, rawMax);
    auto* ax = new QValueAxis;
    ax->setRange(na.minVal, na.maxVal);
    ax->setTickCount(na.ticks);
    ax->setTitleText("руб.");
    ax->setLabelFormat("%.0f");
    chart->addAxis(ax, Qt::AlignLeft);
    return ax;
}

static QVector<QDate> monthsInRange(const QDate& from, const QDate& to)
{
    QVector<QDate> result;
    QDate cur(from.year(), from.month(), 1);
    QDate end(to.year(),   to.month(),   1);
    while (cur <= end) { result.append(cur); cur = cur.addMonths(1); }
    return result;
}

static QPair<QDate,QDate> periodRange(int mode, QDate from, QDate to)
{
    QDate today = QDate::currentDate();
    switch (mode) {
    case 0: return { QDate(today.year(), today.month(), 1),
                QDate(today.year(), today.month(), 1).addMonths(1).addDays(-1) };
    case 1: { QDate prev = today.addMonths(-1);
        return { QDate(prev.year(), prev.month(), 1),
                QDate(prev.year(), prev.month(), 1).addMonths(1).addDays(-1) }; }
    case 2: return { QDate(today.addMonths(-2).year(), today.addMonths(-2).month(), 1), today };
    case 3: return { QDate(today.addMonths(-5).year(), today.addMonths(-5).month(), 1), today };
    case 4: return { QDate(today.year(), 1, 1), QDate(today.year(), 12, 31) };
    default: return { from, to };
    }
}

// ── Конструктор ───────────────────────────────────────────────────────────────

AnalyticsWidget::AnalyticsWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
    connect(DataManager::instance(), &DataManager::dataChanged,
            this, &AnalyticsWidget::refresh);
    refresh();
}

void AnalyticsWidget::setupUi()
{
    m_periodCombo = new QComboBox;
    m_periodCombo->addItem("Текущий месяц",       0);
    m_periodCombo->addItem("Прошлый месяц",        1);
    m_periodCombo->addItem("Последние 3 месяца",   2);
    m_periodCombo->addItem("Последние 6 месяцев",  3);
    m_periodCombo->addItem("Текущий год",           4);
    m_periodCombo->addItem("Произвольный период",  5);

    m_fromDate = new QDateEdit(QDate::currentDate().addMonths(-1));
    m_fromDate->setCalendarPopup(true);
    m_fromDate->setDisplayFormat("dd.MM.yyyy");
    m_fromDate->setVisible(false);

    m_toDate = new QDateEdit(QDate::currentDate());
    m_toDate->setCalendarPopup(true);
    m_toDate->setDisplayFormat("dd.MM.yyyy");
    m_toDate->setVisible(false);

    auto* refreshBtn = new QPushButton("🔄 Обновить");
    connect(refreshBtn,    &QPushButton::clicked,
            this, &AnalyticsWidget::refresh);
    connect(m_periodCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AnalyticsWidget::onPeriodChanged);
    connect(m_fromDate, &QDateEdit::dateChanged, this, &AnalyticsWidget::refresh);
    connect(m_toDate,   &QDateEdit::dateChanged, this, &AnalyticsWidget::refresh);

    auto* ctrlLayout = new QHBoxLayout;
    ctrlLayout->addWidget(new QLabel("Период:"));
    ctrlLayout->addWidget(m_periodCombo);
    ctrlLayout->addWidget(new QLabel("с"));
    ctrlLayout->addWidget(m_fromDate);
    ctrlLayout->addWidget(new QLabel("по"));
    ctrlLayout->addWidget(m_toDate);
    ctrlLayout->addWidget(refreshBtn);
    ctrlLayout->addStretch();

    m_dynamicsView = makeChartView();
    m_pieView      = makeChartView();
    m_budgetView   = makeChartView();

    m_dynamicsView->chart()->setTitle("Динамика доходов и расходов");
    m_pieView     ->chart()->setTitle("Структура расходов по категориям");
    m_budgetView  ->chart()->setTitle("Бюджет vs Фактические расходы (текущий месяц)");

    m_tabs = new QTabWidget;
    m_tabs->addTab(m_dynamicsView, "Динамика");
    m_tabs->addTab(m_pieView,      "Структура");
    m_tabs->addTab(m_budgetView,   "Бюджет vs Факт");
    connect(m_tabs, &QTabWidget::currentChanged, this, &AnalyticsWidget::refresh);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(ctrlLayout);
    layout->addWidget(m_tabs);
}

void AnalyticsWidget::onPeriodChanged()
{
    bool custom = m_periodCombo->currentData().toInt() == 5;
    m_fromDate->setVisible(custom);
    m_toDate->setVisible(custom);
    refresh();
}

void AnalyticsWidget::refresh()
{
    int idx = m_tabs->currentIndex();
    if      (idx == 0) buildDynamicsChart();
    else if (idx == 1) buildPieChart();
    else if (idx == 2) buildBudgetVsActualChart();
}

// ── Динамика ─────────────────────────────────────────────────────────────────
// Если период ≤ 1 месяца — горизонтальные линии y = итоговое значение.
// Если > 1 месяца — по точке на каждый месяц.
void AnalyticsWidget::buildDynamicsChart()
{
    auto* chart = m_dynamicsView->chart();
    chart->removeAllSeries();
    for (auto* ax : chart->axes()) chart->removeAxis(ax);

    auto [from, to] = periodRange(m_periodCombo->currentData().toInt(),
                                  m_fromDate->date(), m_toDate->date());

    auto* dm = DataManager::instance();
    QVector<QDate> months = monthsInRange(from, to);

    auto* incomeSeries = new QLineSeries; incomeSeries->setName("Доходы");
    auto* expSeries    = new QLineSeries; expSeries   ->setName("Расходы");
    auto* saveSeries   = new QLineSeries; saveSeries  ->setName("Сбережения");

    QPen ipen(QColor("#388E3C")); ipen.setWidth(2); incomeSeries->setPen(ipen);
    QPen epen(QColor("#D32F2F")); epen.setWidth(2); expSeries   ->setPen(epen);
    QPen spen(QColor("#1565C0")); spen.setWidth(2); saveSeries  ->setPen(spen);

    QStringList labels;
    double minVal = 0, maxVal = 0;

    if (months.size() <= 1) {
        // ── Режим одного месяца: горизонтальные линии ────────────────────────
        double inc = dm->totalIncome (from, to);
        double exp = dm->totalExpense(from, to);
        double sav = inc - exp;

        // Два точки с одинаковым Y — визуально прямая горизонтальная линия
        incomeSeries->append(0, inc); incomeSeries->append(1, inc);
        expSeries   ->append(0, exp); expSeries   ->append(1, exp);
        saveSeries  ->append(0, sav); saveSeries  ->append(1, sav);

        // Подписи: начало и конец периода
        QString label0 = from.toString("dd.MM");
        QString label1 = to.toString("dd.MM");
        labels << label0 << label1;

        maxVal = qMax(qMax(inc, exp), 0.0);
        minVal = qMin(sav, 0.0);

    } else {
        // ── Режим нескольких месяцев: по точке на месяц ──────────────────────
        for (int i = 0; i < months.size(); ++i) {
            const QDate& d = months[i];
            QDate mStart = qMax(QDate(d.year(), d.month(), 1), from);
            QDate mEnd   = qMin(QDate(d.year(), d.month(), 1).addMonths(1).addDays(-1), to);

            double inc = dm->totalIncome (mStart, mEnd);
            double exp = dm->totalExpense(mStart, mEnd);
            double sav = inc - exp;

            incomeSeries->append(i, inc);
            expSeries   ->append(i, exp);
            saveSeries  ->append(i, sav);

            QString label = QLocale().monthName(d.month(), QLocale::ShortFormat);
            if (months.first().year() != months.last().year())
                label += QString(" %1").arg(d.year() % 100);
            labels << label;

            maxVal = qMax(maxVal, qMax(inc, exp));
            minVal = qMin(minVal, sav);
        }
    }

    chart->addSeries(incomeSeries);
    chart->addSeries(expSeries);
    chart->addSeries(saveSeries);

    auto* axisX = new QBarCategoryAxis;
    axisX->append(labels);
    chart->addAxis(axisX, Qt::AlignBottom);

    auto* axisY = applyNiceY(chart, minVal, maxVal);
    for (auto* s : chart->series()) { s->attachAxis(axisX); s->attachAxis(axisY); }
}

// ── Структура (круговая) ──────────────────────────────────────────────────────
void AnalyticsWidget::buildPieChart()
{
    auto* chart = m_pieView->chart();
    chart->removeAllSeries();

    auto [from, to] = periodRange(m_periodCombo->currentData().toInt(),
                                  m_fromDate->date(), m_toDate->date());
    auto* dm = DataManager::instance();
    auto catExp = dm->expensesByCategory(from, to);

    auto* series = new QPieSeries;
    for (auto it = catExp.begin(); it != catExp.end(); ++it) {
        auto* cat = dm->findCategory(it.key());
        QString name = cat ? cat->name : "Без категории";
        auto* slice = series->append(name, it.value());
        if (cat) slice->setColor(cat->color);
        slice->setLabelVisible(true);
        slice->setLabel(QString("%1\n%2 руб.").arg(name).arg(it.value(), 0, 'f', 0));
    }
    if (series->count() == 0)
        series->append("Нет данных", 1);

    chart->addSeries(series);
}

// ── Бюджет vs Факт — только корневые категории, расходы с подкатегориями ──────
void AnalyticsWidget::buildBudgetVsActualChart()
{
    auto* chart = m_budgetView->chart();
    chart->removeAllSeries();
    for (auto* ax : chart->axes()) chart->removeAxis(ax);

    auto* dm    = DataManager::instance();
    QDate today = QDate::currentDate();
    int y = today.year(), mo = today.month();

    auto* budgetSet = new QBarSet("Бюджет");
    auto* actualSet = new QBarSet("Факт");
    budgetSet->setColor(QColor("#42A5F5"));
    actualSet->setColor(QColor("#EF5350"));

    QStringList labels;
    double maxVal = 0;

    for (const auto& cat : dm->categories()) {
        // Только корневые расходные категории с лимитом
        if (cat.isIncome || cat.parentId != -1 || cat.monthlyBudget <= 0) continue;

        double budget = cat.monthlyBudget;
        // Фактические расходы = сама категория + все подкатегории
        double actual = dm->budgetUsedWithChildren(cat.id, y, mo);

        *budgetSet << budget;
        *actualSet << actual;
        labels << cat.name;
        maxVal = qMax(maxVal, qMax(budget, actual));
    }

    if (labels.isEmpty()) {
        chart->setTitle("Нет корневых категорий с установленным лимитом");
        return;
    }
    chart->setTitle(QString("Бюджет vs Фактические расходы (%1 %2)")
                        .arg(QLocale().monthName(mo))
                        .arg(y));

    auto* series = new QBarSeries;
    series->append(budgetSet);
    series->append(actualSet);
    chart->addSeries(series);

    auto* axisX = new QBarCategoryAxis;
    axisX->append(labels);
    chart->addAxis(axisX, Qt::AlignBottom);

    auto* axisY = applyNiceY(chart, 0, maxVal);
    series->attachAxis(axisX);
    series->attachAxis(axisY);
}