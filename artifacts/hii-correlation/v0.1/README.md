# E320 · Passive HII-Inventur und Offline-IFR

**Ergebnis.** Die 35 Advanced-Formulare lassen sich im Lenovo-Image eindeutig einem FormSet aus `PlatformSetupAdvancedDxe` zuordnen. Eine frühere E320-Probe meldete genau diese FormSet-GUID als vorhanden. Für die spätere Inventur liegen im geprüften Arbeitsbestand nur die vom Nutzer genannten **22 HII-Handles** vor. Weder der ursprüngliche reale `report.json` noch eine bereinigte Tabelle der 22 Einträge war verfügbar. Daher lässt sich ihre Zuordnung zu den einzelnen HII-Handles, Treibern oder Formularen nicht verifizieren. Es wurde kein neuer Laufzeitdatensatz erzeugt. [Offline-IFR](../../../results/advanced-viewer-v1.json) · [Inventurschema](../../../efi/HII-INVENTORY.md)

## Herkunft und Reichweite der Belege

| Quelle | Belastbare Aussage |
| --- | --- |
| Spätere passive E320-Inventur | **Nutzerangabe:** 22 HII-Handles. Ohne `all_status`, `forms_status`, `truncated` und die Einträge bleibt offen, wie viele durch `ALL` bestätigt oder zusätzlich durch Typfilter gefunden wurden. Die Zahl der Handles mit Forms, die Config-Access-Statusverteilung und die Anzahl nichtleerer Treiberhandle-Zuordnungen sind unbekannt. |
| Ältere separate E320-Probe | **Dokumentierter Laufzeitbefund:** Sieben Handles aus dem Filter `EFI_HII_PACKAGE_FORMS` und `Advanced FormSet: FOUND`. Der vorhandene Quelltext und die Disassemblierung prüfen im `FORM_SET`-Opcode auf die Advanced-GUID. Die Probe erfasste weder die Identität aller sieben Handles noch ihre Config-Access-Zuordnung. Sieben Forms-Handles aus dieser Probe und 22 HII-Handles aus der späteren Inventur sind verschiedene Messgrößen. Quelle im Übergabestand [1]. |
| Bereinigtes Beispiel im Repository | **Nur OVMF:** zwölf HII-Handles und sechs mit Forms. Es veranschaulicht das Berichtsschema und dient keiner E320-Zuordnung. [OVMF-Beispiel](../../hii-inventory/v0.2/ovmf-hii-example.json) |
| Statisches Lenovo-Image | **Direkt nachgewiesen:** Aus `$0A8N000.FL1` für 8NET37WW v1.21 stammt `PlatformSetupAdvancedDxe`, FFS-GUID `CFEF94C4-4167-466A-8893-8779459DFA86`. Paketlisten-GUID und FormSet-GUID lauten für diese Liste beide `78D3BC87-78A3-4996-B813-1844050889F7`. Das extrahierte Forms-Paket bei PE-Offset `0x2CBE4` stimmt per SHA-256 mit dem Datensatz überein. [Offline-IFR](../../../results/advanced-viewer-v1.json) · [Registrierungspfad](../../../efi/HII-EXPORT-ANALYSIS.md) |

Die lokale Suche umfasste den Repository-Bestand, vorhandene Reports, Anlagen, Projekt-/Ausgabeordner und die Inhaltsverzeichnisse lokaler ZIPs. Von 15 Dateien aus nachweislich virtuellen Testordnern waren 13 als JSON lesbar und wiesen je zwölf HII-Listen aus. Zwei ältere VM-Dateien waren unvollständig. Der aktuelle Repository-Stand enthält das gekennzeichnete OVMF-Beispiel. Aus einem VM-Bericht wurden keine E320-Werte übernommen.

## Welche Zuordnungen möglich sind

**Nachgewiesen.** `e320.advanced.ifr` v1 enthält **ein** FormSet mit 35 eindeutigen Form-IDs, Startform `0x0001` („Advanced Settings“), vier Sprachpaketen, 419 Fragen, 20 weiteren Statements, 11 VarStores und 648 Bedingungen. `current_value` ist für alle Fragen `null`. Form-IDs gelten innerhalb des FormSets. Ein HII-Handle identifiziert eine Paketliste, die mehrere Forms-Pakete und Formulare enthalten kann. Die laufende Handle-ID `lists[].id` gilt ausschließlich innerhalb eines Berichts und kann nicht mit einer Form-ID verbunden werden. [Datensatz](../../../results/advanced-viewer-v1.json) · [Inventurschema](../../../efi/HII-INVENTORY.md)

**Plausible Kandidaten im Lenovo-Image.** Die statische Anbietertabelle weist acht vollständige Forms-Pakete und einen dynamischen Generator aus. Main, Config, Date/Time, Security und Restart sowie Advanced und Error Menu können ihre Listen bei der Initialisierung registrieren. Die Pakete des Boot-Menüs und SMBIOS Event Log sind im untersuchten Pfad signalabhängig. Beim Error Menu ist die Paketregistrierung von der späteren Installation von Config Access getrennt. Damit können Bootkontext und Installationsreihenfolge die beobachteten Merkmale verändern. Das ist ein Kandidatenmodell ohne Zuordnung zu den 22 Handles. Quelle im Übergabestand [2].

