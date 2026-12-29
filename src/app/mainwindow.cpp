#include "app/mainwindow.h"

#include "core/about.h"

#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>

namespace civ {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("%1 %2").arg(programName(), programVersion()));
    resize(1100, 700);

    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("&About"), this, &MainWindow::showAbout);
}

void MainWindow::showAbout()
{
    const Language language = QLocale().language() == QLocale::German ? Language::German
                                                                      : Language::English;
    QMessageBox::about(this,
                       tr("About %1").arg(programName()),
                       QStringLiteral("%1 %2\n%3\n\n%4")
                           .arg(programName(),
                                programVersion(),
                                copyrightNotice(),
                                independenceNotice(language)));
}

} // namespace civ
