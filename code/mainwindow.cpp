#include "mainwindow.h"
#include "datamanager.h"
#include "dashboardwidget.h"
#include "planningwidget.h"
#include "depositcalcwidget.h"
#include "analyticswidget.h"
#include "categoryeditordialog.h"

#include <QTabWidget>
#include <QMenuBar>
#include <QStatusBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QLabel>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Домашняя бухгалтерия");
    setMinimumSize(1000, 700);
    resize(1280, 800);

    // ── Центральный виджет — вкладки ─────────────────────────────────────────
    auto* tabs = new QTabWidget(this);
    tabs->setDocumentMode(false);
    tabs->setTabPosition(QTabWidget::North);

    m_dashboard  = new DashboardWidget(this);
    m_planning   = new PlanningWidget(this);
    m_deposit    = new DepositCalcWidget(this);
    m_analytics  = new AnalyticsWidget(this);

    tabs->addTab(m_dashboard, "🏠 Главная");
    tabs->addTab(m_planning,  "📅 Планирование");
    tabs->addTab(m_deposit,   "💰 Вклады");
    tabs->addTab(m_analytics, "📊 Аналитика");

    setCentralWidget(tabs);

    // Обновляем аналитику при переходе на вкладку
    connect(tabs, &QTabWidget::currentChanged, this, [this, tabs](int idx){
        if (tabs->widget(idx) == m_analytics) m_analytics->refresh();
    });

    setupMenuBar();
    setupStatusBar();
}

MainWindow::~MainWindow() = default;

void MainWindow::setupMenuBar()
{
    // ── Файл ────────────────────────────────────────────────────────────────
    auto* fileMenu = menuBar()->addMenu("&Файл");

    auto* importAct = fileMenu->addAction("&Импорт из CSV...");
    importAct->setShortcut(QKeySequence("Ctrl+O"));
    connect(importAct, &QAction::triggered, this, &MainWindow::importCSV);

    auto* exportAct = fileMenu->addAction("&Экспорт в CSV...");
    exportAct->setShortcut(QKeySequence("Ctrl+S"));
    connect(exportAct, &QAction::triggered, this, &MainWindow::exportCSV);

    fileMenu->addSeparator();
    auto* quitAct = fileMenu->addAction("&Выход");
    quitAct->setShortcut(QKeySequence::Quit);
    connect(quitAct, &QAction::triggered, this, &QWidget::close);

    // ── Данные ───────────────────────────────────────────────────────────────
    auto* dataMenu = menuBar()->addMenu("&Данные");
    auto* catAct = dataMenu->addAction("&Категории...");
    catAct->setShortcut(QKeySequence("Ctrl+K"));
    connect(catAct, &QAction::triggered, this, &MainWindow::openCategories);

    // ── О программе ──────────────────────────────────────────────────────────
    auto* helpMenu = menuBar()->addMenu("&Справка");
    auto* aboutAct = helpMenu->addAction("&О программе");
    connect(aboutAct, &QAction::triggered, this, &MainWindow::aboutApp);
}

void MainWindow::setupStatusBar()
{
    auto* lbl = new QLabel("Готово", this);
    statusBar()->addPermanentWidget(lbl);
    connect(DataManager::instance(), &DataManager::dataChanged, this, [lbl]{
        auto* dm = DataManager::instance();
        QDate t  = QDate::currentDate();
        double inc = dm->totalIncome (t.year(), t.month());
        double exp = dm->totalExpense(t.year(), t.month());
        lbl->setText(QString("Текущий месяц — Доходы: %L1 руб. | Расходы: %L2 руб. | Остаток: %L3 руб.")
                         .arg(inc, 0, 'f', 2)
                         .arg(exp, 0, 'f', 2)
                         .arg(inc - exp, 0, 'f', 2));
    });
}

void MainWindow::openCategories()
{
    CategoryEditorDialog dlg(this);
    dlg.exec();
}

void MainWindow::exportCSV()
{
    QString path = QFileDialog::getSaveFileName(
        this, "Экспорт данных", {}, "CSV-файлы (*.csv)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".csv", Qt::CaseInsensitive)) path += ".csv";

    if (DataManager::instance()->exportCSV(path))
        QMessageBox::information(this, "Экспорт", "Данные успешно экспортированы.");
    else
        QMessageBox::critical(this, "Ошибка", "Не удалось сохранить файл.");
}

void MainWindow::importCSV()
{
    QString path = QFileDialog::getOpenFileName(
        this, "Импорт данных", {}, "CSV-файлы (*.csv)");
    if (path.isEmpty()) return;

    auto ans = QMessageBox::question(this, "Импорт",
        "Импорт заменит все текущие данные. Продолжить?");
    if (ans != QMessageBox::Yes) return;

    if (DataManager::instance()->importCSV(path))
        QMessageBox::information(this, "Импорт", "Данные успешно импортированы.");
    else
        QMessageBox::critical(this, "Ошибка", "Не удалось прочитать файл.");
}

void MainWindow::aboutApp()
{
    QMessageBox::about(this, "О программе",
        "<b>Домашняя бухгалтерия</b><br>"
        "Приложение для управления личными финансами<br><br>"
        "Функции:<br>"
        "• Учёт доходов и расходов<br>"
        "• Гибкие категории с иерархией<br>"
        "• Бюджетирование по категориям<br>"
        "• Финансовые цели с прогрессом<br>"
        "• Калькулятор и сравнение вкладов<br>"
        "• Аналитика и графики<br>"
        "• Импорт / экспорт CSV");
}
