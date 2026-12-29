#include "core/about.h"

#include <QCommandLineParser>
#include <QCoreApplication>

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    QCoreApplication::setApplicationName(civ::programName());
    QCoreApplication::setApplicationVersion(civ::programVersion());

    QCommandLineParser parser;
    parser.setApplicationDescription(civ::independenceNotice(civ::Language::English));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(application);

    // Running saved sequences follows in package P18.
    parser.showHelp();
}
