# B · Intel 7260HMW und WLAN-Whitelist

**Statisch nachgewiesen.** Im E320-Image 8NET37WW v1.21 setzt ein Treffer der WLAN-Policy sowohl Übereinstimmung von Vendor/Device als auch von Subvendor/Subdevice in derselben Typ-0-Zeile voraus. Keine der fünf Zeilen enthält `8086:08B1` oder `8086:08B2`. Für eine Karte mit einer dieser IDs am exakt geprüften WLAN-Pfad kann deshalb keine Subsystemkennung einen Treffer erzeugen. [Quellen, Moduldaten und Reproduktion](evidence.md#wlan-regeln-und-katalog)

## Geprüfte ID-Kombinationen

Tabelle in `LenovoWmaPolicyDxe`, FFS `79E0EDD7-9D1D-4F41-AE1A-F896169E5216`. Eintragstyp als UINT32 in Little-Endian-Reihenfolge, anschließend je ein UINT16 für Vendor, Device, Subvendor und Subdevice. Schrittweite zwölf Byte. RVAs entsprechen in dieser PE-Sektion den Dateioffsets.

| Quelle und Fundstelle | Vendor:Device | Subvendor:Subdevice | Beweiswert |
| --- | --- | --- | --- |
| E320, Typ 0, RVA `0x220` | `10EC:8176` | `10EC:8195` | Firmware-Regel direkt aus Bytes, RTL8188CE laut PCI-Katalog |
| E320, Typ 0, RVA `0x22C` | `14E4:0576` | `14E4:0576` | Firmware-Regel direkt, BCM43224 laut Katalog |
| E320, Typ 0, RVA `0x238` | `8086:0089` | `8086:1311` | Firmware-Regel direkt, Intel 6250 AGN laut Katalog |
| E320, Typ 0, RVA `0x244` | `8086:0089` | `8086:1316` | Firmware-Regel direkt, Intel 6250 ABG laut Katalog |
| E320, Typ 0, RVA `0x250` | `8086:0084` | `8086:1315` | Firmware-Regel direkt, Intel N1000 BGN laut Katalog |
| Lokale `pci.ids`, Zeilen `32502–32553` | `8086:08B1` | `8086:4070, 4072, 4170, 4470, 4472, 4570, 486E, 4870, 4A6C, 4A6E, 4A70, 4C60, 4C70, 5070, 5072, 5170, 5770, C070, C072, C170, C470, C472, C570, C770, CC60, CC70` | Im lokalen Katalog als Wireless-AC 7260 gelistet. Kein Nachweis einer E320-Freigabe oder konkreten HMW-Bauform. |
| Lokale `pci.ids`, Zeilen `32554–32569` | `8086:08B2` | `8086:4272, 4370, C270, C272, C370` | Im Katalog als Wireless-AC 7260 gelistet. Dieselbe Beweisgrenze. |
| Physische Zielkarte | Unbekannt | Unbekannt | Geräteabzug oder verifizierte FRU-Zuordnung fehlt. |

Für die erste Gruppe stehen weitere Wireless-N-Subsysteme wie `4020` und `4060`, für die zweite etwa `4220` und `4260` im selben Katalog. Die Device-ID allein sagt weder AC-Ausführung noch HMW-Bauform aus. Der Katalogeintrag `08B1/C070` in Zeile 32537 entspricht in Windows-Terminologie `VEN_8086&DEV_08B1&SUBSYS_C0708086`. Diese Umrechnung ist eine Referenz für einen späteren Abgleich mit bereits vorhandenen Kartendaten. [PCI ID Repository, verwendeter lokaler Stand und Hash](evidence.md#firmware--und-modulidentität)

## Wo die Policy greift

```text
LenovoWmaPciDxe.Supported 0x790 → 0x805 → 0x608
  → 0x6BC → 0xA0C   vollständigen Gerätepfad mit eingebautem Pfad vergleichen
  → 0x6E2/0x700      PCI-Konfigurations-DWORDs an 0x00 und 0x2C lesen
  → 0x719/0x736      zentrale WMA-Policy lokalisieren und Typ 0 übergeben
LenovoWmaPolicyDxe Methode 0, 0x734 → 0x899/0x8A1 → 0x5F0 → 0x6A3
  → 0x6D1/0x6E7     beide DWORDs gegen dieselbe Regel vergleichen
  → Treffer 0x70C   Erfolgs- und Initialisierungszweig
  → Typ 6 bei 0x701 Suchende ohne Treffer → 0x678 → 0x584 → 0x5E5 (1802)
```

`LenovoWmaPciDxe` (FFS `90E01103-F784-4020-91AC-C51E8BF553B2`) vergleicht den kompletten Pfad `PciRoot(0)/Pci(0x1C,1)/Pci(0,0)` einschließlich Länge und Endknoten. Deswegen folgt aus der einen PCI-Regelgruppe keine Prüfung aller PCIe-Steckplätze. Der zentrale Dienst hat GUID `4212A9D4-4A92-4BFB-B47F-2734355F54AC`. Die zwei PCI-Lesestatus sichern die gelieferten IDs im Fehlerfall nicht ab. Der erlaubte Pfad kann bei einem zurückkehrenden Policy-Fehler im Driver-Binding trotzdem sein gesetztes Pfadflag und damit `EFI_SUCCESS` liefern. Die Policy selbst erreicht bei einem Miss die 1802-Melderoutine. Die genaue sichtbare Meldung oder ein garantierter Bootabbruch hängen vom weiteren Laufzeitpfad ab. [Vergleich und unabhängige Prüfung](evidence.md#wlan-regeln-und-katalog)

### OEM- und Modellvarianten

- **Firmwarevariante direkt nachgewiesen.** Das vorhandene E325-Vergleichsimage `8SET34WW` verwendet dieselbe FFS-GUID, einen anderen PE-Hash und die Tabelle bei `0x270`. Die Typ-0-Schleife bezieht die Tabelle bei `0xA71`. Sie enthält nur `10EC:8176 / 10EC:8195` und `14E4:0576 / 14E4:0576`. Die USB-Typ-1-Zeilen und der Terminator `0x2DC` unterscheiden sich ebenfalls. Das zeigt Varianten zwischen Images, belegt aber keine dynamische Umschaltung mehrerer E320-Tabellen.
- **Weitere E320-ID-Tabelle mit eigener Wirkung.** `PlatformSetup:0x370` bietet Geräteeinträge für `PchInitDxe:0x710A–0x71EA`. Der Treffer wird als PCIe-ASPM-Ersatzwert benutzt. Der Pfad liefert keinen weiteren 1802-Nachweis. Die fünf vollständigen E320-PCI-Tupel und die zentrale Policy wurden gegen den extrahierten PE-/TE-Bestand geprüft. Laufzeitgenerierte Daten und EC-Interna bleiben außerhalb dieser Suche.
- **USB ist ein separater Zweig.** `LenovoWmaUsbDxe` (FFS `E0ADB57E-E1B6-44EC-BF2E-842874A26C83`) prüft bei `0xAC5` den USB-Gerätepfad und reicht VID/PID bei `0xB7C` mit dem zugehörigen Typ an dieselbe Policy. Typ 1 und 5 vergleichen gegen die vier USB-Zeilen bei `0x25C–0x280`: `8086:0187`, `0BDB:1912`, `0BDB:1911`, `0BDB:100E`. Typ 2 dient dem Bluetooth-Plattformpfad und führt diesen ID-Vergleich nicht aus. Ein möglicher 7260-Bluetooth-Pfad über Typ 5 bleibt von der konkreten Board-Zuordnung und tatsächlichen USB-Identität abhängig. `8087:07DC` steht als Bluetooth-Referenz im USB-Katalog und fehlt in der geprüften WMA-VID/PID-Tabelle. [Vorbefunde und Datenbank-Herkunft](evidence.md#wlan-regeln-und-katalog)

**Offen** bleiben Hardware-IDs und OEM-Zuordnung des Ziel-Exemplars sowie dessen USB- und PCIe-Topologie am konkreten Board. Ein vorhandener, der Karte eindeutig zugeordneter Hardware-ID-Auszug mit allen vier PCI-Feldern und eine vorhandene USB-Aufzeichnung wären die passenden unabhängigen Quellen. Frühere Überlegungen zu Änderungen der Zulassungstabelle sind nicht Gegenstand dieses Befunds.
