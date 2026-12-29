#include "core/about.h"

#include "core/version.h"

namespace civ {

QString programName()
{
    return QStringLiteral("civ-tester4icom");
}

QString programVersion()
{
    return QStringLiteral(CIV_TESTER_VERSION);
}

QString copyrightNotice()
{
    return QStringLiteral("Copyright (c) 2026 UnImAtrIXzEr0");
}

QString independenceNotice(Language language)
{
    if (language == Language::German) {
        return QStringLiteral(
            "civ-tester4icom ist ein unabhängiges, offenes Projekt von Funkamateuren. Es "
            "steht in keiner Verbindung zur Icom Inc. oder ihren Tochtergesellschaften und "
            "wird von diesen weder unterstützt noch geprüft. „Icom“, „CI-V“ und die "
            "Gerätebezeichnungen sind Marken bzw. Bezeichnungen der Icom Inc. und werden "
            "hier nur verwendet, um die Geräte zu benennen, mit denen das Programm "
            "zusammenarbeitet. Alle Beschreibungen von Befehlen und Messbedingungen sind "
            "eigene Formulierungen; maßgeblich sind die Originalunterlagen des Herstellers.");
    }
    return QStringLiteral(
        "civ-tester4icom is an independent open-source project by radio amateurs. It is "
        "not affiliated with, endorsed by, or reviewed by Icom Inc. or its "
        "subsidiaries. \"Icom\", \"CI-V\" and model names are trademarks or designations of "
        "Icom Inc. and are used here only to identify the equipment this software works "
        "with. All descriptions of commands and measurement conditions are our own "
        "wording; the manufacturer's original documentation is authoritative.");
}

} // namespace civ
