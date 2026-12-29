# Lenovo Advanced-Metadatenprotokoll · statischer Nachweis

**Ergebnis.** Für BIOS **8NET37WW v1.21** ist die Zuordnung einer hier registrierten HII-Paketliste zu ihrem Publisher `PlatformSetupAdvancedDxe` direkt im Firmwarecode belegt. Der Treiber legt das Interface unter `821D8B77-246D-4E96-8E10-3467D56AB1BA` auf dem separaten EFI-Handle an und speichert darin exakt das Ergebnis seines `NewPackageList()`-Aufrufs. Die Zuordnung zu einem konkreten Handle aus einem realen Bericht und eine Verknüpfung zum ursprünglichen Loaded-Image-Handle bleiben offen. [Statische Belege](static-evidence.txt)

Untersucht wurden das offizielle `$0A8N000.FL1` sowie die vorhandenen Extraktionen. Adressen in diesem Bericht sind **RVAs im extrahierten PE**. An den genannten Stellen entsprechen sie den PE-Dateioffsets. Relative Feldpositionen tragen ein vorangestelltes `+`. [Hashes und Befehlsausgabe](static-evidence.txt)

## Direkt belegt

### Publisher und Datenlayout

`PlatformSetupAdvancedDxe.efi` trägt die FFS-GUID `CFEF94C4-4167-466A-8893-8779459DFA86`. Die private Protokoll-GUID liegt bei RVA `0x2E0`, ihre RIP-relative Referenz bei `0x3BE8C` führt zum Aufruf `InstallProtocolInterface()` bei `0x3BE96`. `RCX` zeigt auf den Slot des separaten EFI-Handles, `RDX` auf die Protokoll-GUID und `R9` auf den **Datenblock**. `R8` ist `EFI_NATIVE_INTERFACE`. Der Code fordert bei `0x3BE54–0x3BE5C` 16 Byte an und initialisiert den vollständigen Block vor der Installation. [Instruktionen des Publishers](static-evidence.txt)

| Offset | Breite | Inhalt und gesicherte Verwendung |
| --- | ---: | --- |
| `+0x00` | 4 Byte | Konstante `0x00000010` bei `0x3BE66`, gleich der Allokationslänge. Der identifizierte Browserpfad liest oder prüft dieses Feld nicht. |
| `+0x04` | 2 Byte | `0x0002` bei `0x3BE68`, aus `ESI = 2` bei `0x3BDC5`. Der Browser verwendet den Wert als HII-String-ID. Token `0x0002` ist im extrahierten en-US-Paket „Advanced“. |
| `+0x06` | 2 Byte | `0x0000` bei `0x3BE6C`, aus dem bei `0x3BD70` genullten `EBX`. Der Browser kopiert das Wort in seinen Menüeintrag. Die weitere Bedeutung ist ungeklärt. |
| `+0x08` | 8 Byte | `EFI_HII_HANDLE`, bei `0x3BE70–0x3BE81` aus dem Ausgabeslot von `NewPackageList()`. Der Browser vergleicht den Wert unmittelbar mit den HII-Handles seiner Eingabeliste. |

Die vier Felder belegen sämtliche 16 Byte der beobachteten Instanz. Der Block enthält weder eine VTable noch eine eingebettete FormSet-, Paketlisten- oder FFS-GUID. Die Paketlisten-GUID wird **separat** aus `0x2F0` an den Paketbau bei `0x3BDD6–0x3F250` übergeben. Sie entspricht hier der FormSet-GUID `78D3BC87-78A3-4996-B813-1844050889F7` im IFR ab `0x2CBE8` mit GUID-Bytes ab `0x2CBEA`. Die Titel-ID allein ist kein eindeutiger Identifikator einer Liste. [IFR-Referenz](../../../results/advanced-viewer-v1.json) · [Byte- und Instruktionsbelege](static-evidence.txt)

### Kette zwischen Paketliste, HII-Handle und separatem EFI-Handle

