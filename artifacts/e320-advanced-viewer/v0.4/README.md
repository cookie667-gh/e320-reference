# E320 Advanced Viewer v0.4

Eigenständige x64-UEFI-Anwendung mit eingebettetem Katalog des Advanced-FormSets `78D3BC87-78A3-4996-B813-1844050889F7` aus `PlatformSetupAdvancedDxe` des ThinkPad Edge E320. Die Anwendung verwendet die UEFI-Textkonsole und kann auf anderer x64-UEFI-Firmware im statischen Katalogmodus starten.

## Bedienung

Das FAT32-MBR-Abbild enthält die Anwendung unter `EFI/BOOT/BOOTX64.EFI`. Die einzelne EFI-Datei kann auch unter diesem Pfad auf ein geeignetes USB-Medium kopiert werden. Erforderlich sind x64-UEFI-Boot und eine Firmwarekonfiguration, die den Start der unsignierten Anwendung zulässt. Nach Nutzerangabe startete v0.2 auf einem echten E320, einschließlich Formularnavigation und Untermenüs. v0.4 wurde am E320 noch nicht getestet.

1. In der Formularübersicht mit Pfeil- oder Bildtasten wählen und mit Enter die Eintragsliste öffnen.
2. In der Eintragsliste zeigen `>`, der Eintragstyp und gegebenenfalls der aktuelle Dezimalwert die Auswahl und den Status. Enter öffnet die Details. Bei einem Untermenü öffnet ein weiteres Enter die im Detail angegebene Ziel-Form-ID.
3. In der Detailansicht blättern Bild auf und Bild ab durch Optionen, Rohwert, Hilfetext und Diagnosedaten. `C` in der Eintragsliste zeigt die Bedingungen des gesamten Formulars.
4. Esc geht jeweils eine Ansicht zurück. Aus einem Untermenü führt Esc zur Detailansicht des aufrufenden Links. Die Auswahl der übergeordneten Liste bleibt erhalten. Esc in der Formularübersicht beendet den Viewer.

Die beiden Formulare „HDD Configuration“ tragen `0x000F <0x0001` und `0x0037 <0x000F`. Die zweite ID ist jeweils die Eltern-ID. Das Öffnen eines Links verwendet dessen Ziel-ID aus den IFR-Daten.

## Optionen und Gerätewerte

Optionen stehen untereinander in IFR-Reihenfolge mit Dezimalwert, Hexwert und Originalbeschriftung. `[*]` kennzeichnet nur einen eindeutigen Vergleich mit einem gelesenen Speicherwert. Bei einem fehlenden oder keinem passenden Wert zeigt der Viewer den Grund an. Mehrdeutige Zuordnungen bleiben ohne Markierung. Die Markierung sagt nichts über die Sichtbarkeit im Lenovo-Setup aus. Ein leeres Label wird als solches gekennzeichnet.

Die Konsole nutzt bis zu 80 Spalten und 25 Zeilen für eine kompakte Seitengröße. Lange Beschriftungen, Hilfetexte und Bedingungen werden umgebrochen. Die Konsole benötigt mindestens 40 Spalten und 12 Zeilen. Die verfügbare Firmware-Schrift bestimmt, welche nicht-ASCII-Zeichen tatsächlich darstellbar sind.


Im ausgelieferten Katalog erscheinen 35 Formulare, 398 Fragen, 20 zusätzliche Statements und 895 Optionen. Der Build entfernt 21 Fragen und ihre fünf Optionen innerhalb nachweislich konstanter, wahrer `SUPPRESS_IF`-Bereiche. Der Filter stützt sich auf die Postfix-IFR-OpCodes und die belegten Body-/End-Grenzen. Konstantes `1 == 0` bleibt sichtbar. Leere Labels bleiben erhalten. Dynamische Bedingungen bleiben mit Originalausdruck, Offset und Referenzen in der Diagnose. Die Bedingungen werden am Gerät nicht ausgewertet.

Nach belegtem Firmwareprofil liest der Viewer nur `Setup` und `System` mit `GetVariable`. Er fragt zuerst die Größe ab. Je nach Variable sind 735 beziehungsweise 21 Byte Mindestgröße erforderlich. Die Obergrenze beträgt jeweils 4096 Byte. Bis zu drei Leseversuche behandeln eine explizit gemeldete Vergrößerung. Zwei erfolgreiche Lesevorgänge müssen in Länge, Attributen und Inhalt übereinstimmen. Dekodiert wird nur innerhalb der bestätigten Länge. Ist der Snapshot ungültig oder das Feld unlesbar, erscheint kein Wert und keine Optionsmarkierung.

Für 337 Fragen aus `Setup` und 10 aus `System` kann der Viewer einen 1, 2 oder 4 Byte breiten Little-Endian-Rohwert anzeigen. Die Optionsmarkierung berücksichtigt auch mehrdeutige Zuordnungen zu ausgeblendeten Optionen. Bedingungen, die die Sichtbarkeit im Lenovo-Setup steuern, bleiben davon unabhängig.

Die Konsolenfarben werden über `EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL.SetAttribute` gesetzt. Beim Verlassen stellt der Viewer das ursprüngliche Attribut wieder her. Fehlt Farbunterstützung, erhält die Darstellung ihre Textmarkierungen im monochromen Modus.

## Firmwareprüfung

Die aus v0.2 übernommene Firmwareprüfung vergleicht Länge und jedes Byte einer von zwei belegten Darstellungen der BIOS-Version 8NET37WW v1.21:

- `8NET37WW (1.21)` ist die kanonische Darstellung.
- `8NET37WW (1.21 )` ist für ein E320 12985UG mit BIOS-Datum 16.07.2013 und SMBIOS 2.6 als Systeminformationszeile dokumentiert. [Gerätebericht vom 26. Juli 2018](https://www.bios-mods.com/forum/Thread-REQUEST-Lenovo-ThinkPad-Edge-E320-8NETxxWW-Whitelist-Removal?pid=142015#pid142015)

Der SMBIOS-2.x-Tabellenbereich muss genau einen BIOS-Informationsdatensatz, gültige Stringindizes und einen abschließenden Typ-127-Datensatz enthalten. Typ 127 muss exakt am deklarierten Tabellenende stehen. Die Datensatzanzahl muss mit dem SMBIOS-Einstiegspunkt übereinstimmen. Fehlt die Bestätigung, bleibt der statische Katalog verfügbar, und der Variablenpfad wird übersprungen.

Die SMBIOS-Profilprüfung entspricht [v0.2](../v0.2/README.md).

## Reproduktion

Vom Repository-Stamm aus mit der in [efi/README.md](../../../efi/README.md) beschriebenen EDK-II-Umgebung bauen:

```sh
efi/AdvancedViewer/build.sh /path/to/edk2 /path/to/build-output
python3 efi/tools/make_media.py /path/to/build-output/E320AdvancedViewer.efi /path/to/new-image.img
```

Der Kataloggenerator verbindet die sechs TSV-Dateien in [e320-advanced-ifr/v0.1](../../e320-advanced-ifr/v0.1/) mit dem bestehenden [IFR-JSON](../../../results/advanced-viewer-v1.json). Er prüft FormSet, Reihenfolge, eindeutige Referenzen, Speicherbreiten und Layout-Konsistenz vor dem Build. Werte, Typen, String-Token und Zuordnung aller 900 Quelloptionen werden vor dem Filtern gegen das IFR-JSON geprüft. Der generierte Header enthält die SHA-256-Werte der Eingaben in seinem Vorspann.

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
