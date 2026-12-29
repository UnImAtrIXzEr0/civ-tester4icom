# civ-tester4icom

**English** · [Deutsch](#deutsch)

> civ-tester4icom is an independent open-source project by radio amateurs. It is not affiliated with, endorsed by, or reviewed by Icom Inc. or its subsidiaries. "Icom", "CI-V" and model names are trademarks or designations of Icom Inc. and are used here only to identify the equipment this software works with. All descriptions of commands and measurement conditions are our own wording; the manufacturer's original documentation is authoritative.

Open measurement and test program for Icom CI-V buses and equipment with a CI-V interface, for radio amateurs and developers of home-built accessories. Desktop application in C++17 with Qt 6.

**Status:** under construction. So far there are the adapter self-test, the bus monitor and the recording, tested on Linux only and not yet on real hardware. The program sends only the self-test pattern and, after a collision, the CI-V collision signal `FC`; it sends no commands. What is planned is described in the [specification](docs/SPECIFICATION.md); progress is recorded in the [package plan](docs/PAKETPLAN.md) and the [progress log](docs/STAND.md).

## Safety

The program is provided without warranty (see [LICENSE](LICENSE)). Sequences containing transmit-triggering commands are run at your own risk and only into a dummy load.

When a serial port is opened, the operating system can activate DTR and RTS for a moment before the program switches them off. Switch off USB SEND/keying via DTR or RTS in the radio before connecting.

## Building

Requirements: 64-bit system, C++17 compiler, CMake 3.22 or later, Ninja, Qt 6.4 or later. On Ubuntu 24.04:

```sh
sudo apt install g++ cmake ninja-build qt6-base-dev qt6-serialport-dev
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Programs: `build/src/app/civ-tester4icom` (desktop) and `build/src/cli/civ-tester4icom-cli` (command line).

## Structure

| Folder | Content |
| --- | --- |
| `src/core` | core library without user interface |
| `src/app` | desktop application |
| `src/cli` | command-line program |
| `tests` | unit tests |
| `packaging` | AppImage for Linux |
| `docs` | specification, package plan, progress log, approved UI draft |

## Licence

[MIT](LICENSE), Copyright (c) 2026 UnImAtrIXzEr0. Qt is used under its own licence.

---

## Deutsch

> civ-tester4icom ist ein unabhängiges, offenes Projekt von Funkamateuren. Es steht in keiner Verbindung zur Icom Inc. oder ihren Tochtergesellschaften und wird von diesen weder unterstützt noch geprüft. „Icom“, „CI-V“ und die Gerätebezeichnungen sind Marken bzw. Bezeichnungen der Icom Inc. und werden hier nur verwendet, um die Geräte zu benennen, mit denen das Programm zusammenarbeitet. Alle Beschreibungen von Befehlen und Messbedingungen sind eigene Formulierungen; maßgeblich sind die Originalunterlagen des Herstellers.

Offenes Mess- und Testprogramm für Icom-CI-V-Busse und Geräte mit CI-V-Schnittstelle, für Funkamateure und Entwickler von Eigenbau-Zubehör. Desktopanwendung in C++17 mit Qt 6.

**Stand:** im Aufbau. Bisher gibt es den Adapter-Selbsttest, den Busmonitor und den Mitschnitt, nur unter Linux und noch nicht an echter Hardware geprüft. Das Programm sendet nur das Selbsttest-Muster und nach einer Kollision das CI-V-Kollisionszeichen `FC`; Befehle sendet es nicht. Was geplant ist, steht in der [Spezifikation](docs/SPEZIFIKATION.md); den Fortschritt zeigen der [Paketplan](docs/PAKETPLAN.md) und das [Fortschrittsprotokoll](docs/STAND.md).

### Sicherheit

Das Programm wird ohne Gewährleistung bereitgestellt (siehe [LICENSE](LICENSE)). Abläufe mit sendeauslösenden Befehlen laufen auf eigene Verantwortung und nur in eine Kunstlast.

Beim Öffnen eines seriellen Ports kann das Betriebssystem DTR und RTS kurz aktivieren, bevor das Programm sie abschaltet. Vor dem Verbinden am Funkgerät USB SEND/Keying über DTR oder RTS ausschalten.

### Bauen

Voraussetzungen: 64-Bit-System, C++17-Compiler, CMake ab 3.22, Ninja, Qt ab 6.4. Die Befehle für Ubuntu 24.04 stehen oben unter [Building](#building).

### Struktur

| Ordner | Inhalt |
| --- | --- |
| `src/core` | Kernbibliothek ohne Oberfläche |
| `src/app` | Desktopanwendung |
| `src/cli` | Kommandozeilenprogramm |
| `tests` | Unit-Tests |
| `packaging` | AppImage für Linux |
| `docs` | Spezifikation, Paketplan, Fortschrittsprotokoll, freigegebener Oberflächenentwurf |

### Lizenz

[MIT](LICENSE), Copyright (c) 2026 UnImAtrIXzEr0. Qt steht unter eigener Lizenz.
