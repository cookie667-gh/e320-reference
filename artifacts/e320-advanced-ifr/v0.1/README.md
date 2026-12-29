# ThinkPad Edge E320 · Advanced-IFR aus 8NET37WW v1.21

**Ergebnis.** Das offizielle Firmware-Image enthält **35 Advanced-Formulare, 419 Fragen, 20 Text- und Untertitelanweisungen sowie 11 VarStores**. Die neu extrahierten Daten stimmen bytegenau mit dem vorhandenen Offline-IFR überein. Kein SuppressIf, GrayOutIf oder DisableIf umschließt das FormSet als Ganzes. Der vom Nutzer gemeldete physische Befund `confirmed` stimmt mit der statischen Zuordnung des Advanced-Publishers überein. [Formulare](forms.tsv) · [Fragen](questions.tsv) · [Vorhandener IFR-Datensatz](../../../results/advanced-viewer-v1.json)

## Herkunft und Beweisgrad

| Objekt | Direkt im Hersteller-Image geprüft |
| --- | --- |
| `$0A8N000.FL1` aus 8NUJ13US | 4.460.544 Bytes. SHA-256 `782f83a785b0e360e6d5d7d48dae0c1a6f9da160d97bba26a2dc89d346457c51`. |
| `PlatformSetupAdvancedDxe.efi` | FFS-GUID `CFEF94C4-4167-466A-8893-8779459DFA86`. Rekursiv aus dem entpackten Inhalt des Volumes am FL1-Offset `0x190000` extrahiert. 263.648 Bytes. PE-SHA-256 `8cb314596358995db698d20a36d1ba046a141aade86242650e312136b7a1ed6a`. |
| HII Forms-Paket | Typ `0x02`, PE-Offset `0x2CBE4`, Länge `0xDCE4` einschließlich Paketkopf. SHA-256 `70ec0349249329855df6dd89664455fac1540e9bf4984131e7d8f28f06b64b24`. |
| FORM_SET | Opcode bei PE `0x2CBE8`, GUID ab `0x2CBEA`: `78D3BC87-78A3-4996-B813-1844050889F7`. Titel-Token `0x0002` → **Advanced**. Class-GUID `93039971-8545-4B04-B45E-32EB8326040E` (Platform Setup). |
| Paketliste und Titel | Paketlisten-GUID im PE bei `0x02F0`, gleicher GUID-Wert wie im FormSet. Die Felder haben getrennte Rollen. Titel und Einstellungsnamen stammen aus en-US. Weitere Pakete enthalten fr-FR, ja-JP und ko-KR mit 22, 22 und 38 fehlenden referenzierten Tokens. |

Die Spalte `pe` enthält **Dateioffsets im extrahierten PE**. `offset` in der Fragentabelle bezeichnet einen **Byteoffset innerhalb des jeweiligen Buffer-VarStores**. Weil das Modul im FL1 komprimiert eingebettet ist, gibt es für die gezeigten PE-Stellen keinen direkten FL1-Dateioffset.

