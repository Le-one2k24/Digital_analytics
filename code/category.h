#ifndef CATEGORY_H
#define CATEGORY_H

#include <QString>
#include <QColor>

struct Category {
    int     id           = 0;
    QString name;
    int     parentId     = -1;   // -1 = корневая категория
    QColor  color        = QColor("#4682B4");
    bool    isIncome     = false;
    double  monthlyBudget = 0.0; // 0 = лимит не задан
};

#endif // CATEGORY_H