# Binärbelege und Offline-Prüfungen

## Herkunft

Ausgangsdatei `$0A8N000.FL1` aus Lenovo 8NUJ13US, 4.460.544 Bytes. Die drei Module stammen aus PE32-Sections im dekomprimierten Inhalt des Firmware-Volumes am **FL1-Dateioffset** `0x190000`. Das bestehende Extraktionsskript wurde mit dem Original erneut ausgeführt. Die Prüfsummen der neuen Extraktionen stimmen mit den vorhandenen Projektdateien überein. In den betreffenden PE-Sektionen stimmen PE-Dateioffset und RVA numerisch überein. Die Adressen der Methoden, Helfer und Tabellen unten sind **PE-RVAs** des jeweiligen Moduls. Sie sind keine Adressen im ursprünglichen FL1. [SHA256SUMS](SHA256SUMS)

| Verwendete Datei | FFS-GUID | Verwendung |
| --- | --- | --- |
| `SystemHiiDatabaseDxe.efi` | `348C4D62-BFBD-4882-9ECE-C80BB1C4783B` | Lenovo-VTable, drei Methoden und sämtliche lokalen Helfer für den geprüften Pfad |
| `DxeMain.efi` | `35B898CA-B6A9-49CE-8C72-904735CC49B7` | Statische Standardziele der verwendeten Boot-Services-Slots |
| `PlatformSetupAdvancedDxe.efi` | `CFEF94C4-4167-466A-8893-8779459DFA86` | Advanced-Stringpakete als begrenzter Offline-Referenzbestand |
| `results/advanced-viewer-v1.json` | FormSet `78D3BC87-78A3-4996-B813-1844050889F7` | Unabhängiger Abgleich der dekodierten Strings mit dem vorhandenen Viewer-Modell |

## Gemeinsame Adressen und Veröffentlichung

| RVA im Datenbankmodul | Beleg |
| --- | --- |
| `0x0DA0`, `0x0DAC`, `0x0DDA` | Die Initialisierung stellt die VTable-Adresse `0x0320` und die GUID-Adresse `0x04A0` für `InstallMultipleProtocolInterfaces` bereit. Das GUID-Literal bei `0x04A0` dekodiert zu `0FD96974-23AA-4CDC-B9CB-98D17750322A`. Die Initialisierung ist der statische Zuordnungsbeleg für die VTable. |
| `0x0328`, `0x0338`, `0x0340` | Je ein 64-Bit-Eintrag für `GetString` (`0x6A50`), `GetLanguages` (`0x6D20`) und `GetSecondaryLanguages` (`0x6E34`). |
| `0x26DC–0x26EE` | Nullprüfung und 64-Bit-Lesevergleich am HII-Objekt. |
| `0x6ADB–0x6B2D`, `0x6D84–0x6DBD`, `0x6EA6–0x6EDC` | Zugriff auf dieselbe DB-Liste relativ zum Interface. Die Handle-Vergleiche verwenden `Link−0x08`, die Paketobjektzeiger `Link−0x18`. Das Paketobjekt enthält die Stringliste bei `+0x48`. |
| `0xB8A0–0xB8B1`, `0xB8B4–0xB8CA`, `0xB8CC–0xB8DE` | ASCII-Länge ohne NUL, ASCII-Kopie mit NUL und Rückgabe des nächsten Zielbytes, ASCII-Länge mit NUL. |
| `0xBABC–0xBAEF`, `0xBCBC–0xBD20` | NUL-terminierte ASCII-Teilstringsuche und Sprachvergleich mit Trennerfällen. Die Vergleichszweige bei `0xBCE9–0xBD19` behandeln Zeilenende und `;` asymmetrisch. |

## Belegte Methodenzweige

