# Architektur

## Plan und Komponenten

1. **Start und Ausgabe.** `Main.c` prüft das Profil, lässt `Output.c` das eigene FAT-USB-Bootvolume prüfen und veranlasst im passiven Profil eine Bestätigung. Erst dann entsteht ein neuer Ausgabeordner. Der JSON-Writer kodiert Texte und Statuscodes während der Ausgabe.
2. **Systeminventur.** `System.c` sammelt CPUID- und Firmwaredaten, Protokoll-GUIDs, PCI-IDs sowie ACPI- und SMBIOS-Daten. ACPI erfolgt über ACPI SDT und SMBIOS über das gleichnamige Protokoll. Die Konfigurationstabellen-GUIDs sind separat sichtbar, insbesondere wenn ein Dienst fehlt.
3. **Variablen.** `Variables.c` enumeriert GUID und Name und liest mit `GetVariable` nach einer Größenabfrage. Das Modell unterscheidet ENUM-Ende, Zugriffsfehler, Größenlimits und lesbare Nutzdaten.
4. **HII.** `Hii.c` inventarisiert HII und meldet das Ergebnis pro Handle. Der OVMF-Build kann getrennt davon einen Paketlistenpuffer exportieren. Er begrenzt Anzahl, Länge und Gesamtdaten und protokolliert Pakettypen und Längen. Jeder Rohcapture bleibt eine eigene Datei.
5. **Offline-Projektion.** `tools/hii.py` prüft am PC die Paketliste und dekodiert Forms und Strings. IFR-Knoten behalten Reihenfolge, Offset, Rohbytes, Eltern- und END-Bezüge. Die Advanced-Projektion verbindet die Knoten mit Fragen, Referenzen, VarStores, Bedingungen, Optionen und Defaults. Expression-Operanden bleiben reine Daten. Das Modell übernimmt die Schnittstelle des vorhandenen Viewers. Der bisherige JSON-Datensatz und der Viewer werden nicht geändert.

## Datenformate

- `report.json` verwendet `e320.inspector.report` Version 1 und trägt das tatsächliche Profil. Die Abschnitte nennen Rückgabewerte als Hexcode und Text. Variablenwerte, wenn lesbar, sind Hexbytes. Fehlende Protokolle und unterbundene Captures führen zu Statusangaben an der jeweiligen Stelle.
- `hii-inspection.json` verwendet `e320.inspector.hii` Version 1. `structural` bezeichnet einen dekodierten IFR-Scope-Baum. `raw-only` bezeichnet andere Pakettypen. String-Pakete können `decoded`, `partial` oder `malformed` sein. Rohdateien bleiben bei Dekodierfehlern erhalten.
- `HII-####-advanced.json` verwendet `e320.advanced.ifr` Version 1. Die IDs und Offsets beziehen sich auf die exportierte Paketliste. Sie unterscheiden sich daher von PE-Dateioffsets des Referenzdatensatzes. Für den Vergleich verwendet das Werkzeug Form-, Frage- und VarStore-IDs sowie Sprachmenge und Bedingungstypen. Es ersetzt keine semantische Prüfung geänderter IFR-Operanden.
- Die String-Dekodierung unterstützt UCS-2/UTF-16, Skip-Blöcke und Duplikate. Weitere Blöcke wie SCSU werden mit Position als teilweise dekodiert protokolliert. Das Live-Modell enthält keine behaupteten aktuellen Gerätewerte für Fragen. Zahlen im IFR sind Deklarationen oder explizite Defaults.

Der bisherige Offline-Exporter des Arbeitsbereichs arbeitet auf einem bestimmten PE-Modul mit festen Offsets. Der Laufzeitpfad verwendet deshalb einen eigenen begrenzten Paketlisten-Reader und die bestehende Viewer-Schnittstelle. Der optionale Regressionstest vergleicht alle Form-IDs, Sprachtexte, VarStore-GUIDs und Frage-IDs über dieselben Originalpaketbytes.
