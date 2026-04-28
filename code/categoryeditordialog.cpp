#include "categoryeditordialog.h"
#include "datamanager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QColorDialog>
#include <QMessageBox>
#include <QLabel>

CategoryEditorDialog::CategoryEditorDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Редактор категорий");
    setMinimumSize(600, 500);
    setupUi();
    refreshTree();
}

void CategoryEditorDialog::setupUi()
{
    // Левая панель — дерево категорий
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderLabels({"Категория", "Тип", "Лимит (руб./мес)"});
    m_tree->setColumnWidth(0, 200);
    m_tree->setColumnWidth(1, 60);
    connect(m_tree, &QTreeWidget::itemSelectionChanged,
            this, &CategoryEditorDialog::onSelectionChanged);

    // Правая панель — форма редактирования
    auto* form = new QFormLayout;

    m_nameEdit = new QLineEdit(this);
    form->addRow("Название:", m_nameEdit);

    m_parentBox = new QComboBox(this);
    m_parentBox->addItem("(корневая)", -1);
    form->addRow("Родитель:", m_parentBox);

    m_incomeBox = new QCheckBox("Это категория доходов", this);
    form->addRow("", m_incomeBox);

    m_budgetSpin = new QDoubleSpinBox(this);
    m_budgetSpin->setRange(0, 1e9);
    m_budgetSpin->setDecimals(2);
    m_budgetSpin->setSuffix(" руб.");
    m_budgetSpin->setSpecialValueText("Без лимита");
    form->addRow("Лимит/месяц:", m_budgetSpin);

    m_colorBtn = new QPushButton("Выбрать цвет", this);
    m_colorBtn->setFlat(false);
    updateColorButton();
    connect(m_colorBtn, &QPushButton::clicked, this, [this]{
        QColor c = QColorDialog::getColor(m_selectedColor, this, "Цвет категории");
        if (c.isValid()) { m_selectedColor = c; updateColorButton(); }
    });
    form->addRow("Цвет:", m_colorBtn);

    auto* formGroup = new QGroupBox("Свойства категории", this);
    formGroup->setLayout(form);

    // Кнопки
    m_addBtn    = new QPushButton("Добавить", this);
    m_editBtn   = new QPushButton("Сохранить изменения", this);
    m_deleteBtn = new QPushButton("Удалить", this);
    m_editBtn->setEnabled(false);
    m_deleteBtn->setEnabled(false);

    connect(m_addBtn,    &QPushButton::clicked, this, &CategoryEditorDialog::addCategory);
    connect(m_editBtn,   &QPushButton::clicked, this, &CategoryEditorDialog::editCategory);
    connect(m_deleteBtn, &QPushButton::clicked, this, &CategoryEditorDialog::deleteCategory);

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addWidget(m_addBtn);
    btnLayout->addWidget(m_editBtn);
    btnLayout->addWidget(m_deleteBtn);

    auto* rightLayout = new QVBoxLayout;
    rightLayout->addWidget(formGroup);
    rightLayout->addLayout(btnLayout);
    rightLayout->addStretch();

    auto* closeBtn = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBtn, &QDialogButtonBox::rejected, this, &QDialog::accept);

    auto* mainLayout = new QHBoxLayout;
    mainLayout->addWidget(m_tree, 1);
    mainLayout->addLayout(rightLayout, 1);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(mainLayout);
    layout->addWidget(closeBtn);
}

void CategoryEditorDialog::updateColorButton()
{
    QString style = QString("background-color: %1; color: %2;")
    .arg(m_selectedColor.name())
        .arg(m_selectedColor.lightness() > 128 ? "black" : "white");
    m_colorBtn->setStyleSheet(style);
}

