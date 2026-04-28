#ifndef UTILS_H
#define UTILS_H

#include <QString>
#include <QLocale>

static inline QString formatMoney(double v, int decimals = 2)
{
    QLocale loc;
    QString s = loc.toString(v, 'f', decimals);
    s.replace(' ', QChar(0x202F));
    return s;
}

#endif // UTILS_H