| Modul und Fundstelle | Nachvollziehbarer Datenfluss |
| --- | --- |
| Advanced `0x3B88A`, `0x3B928–0x3B948` | Der Einstieg speichert sein ursprüngliches ImageHandle im Slot bei `0x3FE48`. Ein Konstruktor aus der Tabelle bei `0x298` sucht Loaded Image auf genau diesem ImageHandle. Der Allokator bei `0x3B8CC–0x3B903` verwendet dessen `ImageDataType` für `AllocatePool()`. Dieses Feld der Loaded-Image-Schnittstelle fließt nicht in den Metadatenblock. |
| Advanced `0x3BE03–0x3BE2A`, `0x3F176–0x3F183` | Der Treiber initialisiert den separaten EFI-Handle-Slot bei `0x40258` mit NULL. Der Helfer versucht über Device Path ein EFI-Handle zu erzeugen. Das Ergebnis wird bei `0x3BE16` als `DriverHandle` übergeben. `R9` zeigt auf den getrennten HII-Ausgabeslot bei `0x40260`. Der Status des Device-Path-Helfers wird hier nicht separat ausgewertet. |
| Datenbank `0x49B0`, `0x4A6E`, `0x4AAB–0x4AAF` | `SystemHiiDatabaseDxe` speichert den erhaltenen EFI-Handle in `record+0x10` und gibt den HII-Handle aus `record+0x18` zurück. Die Liste ist am eingebetteten Link `record+0x20` verkettet (`0x26A1–0x26AD`). |
| Advanced `0x3BE40–0x3CDA2`, `0x3BE70–0x3BE96` | Config Access erhält denselben EFI-Handle-Wert. Bei Erfolg schreibt der Publisher das **Ergebnis** aus `0x40260` in das private Interface und installiert es über den EFI-Handle-Slot `0x40258`. Damit bezieht sich bei erfolgreicher regulärer Initialisierung das Interface auf exakt die registrierte Advanced-Liste. |
| Datenbank `0x5634–0x567A` | `GetPackageListHandle()` vergleicht den HII-Handle an `link-0x08` (`record+0x18`) und gibt den EFI-Handle an `link-0x10` (`record+0x10`) zurück. Das ergibt die unabhängige Rückzuordnung aus demselben Datenbankeintrag. |

Gezeigt ist der normale Erfolgsweg. Nach `NewPackageList()` können Config-Access-Installation, Blockallokation oder Installation des privaten Protokolls fehlschlagen. Auf diesen Rückwegen ist keine Rücknahme der HII-Registrierung zu sehen. Die Existenz der Paketliste ist daher mit einer fehlenden privaten Schnittstelle vereinbar. [Publisher und Datenbank](static-evidence.txt) · [Vorheriger Vergleich der EFI-Handles](../../hii-driver-correlation/v0.1/README.md)

### Browser-Verwendung und nachgewiesene Schreibzugriffe

`SystemFormBrowser2Dxe.efi`, FFS `BF646364-2ECE-4D9F-84C7-C33F28689363`, ruft beim Aufbau der Menüeinträge von `0x8C42` aus die Routine `0x7850` auf. Sie kopiert die übergebene HII-Handle-Liste. Der Browser sucht bei `0x78D2` das separate Protokoll `F5261E18-F373-40BA-87FD-7F1C300CBBFF`. Ist es vorhanden, entnimmt `0x78F3–0x7901` dem Interface den Zeiger auf die auszuwertende GUID-Liste. Bei einem Fehler wird die interne Liste ab `0x280` verwendet. Ihre sechs GUIDs enden mit einer Null-GUID bei `0x2E0`. Die private Advanced-GUID gehört zu keiner der sechs. [Defaultliste und Browser-Instruktionen](static-evidence.txt)

```text
# Pseudocode nach SystemFormBrowser2Dxe, 0x7850
candidates = copy(input_hii_handles)
protocol_guids = located_guid_array_or_builtin_default()
for protocol_guid in protocol_guids_until_zero_guid:
    meta = LocateProtocol(protocol_guid)
    if lookup_failed:
        continue
    for slot in candidates:
        if slot != NULL and slot == meta.u64_at_0x08:
            build_menu_entry(meta.u64_at_0x08,
                             meta.u16_at_0x04, meta.u16_at_0x06)
            slot = NULL  # Änderung ausschließlich an der Kopie
```

Der indirekte Verbraucher bei `0x793A` ruft `LocateProtocol()` mit der aktuellen Tabellen-GUID auf. Nach Erfolg folgen HII-Vergleich bei `0x79A4–0x79A8` und die Lesezugriffe auf `+0x06`, `+0x04` und erneut `+0x08` bei `0x79C1–0x79D4`. Der Aufruf `0x79D8 → 0x71B0` kopiert sie in ein **Browser-eigenes** Objekt bei `+0x18`, `+0x20` und `+0x22`. `0x7241 → 0x150C0` löst den Titel über `HiiString.GetString()` bei `0x15128` und `0x1519F` auf. Bei erfolgreicher Titelauflösung wird das Objekt bei `0x728B` in die Menüliste übernommen. `0x740B–0x742D` verbindet es über die übernommene HII-Handle-Kopie mit einem geladenen FormSet. Die Aktualisierungsroutine `0x1A3A0` liest den kopierten Handle und Titel-Token bei `0x1A3FF–0x1A40C` erneut. [Verfolgte Consumer-Instruktionen](static-evidence.txt)

