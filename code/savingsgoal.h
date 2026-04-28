#ifndef SAVINGSGOAL_H
#define SAVINGSGOAL_H

#include <QString>
#include <QDate>

struct SavingsGoal {
    int     id            = 0;
    QString name;
    double  targetAmount  = 0.0;
    double  currentAmount = 0.0;
    QDate   deadline;
};

#endif // SAVINGSGOAL_H
