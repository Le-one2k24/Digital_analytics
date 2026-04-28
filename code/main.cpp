#include "mainwindow.h"

#include <QApplication>
#include <QLocale>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("Домашняя бухгалтерия");
    a.setOrganizationName("MyBudget");
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));

    MainWindow w;
    w.show();
    return a.exec();
}