In diesem Pfad sind die vier Publisher-Initialisierungen die belegten Schreibzugriffe auf den privaten Datenblock. `0x79E7` verändert einen Slot der **kopierten Eingabeliste** und `0x71B0` schreibt das Browser-eigene Menüobjekt. Der analysierte Browserpfad schreibt kein Feld des privaten Interfaces. Eine spätere Änderung oder Deinstallation des privaten Blocks ließ sich in der geprüften Referenzkette nicht identifizieren. Die generische FormSet-Initialisierung bei `0x8CD5 → 0x4670` erhält die ursprüngliche HII-Liste und benutzt später `GetPackageListHandle()` bei `0x86E3`. Sie ist von der Metadaten-Auswahl für Menüeinträge getrennt. [Vorherige Sicherheitsanalyse](../../../efi/HII-EXPORT-ANALYSIS.md) · [Belege](static-evidence.txt)

## Indirekt gestützt

- `+0x00` ist wahrscheinlich eine Größenangabe. Der Wert entspricht exakt der Allokation, die Reader-Routine interpretiert ihn aber nicht. Für die beobachtete Struktur sind daher Breite und Wert belegt, die allgemeine Feldsemantik bleibt abgeleitet.
- Im Suchbestand aus 333 PE-Dateien, zwei TE-Dateien und 275 DEPEX-Dateien findet sich die private GUID als vollständige Konstante ausschließlich im Advanced-PE, die alternative Listen-GUID ausschließlich im Browser-PE. Die Browserroutine würde das Advanced-Interface auswerten, **wenn** eine tatsächlich verwendete Liste dessen GUID enthält. Der generische Consumer belegt weder, dass ein Listenanbieter im konkreten Startkontext aktiv war, noch dass die private GUID dort ausgewählt wird. Der Literalscan deckt keine dynamisch zusammengesetzten GUIDs oder unbeobachteten Provider ab. [Suchumfang und Treffer](static-evidence.txt)
- Für eine spätere separat bewertete passive Zuordnung wäre die Kombination aus einer gültigen Instanz unter der privaten GUID, dem darin referenzierten HII-Handle und einem erfolgreichen Rückabgleich über `GetPackageListHandle()` ein starker Modulbeleg für diesen Firmware-Build. Das Vorhandensein der GUID allein oder die Titelzeichenfolge „Advanced“ reichen dafür nicht. Die vorhandene Inventur liest diesen privaten Block nicht. Der Befund betrifft die Identität der Liste und liefert keinen Export von IFR oder Konfigurationswerten. [Bisheriger Laufzeitabgleich](../../hii-correlation/v0.1/README.md)

## Ungeklärt

- Die allgemeine Bedeutung von `+0x06` nach dem Kopieren in den Menüeintrag und die Lebensdauer möglicher weiterer Instanzen. Für den geprüften Advanced-Publisher ist der Wert null.
- Die konkrete aktive GUID-Liste und der passende HII-Zeilenindex in der E320-Laufzeitinventur. Ein realer Abgleich derselben Instanz liegt für dieses Arbeitspaket nicht vor.
- Eine standardisierte Brücke zum **ursprünglichen ImageHandle**. Der separate EFI-Handle und der HII-Handle sind belegt. Der Datenblock enthält keinen EFI-ImageHandle und sein HII-Verweis identifiziert die Paketliste, nicht den Loader-Eintrag. Der statische Publisher-Nachweis und eine live geprüfte Loaded-Image-Zuordnung bleiben verschiedene Aussagen. [Bisherige Standardzuordnung](../../hii-driver-correlation/v0.1/README.md)

## Reproduktion und Prüfungen

```sh
PYTHONDONTWRITEBYTECODE=1 python3 artifacts/hii-advanced-metadata/v0.1/verify_metadata.py \
  /pfad/zur/e320-extraktion --fl1 '/pfad/zum/8NET37WW/$0A8N000.FL1'
E320_ADVANCED_PE=/pfad/zur/e320-extraktion/PlatformSetupAdvancedDxe.efi \
  PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=efi/tools python3 -m unittest discover -s efi/tests -v
```

Das Skript verwendet Python 3 und GNU `objdump`. Es liest die vorhandenen Dateien und gibt Hashes, GUID-Treffer und ausgewählte Instruktionen aus. Der erneute Lauf mit der FL1-Datei aus dem Übergabestand erzeugte bytegleiche Belege. Alle drei untersuchten PE-Dateien waren in der zweiten vorhandenen Extraktion bytegleich. Die acht vorhandenen Hosttests bestanden, einschließlich des Vergleichs des extrahierten Advanced-Pakets mit dem Offline-IFR. Alle Prüfungen waren offline. Es wurden weder der Inspector noch Firmwarecode ausgeführt. [Belegdatei](static-evidence.txt) · [Prüfskript](verify_metadata.py)
