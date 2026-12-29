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

### 2026-12-29 10:25 · P06 · complete
- Done: Bus monitor with port selection, key figures, filters, address conflict warning, self-test panel with repetition every 30 min, automatic reconnection. Recording in blocks of at most 0.9 s with forced write, checksum per block, storage space limits, saving after a crash, re-loading. Port, recording and user interface run in separate threads; system sleep is prevented while recording. Version 0.2.0. Checked with a simulated adapter incl. abrupt termination of the program.
- Open / next run continues at: H1, intermediate test with the Pico by the user.
- Observations: Not yet tested on real hardware or over several hours. The jammer sequence (5 × FC, bus idle before and after) was compared with the CI-V Reference Manual v3.2, section 5-4. Not included yet: latency histogram (needs responses, P12), decoding of commands (P08), German user interface (P25), several ports at the same time and recording in the command-line program (P18). Until the self-test has determined the uncertainty, the monitor shows only the time of day in whole seconds.
- Commit: `P06: bus monitor, continuous recording`

- Erledigt: Busmonitor mit Port-Auswahl, Kennzahlen, Filtern, Warnung bei Adresskonflikt, Selbsttest mit Wiederholung alle 30 min, automatischem Wiederverbinden. Mitschnitt in Blöcken von höchstens 0,9 s mit erzwungenem Schreiben, Prüfsumme je Block, Speicherplatzgrenzen, Sichern nach Absturz, Wiedereinlesen. Port, Mitschnitt und Oberfläche laufen in getrennten Threads; während des Mitschnitts wird der Ruhezustand verhindert. Version 0.2.0. Geprüft mit nachgebildetem Adapter einschließlich hartem Abbruch des Programms.
- Offen / nächster Lauf macht weiter bei: H1, Zwischentest mit dem Pico durch den Anwender.
- Auffälligkeiten: Noch nicht an echter Hardware und nicht über mehrere Stunden geprüft. Die Jammer-Folge (5 × FC, Bus davor und danach frei) wurde mit dem CI-V Reference Manual v3.2, Abschnitt 5-4, verglichen. Noch nicht enthalten: Latenz-Histogramm (braucht Antworten, P12), Dekodierung der Befehle (P08), deutsche Oberfläche (P25), mehrere Ports gleichzeitig und Mitschnitt im Kommandozeilenprogramm (P18). Solange der Selbsttest die Unsicherheit nicht bestimmt hat, zeigt der Monitor nur die Uhrzeit in ganzen Sekunden.
- Commit: `P06: bus monitor, continuous recording`

### 2026-12-29 10:19 · P05 · complete
- Done: Adapter self-test with 60 probes (480 bytes) of 4 and 12 bytes at random intervals, fixed latency, jitter (type A), time grid (type B), U with k = 2, decision rule according to ILAC-G8, output formats for time values. The FTDI latency timer is read on Linux.
- Open / next run continues at: P06. Repetition every 30 min and display come with P06. Without echo no uncertainty is stated yet; the estimate from response times needs commands and follows after P08.
- Observations: In addition to the specification, the two probe lengths check the byte time on the bus: a wrong baud rate or an echo that does not come from the bus is reported instead of a wrong uncertainty. Open question for P12: the specification takes the smallest value as fixed latency; corrected response times then remain too large by (mean − minimum) on average.
- Commit: `P05: adapter self-test, measurement uncertainty`

- Erledigt: Adapter-Selbsttest mit 60 Proben (480 Byte) zu 4 und 12 Byte in zufälligen Abständen, feste Latenz, Jitter (Typ A), Zeitraster (Typ B), U mit k = 2, Entscheidungsregel nach ILAC-G8, Ausgabeformate für Zeitwerte. Der FTDI-Latenztimer wird unter Linux ausgelesen.
- Offen / nächster Lauf macht weiter bei: P06. Wiederholung alle 30 min und Anzeige kommen mit P06. Ohne Echo wird noch keine Unsicherheit angegeben; die Schätzung aus Antwortzeiten braucht Befehle und folgt nach P08.
- Auffälligkeiten: Zusätzlich zur Spezifikation prüfen die zwei Probenlängen die Bytezeit auf dem Bus: Eine falsche Baudrate oder ein Echo, das nicht vom Bus kommt, wird gemeldet, statt eine falsche Unsicherheit auszugeben. Offene Frage für P12: Die Spezifikation nimmt den kleinsten Wert als feste Latenz; korrigierte Antwortzeiten bleiben dann im Mittel um (Mittelwert − Minimum) zu groß.
- Commit: `P05: adapter self-test, measurement uncertainty`

