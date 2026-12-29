# Progress log / Fortschrittsprotokoll

One entry per run and per hold-point report, newest at the top. English first, German below.
Ein Eintrag je Lauf und je Rückmeldung an einem Haltepunkt, neuester oben. Englisch zuerst, Deutsch darunter.

Plan and rules: [PAKETPLAN.md](PAKETPLAN.md)

## Entry format / Eintragsformat

```
### YYYY-MM-DD HH:MM · P0x (or H1–H4) · complete | partial | waiting for test
- Done:
- Open / next run continues at:
- Observations:
- Commit:

- Erledigt:
- Offen / nächster Lauf macht weiter bei:
- Auffälligkeiten:
```

## Entries / Einträge

### 2026-12-29 09:50 · P02 · complete
- Done: GitHub Actions workflow for Linux x86_64 on Ubuntu 24.04 (build with warnings as errors, unit tests, AppImage, start on a virtual display); first run successful. The AppImage is attached to every run as an artifact for 30 days, no release. Script `packaging/linux/build-appimage.sh`, tools pinned by version and checksum.
- Open / next run continues at: P03 (serial transport).
- Observations: At the user's suggestion, Linux first; Windows and Raspberry Pi moved to P02b after hold point H1. The AppImage contains only the desktop application, not the command-line program (P18). It has not yet been started on a real desktop.
- Commit: `P02: build pipeline for Linux, AppImage`

- Erledigt: GitHub-Actions-Ablauf für Linux x86_64 unter Ubuntu 24.04 (Build mit Warnungen als Fehler, Unit-Tests, AppImage, Start auf virtuellem Bildschirm); erster Lauf erfolgreich. Das AppImage hängt 30 Tage als Artefakt an jedem Lauf, kein Release. Skript `packaging/linux/build-appimage.sh`, Werkzeuge mit Version und Prüfsumme festgelegt.
- Offen / nächster Lauf macht weiter bei: P03 (Transport seriell).
- Auffälligkeiten: Auf Vorschlag des Anwenders zuerst Linux; Windows und Raspberry Pi nach P02b hinter Haltepunkt H1 verschoben. Das AppImage enthält nur die Desktopanwendung, nicht das Kommandozeilenprogramm (P18). Auf einem echten Desktop wurde es noch nicht gestartet.
- Commit: `P02: build pipeline for Linux, AppImage`

### 2026-12-29 09:41 · P01 · complete
- Done: LICENSE (MIT), README (EN/DE), .gitignore, .gitattributes, CMake project with core library, desktop application, command-line program and unit tests. Version 0.1.0. Built on Ubuntu 24.04 x86_64 with GCC 13.3 and Qt 6.4.2; both tests passed; the desktop application starts (checked without a display).
- Open / next run continues at: P02 (build pipeline). Windows and arm64 are not built yet.
- Observations: The program is a skeleton; it opens no port and sends nothing. Minimum Qt version set to 6.4 (Ubuntu 24.04, Raspberry Pi OS Bookworm). Built at the user's request in a conversation, not in a nightly run.
- Commit: `P01: repository foundation`

- Erledigt: LICENSE (MIT), README (EN/DE), .gitignore, .gitattributes, CMake-Projekt mit Kernbibliothek, Desktopanwendung, Kommandozeilenprogramm und Unit-Tests. Version 0.1.0. Gebaut unter Ubuntu 24.04 x86_64 mit GCC 13.3 und Qt 6.4.2; beide Tests bestanden; die Desktopanwendung startet (ohne Bildschirm geprüft).
- Offen / nächster Lauf macht weiter bei: P02 (Build-Pipeline). Windows und arm64 sind noch nicht gebaut.
- Auffälligkeiten: Das Programm ist ein Gerüst; es öffnet keinen Port und sendet nichts. Qt-Mindestversion auf 6.4 festgelegt (Ubuntu 24.04, Raspberry Pi OS Bookworm). Auf Wunsch des Anwenders im Gespräch gebaut, nicht in einem Nachtlauf.
- Commit: `P01: repository foundation`
