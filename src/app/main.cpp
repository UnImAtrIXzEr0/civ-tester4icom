#include "app/mainwindow.h"
#include "core/about.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(civ::programName());
    QApplication::setApplicationVersion(civ::programVersion());

    civ::MainWindow window;
    window.show();
    return application.exec();
}