### 2026-12-29 10:15 · P04 · complete
- Done: Frame parser without byte loss (frames, discarded data by reason, jammer), bus layer with bus-idle check, echo comparison, collision handling (abort, 5 × FC, back-off, max. 3 retries), counters independent of any buffer. Unit tests incl. random byte sequences and a simulated bus.
- Open / next run continues at: P05.
- Observations: Own definitions: a frame without continuation is closed after 100 ms (above the latency of common adapters), maximum frame length 1024 bytes, bus busy is reported after 5 s. An incomplete echo is treated as a collision, a completely missing echo is not.
- Commit: `P04: frame parser, echo, collision, jammer, run counters`

- Erledigt: Rahmenparser ohne Byteverlust (Rahmen, Verworfenes nach Grund, Jammer), Busschicht mit Prüfung auf freien Bus, Echovergleich, Kollisionsbehandlung (Abbruch, 5 × FC, Wartezeit, max. 3 Wiederholungen), Zähler unabhängig von jedem Puffer. Unit-Tests mit zufälligen Bytefolgen und nachgebildetem Bus.
- Offen / nächster Lauf macht weiter bei: P05.
- Auffälligkeiten: Eigene Festlegungen: Ein Rahmen ohne Fortsetzung wird nach 100 ms abgeschlossen (über der Latenz üblicher Adapter), größte Rahmenlänge 1024 Byte, belegter Bus wird nach 5 s gemeldet. Ein unvollständiges Echo gilt als Kollision, ein ganz fehlendes nicht.
- Commit: `P04: frame parser, echo, collision, jammer, run counters`

### 2026-12-29 10:13 · P03 · complete
- Done: Serial transport (8N1, no handshake, DTR and RTS switched off and read back; if that fails, the port is closed again), port list with adapter detection, timestamp source, transmit check point (only self-test pattern and FC). The command-line program lists ports with `--list-ports`. Tests with pseudo terminals. P03 to P06 are built in one go at the user's request.
- Open / next run continues at: P04. Port selection in the user interface comes with P06.
- Observations: The Linux kernel itself raises DTR and RTS for a moment when a port is opened; the program switches them off immediately afterwards but cannot prevent the pulse. Before connecting a radio, USB SEND/keying must be off in the radio. 1200 Bd is blocked for Raspberry Pi Pico adapters, because this setting with DTR off can restart the Pico in boot loader mode.
- Commit: `P03: serial transport, DTR/RTS off, port list`

- Erledigt: Serieller Transport (8N1, ohne Handshake, DTR und RTS werden abgeschaltet und zurückgelesen; gelingt das nicht, wird der Port wieder geschlossen), Portliste mit Adaptererkennung, Zeitstempelquelle, Prüfstelle fürs Senden (nur Selbsttest-Muster und FC). Das Kommandozeilenprogramm listet Ports mit `--list-ports`. Tests mit Pseudoterminals. P03 bis P06 werden auf Wunsch des Anwenders am Stück gebaut.
- Offen / nächster Lauf macht weiter bei: P04. Die Port-Auswahl in der Oberfläche kommt mit P06.
- Auffälligkeiten: Der Linux-Kernel setzt DTR und RTS beim Öffnen eines Ports selbst kurz aktiv; das Programm schaltet sie sofort danach ab, kann den Impuls aber nicht verhindern. Vor dem Anschluss eines Funkgeräts muss dort USB SEND/Keying ausgeschaltet sein. 1200 Bd ist für Raspberry-Pi-Pico-Adapter gesperrt, weil diese Einstellung bei inaktivem DTR den Pico im Bootloader neu starten kann.
- Commit: `P03: serial transport, DTR/RTS off, port list`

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
