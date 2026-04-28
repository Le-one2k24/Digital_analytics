#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <QString>
#include <QDate>

enum RecurrenceType {
    RecNone = 0,
    RecMonthly = 1,
    RecEvery3Months = 2,
    RecYearly = 3,
    RecCustomDays = 4
};

struct Transaction {
    int     id          = 0;
    QDate   date        = QDate::currentDate();
    double  amount      = 0.0;
    int     categoryId  = -1;
    QString description;
    bool    isRecurring = false; // пометка, что транзакция является частью регулярного потока

    // --- новые поля для правил повторения (для исходной транзакции) ---
    RecurrenceType recurrenceType = RecNone;
    int            recurrenceDays = 0;      // если RecCustomDays
    QDate          recurrenceEnd;           // пустая = бесконечно
    bool           recurrenceGenerateInstances = true; // генерировать экземпляры

    // Для сгенерированных экземпляров: ссылка на исходную регулярную транзакцию
    int recurringParentId = -1;
};

#endif // TRANSACTION_H
