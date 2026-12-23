# Nachweis der Handle-Zuordnung

Untersucht wurden vorhandene Extraktionen aus dem offiziellen E320-Image `$0A8N000.FL1` für 8NET37WW v1.21. Die sechs im Detail untersuchten PE-Module liegen im dekomprimierten Inhalt des Firmware-Volumes am **FL1-Dateioffset** `0x190000`. Alle nachfolgend genannten Moduladressen sind **PE-RVAs** im jeweiligen extrahierten PE. An den gezeigten PE-Stellen entsprechen sie dem jeweiligen PE-Dateioffset. Werte mit vorangestelltem `+` sind Feld- oder Tabellenoffsets. [SHA-256 und Dateinamen](SHA256SUMS.txt)

| Modul | FFS-GUID |
| --- | --- |
| `PlatformSetupAdvancedDxe` | `CFEF94C4-4167-466A-8893-8779459DFA86` |
| `SystemHiiDatabaseDxe` | `348C4D62-BFBD-4882-9ECE-C80BB1C4783B` |
| `DxeMain` | `35B898CA-B6A9-49CE-8C72-904735CC49B7` |
| `SystemFrameworkHiiDatabaseDxe` | `AC3435BB-B1D3-4EF8-957C-8048606FF671` |
| `SystemFormBrowser2Dxe` | `BF646364-2ECE-4D9F-84C7-C33F28689363` |
| `LenovoBootMenuDxe` | `126A762D-5758-4FCA-8531-201A7F57F850` |

## Drei Identitäten und ihre Verknüpfung

| Symbol | Was der Binärcode belegt |
| --- | --- |
| `A` | EFI-Handle des Advanced-Publishers, `PlatformSetupAdvancedDxe:[0x40258]`. |
| `H` | HII-Handle der registrierten Advanced-Paketliste, `PlatformSetupAdvancedDxe:[0x40260]`. |
| `D` | EFI-Handle mit nativer Datenbank und String-Schnittstelle, angelegt über den lokalen Handle-Slot `[rsp+0x98]` in der Initialisierung von `SystemHiiDatabaseDxe`. |

Das ursprüngliche Advanced-ImageHandle steht separat bei `PlatformSetupAdvancedDxe:0x3FE48`. Die Registrierung übergibt den Wert aus dem Publisher-Slot `A`. Die Paketlisten-GUID und die FormSet-GUID sind hier identisch (`78D3BC87-78A3-4996-B813-1844050889F7`) und stellen die Identität des Formularbestands her. Die GUIDs repräsentieren keine EFI-Handle-Werte. [Bisheriger Metadatennachweis](../../hii-advanced-metadata/v0.1/README.md) · [Neuer IFR-Abgleich](../../e320-advanced-ifr/v0.1/README.md)

## Advanced-Publisher und Protokollinstallationen

Alle folgenden Boot-Services-Aufrufe im Advanced-Modul stammen aus der Tabelle bei `0x3FF68`. Die relevante Tabelle im Original-DXE-Kern bestätigt `+0x80` als `InstallProtocolInterface`, `+0x88` als `ReinstallProtocolInterface` und `+0x148` als `InstallMultipleProtocolInterfaces`.