void CategoryEditorDialog::refreshTree()
{
    m_tree->clear();
    m_parentBox->clear();
    m_parentBox->addItem("(корневая)", -1);

    auto* dm = DataManager::instance();
    QHash<int, QTreeWidgetItem*> items;

    // 1) Создаём элемент для каждой категории (без вложения)
    for (const auto& c : dm->categories()) {
        auto* item = new QTreeWidgetItem();
        item->setText(0, c.name);
        item->setText(1, c.isIncome ? "Доход" : "Расход");
        item->setText(2, c.monthlyBudget > 0
                             ? QString::number(c.monthlyBudget, 'f', 2)
                             : "—");
        QPixmap px(14, 14);
        px.fill(c.color);
        item->setIcon(0, QIcon(px));
        item->setData(0, Qt::UserRole, c.id);
        items[c.id] = item;
        // Добавляем в список выбора родителя только корневые (для удобства)
        if (c.parentId == -1) m_parentBox->addItem(c.name, c.id);
    }

    // 2) Вставляем элементы в дерево, прикрепляя к родителю если есть
    for (const auto& c : dm->categories()) {
        QTreeWidgetItem* item = items.value(c.id);
        if (!item) continue;
        if (c.parentId != -1 && items.contains(c.parentId)) {
            items[c.parentId]->addChild(item);
        } else {
            m_tree->addTopLevelItem(item);
        }
    }
    m_tree->expandAll();
}

void CategoryEditorDialog::onSelectionChanged()
{
    auto selected = m_tree->selectedItems();
    bool hasSelection = !selected.isEmpty();
    m_editBtn->setEnabled(hasSelection);
    m_deleteBtn->setEnabled(hasSelection);

    if (!hasSelection) return;
    int id = selected.first()->data(0, Qt::UserRole).toInt();
    auto* cat = DataManager::instance()->findCategory(id);
    if (!cat) return;

    m_nameEdit->setText(cat->name);
    m_incomeBox->setChecked(cat->isIncome);
    m_budgetSpin->setValue(cat->monthlyBudget);
    m_selectedColor = cat->color;
    updateColorButton();

    for (int i = 0; i < m_parentBox->count(); ++i) {
        if (m_parentBox->itemData(i).toInt() == cat->parentId) {
            m_parentBox->setCurrentIndex(i);
            break;
        }
    }
}

void CategoryEditorDialog::addCategory()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Введите название категории.");
        return;
    }
    Category c;
    c.name          = m_nameEdit->text().trimmed();
    c.parentId      = m_parentBox->currentData().toInt();
    c.isIncome      = m_incomeBox->isChecked();
    c.monthlyBudget = m_budgetSpin->value();
    c.color         = m_selectedColor;

    auto* dm = DataManager::instance();
    dm->addCategory(c);

    // Ранее здесь автоматически обновлялся лимит родителя — убрано.
    refreshTree();
}

void CategoryEditorDialog::editCategory()
{
    auto selected = m_tree->selectedItems();
    if (selected.isEmpty()) return;
    int id = selected.first()->data(0, Qt::UserRole).toInt();
    auto* cat = DataManager::instance()->findCategory(id);
    if (!cat) return;

    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Введите название категории.");
        return;
    }

    Category updated = *cat;
    updated.name          = m_nameEdit->text().trimmed();
    updated.parentId      = m_parentBox->currentData().toInt();
    updated.isIncome      = m_incomeBox->isChecked();
    updated.monthlyBudget = m_budgetSpin->value();
    updated.color         = m_selectedColor;

    auto* dm = DataManager::instance();

    // Просто обновляем категорию — не меняем лимит родителя автоматически
    dm->updateCategory(updated);

    refreshTree();
}

void CategoryEditorDialog::deleteCategory()
{
    auto selected = m_tree->selectedItems();
    if (selected.isEmpty()) return;
    int id = selected.first()->data(0, Qt::UserRole).toInt();
    auto* cat = DataManager::instance()->findCategory(id);

    auto ans = QMessageBox::question(this, "Удалить категорию",
                                     QString("Удалить категорию «%1»? "
                                             "Транзакции этой категории будут помечены как «без категории».")
                                         .arg(cat ? cat->name : QString::number(id)));
    if (ans != QMessageBox::Yes) return;

    DataManager::instance()->deleteCategory(id);
    refreshTree();
}