| Methode | Call-Sites und beobachtete Operationen |
| --- | --- |
| `GetLanguages` | `0x6D6C → 0x26DC`. `0x6DBD → 0xB8CC`, Kapazitätsvergleich bei `0x6DC5`, Kopie bei `0x6DD5 → 0xB8B4`. `0x6DDD` setzt den Trenner, `0x6DF3` liefert die Gesamtgröße bei zu kleinem Puffer, `0x6E02` terminiert auf Erfolg. |
| `GetSecondaryLanguages` | `0x6E8E → 0x26DC`, `0x6EDC → 0xBCBC`, `0x6F08 → 0xBABC` mit dem ASCII-Suchwert `";"` aus `0x09B0`. `0x6F19 → 0xB8CC` zählt den Suffix. `0x6F2A → 0xB8B4` kopiert, `0x6F33` schreibt die nötige Größe. `0x6EED` liefert `EFI_INVALID_LANGUAGE`. |
| `GetString` | `0x6AC3 → 0x26DC`, `0x6B2D → 0xBCBC`, `0x6B5D/0x6B9E → 0x5E50`. `0x6B62` prüft auf `EFI_NOT_FOUND`. `0x6BA3–0x6BC4` bildet den Erfolg des zweiten Durchlaufs auf `EFI_INVALID_LANGUAGE` ab. |
| String-Worker | `0x5EB8 → 0x57AC` ermittelt den Block. `0x5EFB → 0x5730` führt zur Unicode-Ausgabe. `0x5764–0x578F` prüft Kapazität und schreibt die tatsächliche Größe. `0x5F0A/0x5F22/0x5F3B` führen zu ASCII-Längenprimitiven für die SCSU-Byteerweiterung. `0x5F72–0x5FDF` ist der optionale Ausgabe-Fontzweig. |
| Blocksucher | `0x5865` initialisiert zwei Stackbytes. `0x5877–0x5E4B` scannt Blöcke und wertet Token-IDs aus. `0x5DA2` liest eine Duplikatreferenz. `0x5D6C` liest den zweibytebreiten Skip-Zähler. `0x5B58–0x5D54` enthält weitere Blocktypen und den Sonderzweig. Die FONT-Bedingung steht bei `0x5BD2–0x5BEA`. Die RAM-sichtbaren Fontänderungen liegen bei `0x5CFB → 0xB7C4` und `0x5D0D`. |
| RAM-Fonthelfer | `0x9268` durchsucht Fontmetadaten und verwendet `0xB840` und `0xBAF0` für Längen- beziehungsweise Bytevergleiche. Der von `0x5CBD` mit NULL für die optionalen Suchargumente erreichte Zweig ruft `0xBAF0` bei `0x92E8` auf. `0xB7C4–0xB7D6` verkettet einen Knoten über vier Zeiger-Schreibzugriffe. |

## Boot Services

