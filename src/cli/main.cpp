#include "core/about.h"
#include "core/portlist.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    QCoreApplication::setApplicationName(civ::programName());
    QCoreApplication::setApplicationVersion(civ::programVersion());

    QCommandLineParser parser;
    parser.setApplicationDescription(civ::independenceNotice(civ::Language::English));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption listPorts(QStringLiteral("list-ports"),
                                       QStringLiteral("Lists the serial ports."));
    parser.addOption(listPorts);
    parser.process(application);

    if (parser.isSet(listPorts)) {
        QTextStream out(stdout);
        const auto ports = civ::availablePorts();
        for (const civ::PortInfo &port : ports)
            out << port.label() << '\n';
        return 0;
    }

    // Running saved sequences follows in package P18.
    parser.showHelp();
}