| Merkmal in einer verfügbaren HII-Zeile | Was es belegt oder eingrenzt |
| --- | --- |
| `forms: true` bzw. Pakettyp `0x02` | Die Typabfrage sah für dieses Handle mindestens ein Forms-Paket. Die Anzahl seiner Formulare und die FormSet-GUID bleiben offen. |
| `driver_association.state: database-associated` | `GetPackageListHandle()` lieferte das zugehörige EFI-Handle. Auch bei mehreren erfolgreichen Protokollprüfungen auf diesem Handle fehlt ohne ein Identitätsmerkmal der Modulname. Erfolg mit NULL-Handle und Fehler bleiben getrennte Fälle. |
| `config_access_status: EFI_SUCCESS` und Nicht-NULL-Interface | Config Access war auf dem zugeordneten EFI-Handle vorhanden. Mehrere Lenovo-Setup-Treiber veröffentlichen dieses Protokoll. Ein Fehlen schließt Advanced allein nicht aus. Im Image erfolgt `NewPackageList` bei RVA `0x3BE2A` vor der Config-Access-Installation bei `0x3CDA2`. |
| Forms, Strings und die beiden erfolgreichen Zuordnungen gemeinsam | Mit einer vollständig initialisierten Advanced-Liste vereinbar. Für das konkrete Handle bleibt die Identität ohne zusätzliche Evidenz offen. Die gemeinsame Platform-Setup-Class-GUID und Form-ID `0x0001` kommen auch bei anderen Lenovo-FormSets vor. |

Die belastbare Brücke wäre ein bereits belegtes **FormSet-Identitätsmerkmal derselben Paketliste** oder eine bestätigte Bindung an das Advanced-Metadatenprotokoll `821D8B77-246D-4E96-8E10-3467D56AB1BA` im selben Startkontext. Die frühere Probe belegt die GUID-Präsenz in ihrem Lauf und liefert keine berichtsübergreifende Handle-Zuordnung. Der GUID-Treffer belegt auch keine Bytegleichheit des Laufzeitpakets. Der Advanced-Treiber kann etwa die Parameter der CPU-Frage `0x2732` vor der Registrierung anpassen. [Lenovo-Binärbefunde](../../../efi/HII-EXPORT-ANALYSIS.md)

## Versteckte Menüs und WLAN-Whitelist

- **Advanced-Menü.** Der neue Handle-Gesamtwert liefert keinen neuen Sichtbarkeitsnachweis. In der statisch untersuchten Lenovo-Standardliste der Setup-Reiter fehlt das private Advanced-Protokoll. Diese Beobachtung erklärt, wie ein registriertes FormSet im Standardmenü fehlen kann. Alternative Reiterlisten, tatsächliche UI-Sichtbarkeit und Bedingungswerte stehen in keiner der vorliegenden Inventuren. Beim Laden der Advanced-Konfiguration existiert zudem ein statisch belegter Schreibpfad in `ExtractConfig`. Quellen [1] und [2]. [Sicherheitsbewertung](../../../efi/HII-EXPORT-ANALYSIS.md)
- **WLAN-Whitelist.** In den vier statischen Advanced-Sprachpaketen fanden sich keine Treffer für `whitelist`, `1802`, `unauthorized network card` oder `LenovoWma`. In den drei extrahierten WMA-Modulen `LenovoWmaPolicyDxe`, `LenovoWmaPciDxe` und `LenovoWmaUsbDxe` gab es beim Literalabgleich keine Treffer für die HII-Database-, Config-Access- oder Advanced-FormSet-GUID. Der frühere statische Befund verortet die Policy im PCI-/USB-Prüfpfad. Die HII-Inventur liefert keinen Beleg dafür, dass ein Menü die Policy steuert, und keine Aussage zum Zustand der WLAN-Prüfung beim erfassten Start. Quelle [3].

## Offene Fragen und nächster Schritt

Priorität hat ein **Offline-Abgleich mit einer bereits vorhandenen, eindeutig als E320 gekennzeichneten HII-Zusammenfassung**, falls sie im lokalen Arbeitsbestand auffindbar wird. Dafür genügen je lokaler Listen-ID die Forms-Markierung, der Datenbank-/Treiberstatus und Config Access samt Nicht-NULL-Flag. Nur ein dort ebenfalls belegtes Identitätsmerkmal rechtfertigt eine Modulzuordnung. Ohne dieses bleiben Häufigkeiten und Kandidatengruppen die Obergrenze des Abgleichs. Der Offline-Viewer bleibt für die 35 bekannten Formulare nutzbar. [Inventurschema](../../../efi/HII-INVENTORY.md) · [Offline-Viewer](../../../uefi/README.md)

**Offline geprüft:** Acht Hosttests bestanden einschließlich des Abgleichs mit den extrahierten Advanced-Paketen. Der Paket-Hash, die eindeutigen Form-IDs und alle 419 fehlenden Gerätewerte wurden zusätzlich geprüft. Alle 14 Viewer-Tests bestanden. Verwaltetes Chromium sperrte `file://`, daher verwendete die Suite den dokumentierten Offline-Fallback mit demselben HTML-Inhalt. [Tests und Befehle](../../../efi/TESTING.md) · [Browser-Tests](../../../uefi/README.md#browser-tests)

Bestehende Quellen aus dem lokalen Übergabestand

1. `KNOWN_FINDINGS.txt`, frühere reale HII-Probe. `03_hii_config_access.md` samt `evidence/hii/prior_runtime_probe.asm`, Filter- und GUID-Prüfung der Probe.
2. `03_hii_config_access.md`, `02_ADVANCED_DISPLAY.md` und `evidence/hii/providers.tsv`, statische Lenovo-Anbieter, Setup-Signal und Advanced-Registrierung.
3. `04_wlan_whitelist.md` und `evidence/wma/policy_and_paths.json`, statisch verfolgte Lenovo-WMA-Policy.