**Abgleich mit dem physischen Befund.** Laut Nutzer war genau eine gültige Instanz des privaten Lenovo-Protokolls `821D8B77-246D-4E96-8E10-3467D56AB1BA` vorhanden und ihre HII-Zuordnung war `confirmed`. Das bedeutet Übereinstimmung der referenzierten Paketliste mit einer Inventurzeile und der EFI-Rückzuordnung. Statisch liegt die Paketlistenregistrierung im Advanced-Modul bei RVA `0x3BE2A` und die Veröffentlichung des privaten Interfaces auf demselben separaten EFI-Handle bei `0x3BE96`. Das Interface speichert bei `+0x08` den von diesem Registrierungsaufruf erhaltenen HII-Handle. Damit stützen sich Laufzeitbefund und statischer Publisher-Nachweis gegenseitig. Die GUIDs wurden hier aus den Herstellerbytes erneut verifiziert. `confirmed` allein ist kein Laufzeit-IFR- oder Loaded-Image-Nachweis. [Statische Metadatenanalyse](../../hii-advanced-metadata/v0.1/README.md) · [Bedeutung von confirmed](../../../efi/HII-INVENTORY.md#lenovo-advanced-metadaten)

## Menüstruktur und Einstellungen

Die Startform **Advanced Settings** (`0x0001`, PE `0x2CCE2`) enthält 13 Unterformularverweise. Bei 10 davon gibt es auf der Startseite keinen IFR-Bedingungsblock. Alle 34 Ziel-IDs der Navigation sind innerhalb desselben FormSets auflösbar. [Alle Titel und Navigationspfade](forms.tsv) · [Fragen](questions.tsv) · [Optionen](options.tsv) · [Texte](statements.tsv)

| Bereich | Geprüfte Beispiele mit Speicherbezug |
| --- | --- |
| Boot und ACPI | **USB Legacy** `Q0021` in `0x0002`, PE `0x2D59E`, Buffer `System` (`0x0002`) + `0x0014`, 1 Byte. ACPI ist separat in Form `0x0003` deklariert. |
| CPU und Energie | **CPU Flex Ratio Settings** `Q2732` in `0x0004`, PE `0x2E838`, `Setup` + `0x017D`, 1 Byte. **Turbo Mode** `Q0049` in `0x0005`, PE `0x2ECED`, `Setup` + `0x0193`, 1 Byte. |
| Laufwerke | **SATA Device** `Q005A` in `0x000F`, PE `0x2F6C5`, `Setup` + `0x005D`, 1 Byte. `0x0037` trägt ebenfalls den Titel „HDD Configuration“ und ist über „Software Feature Mask Configuration“ erreichbar. |
| Chipsatz und PCIe | Unter **South Bridge Configuration** (`0x0010`) liegen die SB-PCIe-Seite mit acht Root-Port-Seiten, SB USB, Azalia und Serial IRQ. In Form `0x0014` liegt **PCI Express Root Port 1** `Q00D8`, PE `0x33818`, `Setup` + `0x00D3`, 1 Byte. |
| Grafik, Speicher und Thermal | Eigene Formulare für Memory, System Agent, VT-d, DMI, Graphics, IGD, PEG sowie CPU- und Plattform-Thermal-Konfiguration. |
| Netzwerk und Plattformerweiterungen | **PCH Internal LAN** `Q0168` in Network Configuration `0x0011`, PE `0x39038`, `Setup` + `0x0043`, 1 Byte. Weitere Startseitenziele sind SMBIOS Event Log, AMT und ME. |

## VarStores, Datenbreiten und Bedingungen

| VarStore-ID | Deklaration | Belegte Belegung |
| --- | --- | --- |
| `0x0001` | Buffer `Setup`, GUID `4DFBBAAB-1392-4FDE-ABB8-C41CC5AD7D5D`, `0x307` Byte | 360 Fragen. |
| `0x0002` | Buffer `System`, GUID `E947FCF9-DD01-4965-B808-32A7B6815657`, `0x15` Byte | 10 Fragen. |
| `0x0003–0x0005` | Buffer `MeFwString`, `XtuNv7`, `IccString`, Größen `0x140`, `0x17`, `0x26C` | Deklariert und ohne direkte Fragebindung im Paket. |
| `0x0006–0x000B` | Sechs ältere 24-Byte-VARSTORE_EFI-Deklarationen, jeweils Attribute `0x00000003` | 12 als nur lesbar deklarierte SATA-/Festplattenstrings. VarStoreInfo bezeichnet hier einen Namens-Token (`0x030C` → `AdvancedPage`). Die sechs GUIDs unterscheiden die Variablen. |

Alle GUIDs und Deklarationsoffsets stehen in [varstores.tsv](varstores.tsv). Die 368 numerisch kodierten Fragen deklarieren **361 Ein-Byte-, sechs Zwei-Byte- und ein Vier-Byte-Feld**. Alle liegen innerhalb der deklarierten Puffergrenzen. Die einzige Überlappung zwischen diesen numerischen Feldern betrifft `Q00CF` und `Q00D8` bei `Setup + 0x00D3`, jeweils ein Byte. Die 14 STRING-Fragen deklarieren Zeichengrenzen. Eine vom IFR nicht ausgewiesene feste Bytebreite oder EFI-Variablengröße bleibt leer. Die 34 Referenzen und drei Aktionen verwenden Store-ID 0. Die Werte in den Default-Spalten und in der Optionstabelle sind statische Vorgaben und Auswahlwerte. Im Viewer-Modell ist jeder `current_value` unbekannt. [Fragen und Breiten](questions.tsv) · [VarStores](varstores.tsv)

**Bedingungen direkt aus dem IFR.** Die **299 Suppress-, 347 Gray-Out- und zwei Disable-Blöcke** beziehen sich auf enthaltene Anweisungen. Bedingungen können verschachtelt sein. Bei wahrer Bedingung wird der entsprechende Inhalt ausgeblendet, ausgegraut oder deaktiviert. [Vollständige Bedingungen](conditions.tsv)

- Startseite `0x0001`. Der Verweis auf SMBIOS Event Log wird bei `Q000D == 0` unterdrückt (PE `0x2D113`). AMT und ME werden jeweils unterdrückt, wenn `Q271E` bzw. `Q2718` ungleich 1 ist (PE `0x2D16E` und `0x2D1C9`).
- **Turbo Mode** wird bei deaktiviertem SpeedStep (`Q0047 == 0`) ausgeblendet und hängt zusätzlich von der Setup-Admin-Berechtigung ab. **LAN OPROM Selection** und **Wake on PCH LAN** hängen an `Q0168` und der Berechtigung.
- Die zwei Disable-Blöcke bei PE `0x33278` und `0x332A0` prüfen `Q00C2 == 0` (*Enable CRID*). Betroffen sind die als nur lesbar deklarierten Strings `Q00C3` und `Q00C4` bei `Setup + 0x01BF` und `+0x01C5`. Beide haben genau drei deklarierte Zeichen.

## Grenzen und offene Fragen

- **Abgeleitet.** Die Abhängigkeiten erklären, unter welchen Eingabewerten die Bedingungen greifen würden. Der statische Treiberpfad bei RVA `0x3CDB0` kann Grenzen und Vorgaben von `Q2732` vor der HII-Registrierung ändern. Daraus folgen keine gemessenen CPU- oder Einstellungswerte.
- **Offen.** Bytegleichheit des konkreten Laufzeit-IFR, aktive Berechtigungs- und Plattformwerte, tatsächlich angezeigte Seiten und Einbindung des Advanced-Reiters. Die Standard-Reiterliste des Lenovo-Browsers enthält die private Advanced-GUID nicht. Der Befund `confirmed` beantwortet die Zuordnung zur HII-Datenbank. [Browserpfad und Standardliste](../../hii-advanced-metadata/v0.1/README.md#browser-verwendung-und-nachgewiesene-schreibzugriffe)
- **Offline überprüft.** Der vorhandene `scripts/extract_firmware.py` mit `uefi_firmware` 1.17 extrahierte das PE erneut aus dem FL1. Die vorhandenen `scripts/ifr/advanced.py` und `viewer_model.py` aus den Projektdateien erzeugten die IFR-Tabellen und den Viewer-Datensatz bytegleich. Die übergebenen TSVs verwenden deren PE- und Store-Koordinaten. Die Bedingungstabelle lässt die simulierten Geräteszenarien aus und die Store-Tabelle ergänzt nur die aus dem geprüften JSON belegte Namensauflösung. **17 Viewer-Modelltests und acht HII-Parser-Tests bestanden.** Alle Prüfungen verarbeiteten Firmwaredateien und bestehende Offline-Belege.