| Fundstelle | Handle-Argument und Protokoll |
| --- | --- |
| `0x3BDFC–0x3BE0A → 0x3F0C4` | Der Caller nullt `[0x40258]` und übergibt dessen Adresse. Der Helfer setzt `*slot` bei `0x3F176` erneut auf null. Bei `0x3F183` zeigen `RCX` auf den Slot, `RDX` auf die Device-Path-GUID bei `0x3AAE0`, `R8=0` bezeichnet `EFI_NATIVE_INTERFACE` und `R9` zeigt auf den erzeugten Device Path. Die Vendor-GUID im Device Path stammt aus dem HII-Datenbank-GUID-Literal bei `0x3A978`. Der Code installiert den Device-Path-Protokolltyp. |
| `0x3BD6A`, `0x3BE0F–0x3BE2A` | Die Datenbankinstanz wird über `LocateProtocol` im Slot `0x40270` abgelegt. Für `NewPackageList(This, PackageList, DriverHandle, HiiHandleOut)` enthält `R8=A` den **Wert** aus `[0x40258]`. `R9=&H` zeigt auf den ausdrücklich anderen Slot `0x40260`. Das Paket enthält die Advanced-GUID aus `0x2F0`. |
| `0x3BE39–0x3BE40 → 0x3CD7C–0x3CDA2` | Config Access (`330D4706-F2A0-4E4F-A369-B66FA8D54385` bei `0x3AA60`). Der Helfer kopiert `A` in einen lokalen Parameter und übergibt dessen Adresse als `RCX`. `R8=0`, `R9=&0x3A0` zeigt auf die Config-Access-VTable. Solange `A` aus der erfolgreichen Device-Path-Installation non-NULL ist, bleibt der Handle-Wert gleich. Der Status des Device-Path-Helfers wird bei `0x3BE0F` nicht gesondert abgefangen. Ein Fehler dort erlaubt deshalb keine Aussage über eine vollständig gebundene Publisher-Instanz. |
| `0x3BE70–0x3BE96` | Privates Advanced-Interface (`821D8B77-246D-4E96-8E10-3467D56AB1BA` bei `0x2E0`). `RCX=&A`, `R8=0` und `R9` zeigt auf den 16-Byte-Metadatenblock, in den bei `0x3BE81` der Wert `H` an `+0x08` geschrieben wird. |
| `0x3CB24 → 0x3CBD8 → 0x3C9F8`, `0x3CA68/0x3CA98` | Separater Config-Access-Callback-Zweig. Er kann die GUID `217156CA-424F-4B32-86EE-B5E0455ED85E` aus `0x3A9C0` auf `A` mit NULL-Interface installieren. Bei `EFI_INVALID_PARAMETER` folgt ein Reinstall derselben GUID mit NULL-Interfaces. Dieser eindeutige zusätzliche Installationspfad verwendet eine andere GUID. Die vollständige fachliche Semantik des Markers bleibt offen. |

