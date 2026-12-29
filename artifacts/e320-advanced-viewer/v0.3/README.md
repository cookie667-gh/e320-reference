# E320 Advanced Viewer v0.3

Eigenständige x64-UEFI-Anwendung mit eingebettetem Katalog des Advanced-FormSets `78D3BC87-78A3-4996-B813-1844050889F7` aus `PlatformSetupAdvancedDxe` des ThinkPad Edge E320. Die Anwendung verwendet die UEFI-Textkonsole und kann auf anderer x64-UEFI-Firmware im statischen Katalogmodus starten.

## Bedienung

Das FAT32-MBR-Abbild enthält die Anwendung unter `EFI/BOOT/BOOTX64.EFI`. Die einzelne EFI-Datei kann auch unter diesem Pfad auf ein geeignetes USB-Medium kopiert werden. Erforderlich sind x64-UEFI-Boot und eine Firmwarekonfiguration, die den Start der unsignierten Anwendung zulässt. Nach Nutzerangabe startete v0.2 auf einem echten E320, einschließlich Formularnavigation und Untermenüs. v0.3 wurde am E320 noch nicht getestet.

- Pfeiltasten wählen ein Formular oder einen Eintrag. Eingabe öffnet das Formular beziehungsweise folgt einem bekannten Formularverweis.
- Bild auf und Bild ab blättern durch Optionen und Details des gewählten Eintrags. Die Anzeige bleibt auf der ersten oder letzten Seite stehen.
- `C` wechselt zwischen Formularbedingungen und Eintragsdetails. Die Form-ID bleibt im Kopf sichtbar, auch bei gleichnamigen Formularen.
- Esc geht zur Formularübersicht zurück und beendet dort die Anwendung.

## Optionen und Gerätewerte

Optionen stehen untereinander in IFR-Reihenfolge mit Dezimalwert, Hexwert und Originalbeschriftung. `[*]` kennzeichnet nur einen eindeutigen Vergleich mit einem gelesenen Speicherwert. Bei einem fehlenden oder keinem passenden Wert zeigt der Viewer den Grund an. Mehrdeutige Zuordnungen bleiben ohne Markierung. Die Markierung sagt nichts über die Sichtbarkeit im Lenovo-Setup aus. Ein leeres Label wird als solches gekennzeichnet.

Die Konsole nutzt bis zu 80 Spalten und 25 Zeilen für eine kompakte Seitengröße. Lange Beschriftungen, Hilfetexte und Bedingungen werden umgebrochen. Die Konsole benötigt mindestens 40 Spalten und 12 Zeilen. Die verfügbare Firmware-Schrift bestimmt, welche nicht-ASCII-Zeichen tatsächlich darstellbar sind.


Alle 35 Formulare ab Startformular `0x0001`, 419 Fragen, 20 zusätzliche Statements und 900 Optionen sind enthalten. Die Oberfläche zeigt englische Prompts und Hilfetexte aus dem vorhandenen Datensatz. Fragen lassen sich über Question-ID, IFR-PE-RVA und gegebenenfalls VarStore, Byteoffset und Feldbreite zurückverfolgen. Die 648 übernommenen Bedingungen sind über ihre IFR-Position, ihren Ausdruck und ihre Zuordnung einsehbar. Ihr Ergebnis bleibt unbekannt. Die Kataloganzeige trifft keine Aussage über Sichtbarkeit oder Änderbarkeit im Lenovo-Setup.

Für 358 Fragen aus `Setup` und 10 aus `System` kann die Anwendung einen 1, 2 oder 4 Byte breiten Little-Endian-Rohwert anzeigen. Bekannte Optionswerte stehen daneben. Textfelder, Aktionen, Referenzen, unbestätigte EFI-VarStore-Zuordnungen und nicht unterstützte Kodierungen erhalten keinen Gerätewert. Ein Fehler bei einer der beiden Variablen sperrt nur deren Werte.

## Firmwareprüfung

Die aus v0.2 übernommene Firmwareprüfung vergleicht Länge und jedes Byte einer von zwei belegten Darstellungen der BIOS-Version 8NET37WW v1.21:

- `8NET37WW (1.21)` ist die kanonische Darstellung.
- `8NET37WW (1.21 )` ist für ein E320 12985UG mit BIOS-Datum 16.07.2013 und SMBIOS 2.6 als Systeminformationszeile dokumentiert. [Gerätebericht vom 26. Juli 2018](https://www.bios-mods.com/forum/Thread-REQUEST-Lenovo-ThinkPad-Edge-E320-8NETxxWW-Whitelist-Removal?pid=142015#pid142015)

Der SMBIOS-2.x-Tabellenbereich muss genau einen BIOS-Informationsdatensatz, gültige Stringindizes und einen abschließenden Typ-127-Datensatz enthalten. Typ 127 muss exakt am deklarierten Tabellenende stehen. Die Datensatzanzahl muss mit dem SMBIOS-Einstiegspunkt übereinstimmen. Fehlt die Bestätigung, bleibt der statische Katalog verfügbar, und der Variablenpfad wird übersprungen.

Der Variablenzugriff und die SMBIOS-Prüfung entsprechen [v0.2](../v0.2/README.md).

## Reproduktion

Vom Repository-Stamm aus mit der in [efi/README.md](../../../efi/README.md) beschriebenen EDK-II-Umgebung bauen:

```sh
efi/AdvancedViewer/build.sh /path/to/edk2 /path/to/build-output
python3 efi/tools/make_media.py /path/to/build-output/E320AdvancedViewer.efi /path/to/new-image.img
```

Der Kataloggenerator verbindet die sechs TSV-Dateien in [e320-advanced-ifr/v0.1](../../e320-advanced-ifr/v0.1/) mit dem bestehenden [IFR-JSON](../../../results/advanced-viewer-v1.json). Er prüft FormSet, Reihenfolge, eindeutige Referenzen, Speicherbreiten und Layout-Konsistenz vor dem Build. Werte, Typen, String-Token und Zuordnung der 900 Optionen werden gegen das IFR-JSON geprüft. Der generierte Header enthält die SHA-256-Werte der Eingaben in seinem Vorspann.

| Quelle | SHA-256 |
| --- | --- |
| `forms.tsv` | `2d581e33a73c0599fed6671c8abf857aef1274075f6724462f8b454dd3d178e2` |
| `questions.tsv` | `39cd0c9117737367ff6276b769a100a77613a2f8c1ae2772a3292269eefbb61b` |
| `options.tsv` | `583a31084d3f6aadb3f576407bfb48a90d09c26cf4ba3d9bf575fbacc06935f9` |
| `statements.tsv` | `3158bedf6147146b670f288c525d3f86a8b2de0725a453619081d4fc250861da` |
| `varstores.tsv` | `6bdb4d8b9ae21698179e32114cebee18902b65a1670216c2a0de0d8bcc990d07` |
| `conditions.tsv` | `727e3eefe530606cb88535ac222b34c0763aa52daf14cb202f870b10d5560f4e` |
| `advanced-viewer-v1.json` | `490e6430f0ecb43f6c246cd22f52a0b0d84846e14431dc9502a60ca0f323c5ee` |

[Testergebnisse](test-results.txt) · [Sicherheitsprüfung](safety-audit.md) · [Prüfsummen](SHA256SUMS.txt)
