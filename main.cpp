#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    //read in a filename from the command line
    QString filename=QString(argv[1]);


    MainWindow w(filename);
    w.show();
    return a.exec();
}