Das native String-GUID-Literal `0FD96974-23AA-4CDC-B9CB-98D17750322A` liegt im Advanced-PE bei `0x3B0F0`. Die beiden aufgelösten Referenzen führen zu `LocateProtocol(StringGuid, NULL, &slot)`. Bei `0x3F02F` ist der Ausgabeslot `0x3FF88`, bei `0x3F23D` ist es `0x3FFC0`. Keiner dieser Aufrufe erhält `A`. Die anschließenden String-VTable-Zugriffe, beispielsweise `0x3F0A6` auf Slot `+0x10` und `0x3F489` auf Slot `+0x18`, belegen die Verwendung als Consumer. Der Modulscan ergab vier direkte Install-Single-Aufrufstellen (`0x3BE96`, `0x3CA68`, `0x3CDA2`, `0x3F183`) und keinen aufgelösten Install-Multiple-Aufruf im Advanced-PE. [Vorheriger String-Audit der VTable](../../hii-string-audit/v0.1/evidence.md#gemeinsame-adressen-und-veröffentlichung)

## Der native String-Publisher

**Statisch bestätigt.** Die native Initialisierung in `SystemHiiDatabaseDxe` bereitet bei `0x0D60` einen eigenen lokalen Handle-Slot mit dem Wert NULL vor. `0x0DC6` lädt seine Adresse in `RCX`, `0x0DDA` ruft `InstallMultipleProtocolInterfaces` auf. Die Varargs bestehen auf x64 aus folgenden GUID/Interface-Paaren. Der Nullabschluss steht bei `[rsp+0x58]` und wird durch `0x0D5A` gesetzt.

| Speicherort beim Aufruf | Protokoll und Schnittstelle |
| --- | --- |
| `RDX / R8` | HII Image GUID bei `0x0490`, Interface bei `0x02F8`. |
| `R9 / [rsp+0x20]` | HII Font GUID bei `0x04B0`, Interface bei `0x02D8`. |
| `[rsp+0x28] / [rsp+0x30]` | **HII String GUID bei `0x04A0`, VTable bei `0x0320`.** |
| `[rsp+0x38] / [rsp+0x40]` | **HII Database GUID bei `0x04D0`, VTable bei `0x0348`.** |
| `[rsp+0x48] / [rsp+0x50]` | HII Config Routing GUID bei `0x04C0`, Interface bei `0x03A0`. |

**Warum die Handle-Werte verschieden sind.** In `DxeMain` enthält die Boot-Services-Tabelle bei `0x0290` den Einzelinstaller `0x5454` im Slot `+0x80` und die Mehrfachinstallation `0x5468` in `+0x148`. Der Mehrfachinstaller bewahrt denselben Handle-Slot über die gesamte Varargs-Liste und gibt ihn bei `0x5536–0x5539` an den Einzelinstaller weiter. Sein Device-Path-Sonderzweig um `0x54CA–0x552B` gilt nur für die Device-Path-GUID. In den fünf gezeigten Datenbank-Paaren fehlt sie. Der Einzelinstaller erreicht den gemeinsamen Worker `0x52C8`. Der Worker lädt `*Handle` bei `0x5366`. Für NULL legt `0x536F–0x53AF` ein neues EFI-Handle-Objekt an und `0x541B` speichert es zurück. Für non-NULL wird das bestehende Objekt verwendet. `D` und `A` stammen damit aus zwei getrennten erfolgreichen Neuallokationen. Die Advanced-Registrierung erfordert anschließend die bereits auffindbare native Datenbank. Ein gemeinsam genutztes Handle-Objekt ergibt sich aus diesen Initialisierungen nicht. [Vorherige Zuordnung der DXE-Tabelle](../../hii-string-audit/v0.1/evidence.md#boot-services)

## Wie der native String-Dienst die Advanced-Liste erreicht

`SystemHiiDatabaseDxe:0x49B0` ist der Datenbank-VTable-Einstieg für `NewPackageList`. Er speichert `DriverHandle` aus `R8` bei `0x49CB` in `R13` und bei `0x4A6E` im Datensatz an `+0x10`. `0x4AAB–0x4AAF` liefert den HII-Handle aus `record+0x18` an den Caller zurück. `GetPackageListHandle` bei `0x5634` sucht `H` bei `0x5658` und gibt bei `0x5671–0x5675` den gespeicherten EFI-Handle `A` aus. Die optionale Device-Path-Abfrage bei `0x4A88` ist `HandleProtocol` auf `A`. Der Folgepfad bei `0x4AA1 → 0x3F84` verarbeitet einen Device-Path-Paketeintrag und kann HII-Benachrichtigungen auslösen. Er ist keine String-Protokollinstallation.

Die Datenbank-VTable bei `0x0348` und die String-VTable bei `0x0320` adressieren dieselbe private Datenbank ab `0x02B0`. `NewPackageList:0x49EC` verwendet `DB_This−0x98`. `GetString:0x6ADB` verwendet `String_This−0x70`. Die Datensatzliste liegt folglich in beiden Fällen bei `0x02B8`, ebenso bei `GetLanguages:0x6D84` mit `String_This−0x68`. Die Drei-Wege-Zuordnung lautet damit:

```text
D  -> Datenbank-VTable / String-VTable -> gemeinsame Paketdatensatzliste
                                       H -> Advanced-Paketdatensatz -> A
A  -> Device Path / Config Access / private Advanced-Metadaten -> H
```

Der Browser bestätigt die Trennung der beiden Argumente. `SystemFormBrowser2Dxe:0x93F6–0x9404` sucht die native String-GUID bei `0x3910` global und schreibt den Schnittstellenzeiger nach `0x25578`. Im Titelpfad `0x150C0 → 0x15128` kommt `This` aus `0x25578` (`RCX`). Der zuvor aus dem Menüeintrag übergebene HII-Handle geht gesondert in `R8`. Der Pfad belegt den Mechanismus der Titelauflösung, unabhängig davon, ob der betreffende Menüeintrag in einem konkreten Start angezeigt wird. [Vorheriger Browsernachweis](../../hii-advanced-metadata/v0.1/README.md#browser-verwendung-und-nachgewiesene-schreibzugriffe)

## Weitere unmittelbar beteiligte Module

- `SystemFrameworkHiiDatabaseDxe` bezieht das native String-Interface bei `0x0FCA–0x0FD3` über `LocateProtocol` und speichert es bei `0xC4D8`. Seine Mehrfachinstallation bei `0x7465` verwendet den Handle-Slot des von ihm verwalteten Datensatzes (`&record[+0x20]` bei `0x7450`). Sie veröffentlicht Device Path (`0x0AD8`) und Config Access (`0x0AA8`). Die drei einzeln nachverfolgten Installationen bei `0x106D`, `0x1095` und `0x122C` verwenden GUID-Literale bei `0x09F8` oder `0x0240`. Keiner dieser GUID-Werte entspricht der nativen String-GUID.
- `SystemFormBrowser2Dxe` referenziert die Marker-GUID im `RegisterProtocolNotify`-Pfad bei `0x960E–0x961C`. `LenovoBootMenuDxe` registriert bei `0x66BE–0x66C5` ebenfalls für den Marker und fragt ihn bei `0x9CC4–0x9CCD` per `LocateProtocol` ab. Dessen separate String-GUID-Referenz bei `0x1160E–0x11617` führt zu einem globalen `LocateProtocol`. Diese Referenzen sind Verbraucherpfade für die beiden GUIDs und liefern keinen Nachweis einer String-Installation am Advanced-Publisher.

## Grenzen und Prüfergebnisse

Ein Scan der **333 PE-Dateien, zwei TE-Dateien und 275 DEPEX-Dateien** suchte vollständige EFI-Bytefolgen der nativen String-GUID, der privaten Advanced-GUID und der Advanced-Paketlisten-GUID. Für die String-GUID gab es 24 PE- und fünf DEPEX-Treffer. In 18 PE-Modulen verweisen die aufgelösten direkten GUID-Referenzen auf den `LocateProtocol`-Slot. Im Datenbanktreiber belegt der direkte Verweis die Mehrfachinstallation. Fünf weitere PE-Dateien enthielten das GUID-Literal ohne zugeordnete direkte RIP-Referenz im Scan (`LenovoSetupConfigDxe`, `LenovoSetupDateTimeDxe`, `LenovoSetupRestartDxe`, `SystemBootManagerDxe`, `SystemHiiImageDisplayDxe`). Die private Advanced-GUID und die Advanced-Listen-GUID fanden sich vollständig nur im Advanced-Modul. Literalsuche und direkte Querverweise erfassen keine aus Fragmenten zusammengesetzten GUIDs oder dynamischen Alias-Installationen. Eine DEPEX-Nennung belegt eine Abhängigkeit. Sie belegt keine Installation.

Der belegte normale Pfad trennt die beiden EFI-Handles. Eine weitergehende Aussage über alle späteren Bootphasen würde eine vollständige Auflösung dynamischer EFI- und HII-Benachrichtigungsziele und des tatsächlichen Laufzeitbestands erfordern. Diese Daten liegen hier nicht vor. Es wurden keine Firmware, Protokollmethoden oder EFI-Binaries ausgeführt und kein Gerätebericht geöffnet.

**Offline-Prüfung.** 37 adressierte Instruktionen, EFI-GUID-Bytes sowie Boot-Services- und HII-VTable-Einträge wurden zusätzlich per Hostskript abgeglichen. Der vorhandene Metadaten-Verifikator bestand mit Original-FL1 und den vorhandenen Extraktionen. Alle **14 bestehenden Hosttests** bestanden, einschließlich des Original-PE-Abgleichs und sechs Tests zur Sprachinventur. Die Belege lassen sich mit der vorhandenen Extraktion und GNU `objdump` 2.44 prüfen.

```sh
objdump -d -M intel --start-address=0x3bdfc --stop-address=0x3bea7 PlatformSetupAdvancedDxe.efi
objdump -d -M intel --start-address=0xd5a --stop-address=0xde0 SystemHiiDatabaseDxe.efi
objdump -d -M intel --start-address=0x52c8 --stop-address=0x55a0 DxeMain.efi
PYTHONDONTWRITEBYTECODE=1 python3 artifacts/hii-advanced-metadata/v0.1/verify_metadata.py /pfad/zur/extraktion
E320_EDK2=/pfad/zu/edk2 E320_ADVANCED_PE=/pfad/zu/PlatformSetupAdvancedDxe.efi \
  PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=efi/tools python3 -m unittest discover -s efi/tests -v
```
