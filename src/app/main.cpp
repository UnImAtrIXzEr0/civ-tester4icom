#include "app/mainwindow.h"
#include "core/about.h"

#include <QApplication>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(civ::programName());
    QApplication::setApplicationVersion(civ::programVersion());

    civ::MainWindow window;
    window.show();
    QTimer::singleShot(0, &window, &civ::MainWindow::offerRecovery);
    return application.exec();
}
