#ifndef CATEGORYEDITORDIALOG_H
#define CATEGORYEDITORDIALOG_H

#include <QDialog>
#include "category.h"

QT_BEGIN_NAMESPACE
class QTreeWidget;
class QTreeWidgetItem;
class QLineEdit;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QPushButton;
QT_END_NAMESPACE

class CategoryEditorDialog : public QDialog
{
    Q_OBJECT
public:
    explicit CategoryEditorDialog(QWidget* parent = nullptr);

private slots:
    void addCategory();
    void editCategory();
    void deleteCategory();
    void onSelectionChanged();

private:
    void setupUi();
    void refreshTree();
    void updateColorButton();
    QTreeWidgetItem* itemForCategory(int id) const;
    Category selectedCategory() const;

    QTreeWidget*    m_tree       = nullptr;
    QLineEdit*      m_nameEdit   = nullptr;
    QComboBox*      m_parentBox  = nullptr;
    QCheckBox*      m_incomeBox  = nullptr;
    QDoubleSpinBox* m_budgetSpin = nullptr;
    QPushButton*    m_colorBtn   = nullptr;
    QPushButton*    m_addBtn     = nullptr;
    QPushButton*    m_editBtn    = nullptr;
    QPushButton*    m_deleteBtn  = nullptr;

    QColor m_selectedColor{QColor("#4682B4")};
};

#endif // CATEGORYEDITORDIALOG_H