`SystemHiiDatabaseDxe:0x0BAB–0x0BAF` liest `SystemTable.BootServices` bei `+0x60` und speichert den Tabellenzeiger bei Modul-RVA `0xC5A8`. `DxeMain` enthält bei `0x04B0` den EFI-Systemtabellen-Header `IBI SYST`. Sein Eintrag bei `0x0510` verweist auf die durch `BOOTSERV` gekennzeichnete Standardtabelle bei `0x0290`. Diese Tabelleneinträge wurden aus den tatsächlich extrahierten PE-Bytes gelesen. Die statisch belegten Zuweisungen erfassen keine später ausgetauschten Slotwerte. [EFI-Tabellenvertrag](https://uefi.org/specs/UEFI/2.11/04_EFI_System_Table.html#efi-boot-services-table)

| Slot und Core-RVA | Belegte Wirkung und Call-Sites im Datenbankmodul |
| --- | --- |
| `+0x160` `CopyMem` → `0xB6D0` | RAM-Kopie mit Überlappungsbehandlung. `0x5787` benutzt den Caller-Zielpuffer. `0x58FD`, `0x59C1`, `0x5A3A`, `0x5AFF`, `0x5BA4`, `0x5BCC`, `0x5C0B`, `0x5C27`, `0x5C41`, `0x5D32`, `0x5D6C`, `0x5DA2` kopieren Paketfelder in Stacklokale oder Argumentkopien. `0x5C9B` und `0x5FDF` kopieren Fontdaten in RAM-Poolpuffer. |
| `+0x168` `SetMem` → `0xB6A0` | Byteweises RAM-Füllen über `0xB82C` und `0xC4C0`. `0x5865` verwendet es für Stackinitialisierung. `0xBBBA` nullt den von `0xBB90` angeforderten Poolpuffer. |
| `+0x40` `AllocatePool` → `0x7ED8` | `0xBB64` ruft den Slot bei `0xBB82` für `EfiBootServicesData` auf. `0x5C63`, `0x5CD4` und `0x5FC0` erreichen diesen Helfer über `0xBB90`. |
| `+0x48` `FreePool` → `0x80E0` | `0x5D10 → 0xBCA4`, dort indirekter Slotaufruf bei `0xBCB4`. |
| Laufzeitabhängige Grenzen in `DxeMain` | Poolfreigabe- bzw. Poolreservierungspfad über die Sperren `0x9254` und `0x9290`. `0x9050` kann `0x42D0` aufrufen. `0x4326` ist der indirekte EFI-Notify-Aufruf. `0x8FEB/0x8FF0` sind unterschiedliche indirekte Ziele bei Interrupt-Steuerung über das dynamische Interface. |

## Advanced-Paketprofil

Alle vier Pakete besitzen genau einen NUL-terminierten Primärcode. Geprüft wurden der Header, sämtliche Blöcke, der Abschluss am Paketende und die vollständige Stringtabelle gegen den bestehenden Datensatz. Im untersuchten Offline-Bestand gibt es keine Fontdefinitions-, SCSU- oder Duplikatblöcke. Der bekannte Titel ist Token `0x0002`.

| Sprachheader | PE-RVA | Vorhandene Stringblöcke `0x14` | Skip-Blöcke `0x21` | Titel und Größe einschließlich UTF-16-NUL |
| --- | --- | --- | --- | --- |
| `en-US` | `0x003C4` | 892 | 0 | Advanced, 18 Byte |
| `fr-FR` | `0x0E09D` | 820 | 19 | Avancé, 14 Byte |
| `ja-JP` | `0x1CAC3` | 820 | 19 | アドバンスト, 14 Byte |
| `ko-KR` | `0x24E2B` | 785 | 18 | 고급, 6 Byte |

Die erwartete Größe für eine kombinierte Sprachliste mit genau diesen vier Headern beträgt 24 Byte einschließlich Trennern und NUL. Die Reihenfolge am Gerät hängt von der aktiven Datenbankliste ab. Die statische Stringprüfung verwendet reguläre, bereits vorliegende Firmwarepakete. Sie schließt aus dem physischen Zuordnungsbefund weder Paketidentität noch Live-Statuscodes. [Advanced-IFR-Audit](../../e320-advanced-ifr/v0.1/README.md)

## Reproduktion und Ergebnis

1. Original-FL1 und die drei bereits extrahierten PE-Dateien anhand von [SHA256SUMS](SHA256SUMS) identifizieren. Die Dateinamen dort sind Basenamen. Die Viewer-Datei liegt unter `results/`. Die bestehende erneute Extraktion mit `scripts/extract_firmware.py` aus dem Analysebestand und `uefi_firmware` 1.17 ergab für alle drei PE-Dateien einen bytegleichen Vergleich. Die Extraktion arbeitete in einem eigenen Prüfverzeichnis.
2. VTable und Slots anhand der oben genannten 64-Bit-Felder prüfen. Für die Funktionsbereiche `objdump -d -M intel --start-address=<RVA> --stop-address=<Ende> <Modul>` verwenden. Geprüft mit GNU objdump 2.44 sowie einem getrennten Hostlauf mit Capstone 5.0.9 für die Call-Sites. Beide Dekodierungen bestätigen die direkten Aufrufe und die Boot-Services-Slotaufrufe der zentralen Helfer. Der aufrufende Modulcode und die flüchtigen, dynamisch gebundenen Kernpfade sind in [call-graph.md](call-graph.md) getrennt.
3. Bestehenden Parser mit dem vorhandenen Advanced-PE aus dem Repository-Stamm testen. Das Testprogramm liest die PE-Pakete und vergleicht den geparsten Bestand mit dem vorhandenen JSON. Der zusätzliche unabhängige Hostscan zählt die Blocktypen und vergleicht alle Texte mit denselben Sprachpaketen.

```sh
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=efi/tools \
  E320_ADVANCED_PE=/path/to/PlatformSetupAdvancedDxe.efi \
  python3 -m unittest discover -s efi/tests -v
```

**Ergebnis.** Acht von acht Hosttests bestanden, einschließlich des optionalen Original-PE-Abgleichs. Die getrennte Byteprüfung bestätigte VTable, DXE-Tabellenzuordnung und alle vier Paketprofile. Die Ausführung beschränkte sich auf Hostparser und Disassembler. Firmware, EFI-Anwendungen und Dienste wurden nicht ausgeführt.
