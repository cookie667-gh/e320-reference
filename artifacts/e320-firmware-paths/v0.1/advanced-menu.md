# A · Advanced-Menü und Sichtbarkeit im Lenovo-Setup

**Statisch nachgewiesen.** `SystemFormBrowser2Dxe` erzeugt die obere Reiterleiste. Die eingebaute GUID-Liste enthält sechs Lenovo-Reiter und lässt die private Advanced-GUID `821D8B77-246D-4E96-8E10-3467D56AB1BA` aus. Die normale Übergabe des Setup-Programms kann das Advanced-FormSet trotzdem zum internen Einlesen liefern. Die Aufnahme in die Reiterleiste und das Einlesen des FormSets sind getrennte Schritte mit getrennten Datenstrukturen. [Modul- und Quellenidentität](evidence.md#firmware--und-modulidentität)

## Statischer Aufrufgraph

Die Adressen in diesem Abschnitt sind PE-RVAs. Namen interner Helfer in der Beschreibung sind aus dem Datenfluss abgeleitet. Durchgehende Pfeile stehen für statisch nachgeprüfte Aufrufe. Bedingungen stehen in Klammern.

```text
SystemBootManagerDxe
  F1-Datensatz 0x520 und ScanCode 0x000B bei 0x56C
  → Bootoption 0x16704 → LoadImage 0x1569C → StartImage 0x1577E
       │   FvFile(721C8B66-426C-4E86-8E99-3457C46AB0B9)
       ▼
SystemSetup2Dxe
  Setup-Eintrittssignal 0x596 → HII Database.ListPackageLists(FORMS) 0x426/0x474
  → FormBrowser2.SendForm 0x515
       │   Handles, Anzahl, FormSetGuid=NULL, FormId=0
       ▼
SystemFormBrowser2Dxe.SendForm 0x8AC0
  ├─ 0x8C42 → 0x7850   obere Reiter bauen
  │    ├─ 0x78D2   optionale GUID-Tabelle suchen, sonst Standard bei 0x280
  │    ├─ 0x793A   je GUID Metadatenprotokoll suchen
  │    ├─ 0x79A8   Metadaten+8 mit einem übergebenen HII-Handle vergleichen
  │    └─ 0x79D8 → 0x71B0 → 0x7241 → 0x15128   Titel aus HII String
  │         → 0x728B Reiter einhängen (bei gültigem Titel)
  └─ 0x8CD5 → 0x4670   übergebene FormSets verarbeiten
       ├─ 0x4831 → 0x85B0/0x869E → 0x7C00   Paketexport und FormSet finden
       ├─ 0x86E3/0x872D   HII-Handle auf EFI-Publisher und Config Access abbilden
       ├─ 0x8758/0x877B → 0x7AB0 → 0x7050   IFR und Speicherinitialisierung
       ├─ 0x4865 → 0x73B0   FormSet und Reiter über denselben HII-Handle verknüpfen
       └─ 0x488A–0x4A1E → 0x12210 → 0x1239E → 0x11840   Formular auswählen
            → 0x119C0 → 0xAAA0   Darstellung mit Öffnungspfaden und Layout
```

Der F1-Datensatz verweist bei `0x530` auf genau die FFS-Datei des Setup-Programms. Dessen DEPEX `07 08` bedeutet FALSE, END und passt zum expliziten Start durch den Boot Manager. Der FORMS-Filter bei `0x426/0x474` verwendet keine Advanced-, FormSet- oder Klassen-GUID. Die Liste hängt von Registrierung und Setup-Eintrittssignal zur betreffenden Bootphase ab. Bei `0x515` ist auch `ScreenDimensions=NULL`, der Aufrufer übergibt einen Zeiger für `ActionRequest`. Setup verwirft nach dem Aufruf den eigentlichen Browserstatus und beurteilt den Aktionswert. Ein erfolgreicher Rückgabestatus des Setup-Programms belegt keine erfolgreiche Anzeige. [Binärprüfungen](evidence.md#unabhängige-prüfungen)

### Einstieg des Advanced-FormSets

| Station | Beleg und Rolle |
| --- | --- |
| Publisher `PlatformSetupAdvancedDxe` | `0x3BE2A` registriert die Paketliste `78D3BC87-78A3-4996-B813-1844050889F7` mit einem eigenen EFI-Publisher. `0x3CDA2` installiert Config Access, `0x3BE96` das private Reiter-Metadatenprotokoll. Dessen 16-Byte-Block führt Titel-Token 2 an `+4` und das zurückerhaltene HII-Handle an `+8`. `+6` wird kopiert, seine allgemeine Semantik bleibt offen. |
| Auswahl der Reiter | Die Standardliste `0x280–0x2E0` enthält Main, Config, Date/Time, Security, Boot Menu/Startup und Restart. Der optionale Dienst `F5261E18-F373-40BA-87FD-7F1C300CBBFF` liefert bei Erfolg über den ersten Zeiger im Interface eine **vollständige Ersatzliste**. Beim aktuellen Scan erschien die vollständige GUID nur im Browser. Die Schleife über die gewählte Liste endet an der Null-GUID. Der Rückgabestatus des letzten Lookups und fehlendes Layout können die weitere Verarbeitung verhindern. |
| FormSet-Objekt | `0x7CA8/0x7CF0` exportiert die ausgewählte Paketliste. Mit dem normalen NULL-Selektor wird der erste `FORM_SET`-Opcode genommen. Im Advanced-PE stehen Opcode und GUID bei `0x2CBE8/0x2CBEA`. Paketlisten- und FormSet-GUID sind hier wertgleich. Das IFR umfasst 35 Formulare. Die Startform `0x0001` („Advanced Settings“) liegt bei `0x2CCE2`. |
| Bindung und Auswahl | `0x740F–0x742D` verbindet beide Objekte nur bei übereinstimmendem HII-Handle. Bei NULL-Selektor nimmt `0x488A–0x48F7` normalerweise den ersten vorhandenen Reiter. Nur bei leerer Reiterliste gibt es den Rückgriff auf das erste Eingabehandle. Die Tastenpfade `0x1E0A4/0x1E0E8 → 0x16AA0/0x16A20 → 0x16840` arbeiten mit der Reiterliste und deren Anzahl (`0x168A5`). `0x1697B–0x1697F` übernimmt das zugeordnete Formularobjekt aus dem gewählten Reiter. Form-ID null wählt bei `0x129B6` das erste Formular. |

HII Database liefert Registrierung und Rückzuordnung, der globale HII-String-Dienst löst Titel mit dem jeweiligen HII-Handle auf. Config Access sitzt auf dem EFI-Publisher der Paketliste. Dazu kommen Form Browser 2 (`B9D4C360-BCFB-4F9B-9298-53C136982258`, Installation bei `0x95AF`) und die Lenovo-Darstellung über `SystemFormBrowserLayoutDxe` (`8CAD1C04-FA2E-4A4F-A4BE-199C007801B4`, Installation bei `0x69C`, Lookup beim Browser bei `0x8E04`). Ein generischer Browser, der das Forms-Paket kennt, kann das IFR grundsätzlich interpretieren. Die standardisierte HII-Registrierung beschreibt jedoch keine Lenovo-Hauptnavigation, keine Zuweisung eines Lenovo-Reiters und keine Standardwahl für ein ungefiltertes Setup. Eine generische Implementierung kann daher eigene Auswahlregeln anwenden und die Seite auslassen. [Publisher und globaler String-Dienst](../../hii-string-publisher/v0.4/evidence.md) · [IFR-Bestand](../../e320-advanced-ifr/v0.1/README.md)

## Erreichbare Zustandsänderungen

| Phase | Statisch erreichbare Operation |
| --- | --- |
| Bootoption | Der BDS-Pfad kann die Nummer der Setup-Option unter `BiosSetup` speichern (`SystemBootManagerDxe:0x164A4 → 0x13F9C → 0x13FB9`). |
| Browser-Initialisierung | Browser `0x70E1` ruft beim verfügbaren Config-Access-Interface und geeignetem Speicher mit erzeugtem Request `ExtractConfig` auf. Advanced `0x3C414 → 0x3C694/0x3C6C3` liest und setzt `Setup` nach einer der akzeptierten Store-GUIDs. `0x3C925 → 0x3DC3C` kann `AdvancedPage` schreiben. Diese Zweige sind vor Benutzereingaben erreichbar. |
| Paketexport und Protokollsignale | Der Formularparser verwendet den HII-Export. Dabei ist im Datenbankmodul `0x4F78 → 0x4704 → 0x26F0` ein dynamischer Export-Notify-Pfad belegt. Das Setup-Eintrittssignal kann das dynamische Startup-Paket erzeugen. Das tatsächlich aktive Zielset der Benachrichtigungen bleibt offen. |
| Übernahme | Der Browser übergibt bei `0x6093/0x6642` Konfiguration an `RouteConfig` (`Advanced:0x3CE80`). Die globalen Übernahmepfade verarbeiten geladene FormSets. Advanced enthält an `0x3D41A/0x3D455/0x3D490` `SetVariable` für `Setup`, `System` und `XtuNv7`. |
| Callback | Änderungen der Sprachfrage `0x2714` können über `0x3CBD8 → 0x3C9F8 → 0x3CA4A` `PlatformLang` persistieren. Die Auswahl der SMBIOS-Ereignisanzeige erreicht bei `0x3CC6F` ein weiteres `SendForm`. Ereignisaktionen haben eigene Helfer. Alle genannten Operationen unterliegen den jeweiligen Action- und Statusbedingungen. |
| Setup-Ende | Im Reset-Zweig setzt `SystemSetup2Dxe` bei `0x5E9/0x610/0x630/0x650` vier Variablen mit Länge null und ruft bei `0x668` Warm-Reset. Die Werte hängen vom Browser-Aktionszweig ab. |

Aus diesen Aufrufstellen folgt keine Aussage über tatsächlich erfolgreiche Variablenschreibvorgänge am Gerät. Schon der Initialisierungspfad enthält aber eine konkrete persistente Operation. Ein Browseraufruf ohne Speichern ist damit kein belastbar schreibfreier Anzeigetest. [Weiterführende Export- und Callback-Belege](../../../efi/HII-EXPORT-ANALYSIS.md) · [Belegkette im Metadatenbericht](../../hii-advanced-metadata/v0.1/README.md)

## Plausibel und offen

**Plausibel, aber nicht als Anzeige belegt.** Enthält zur relevanten Bootphase eine tatsächlich aktive alternative Liste die private Advanced-GUID und gelingt das Matching mit dem übergebenen HII-Handle, ist der oben rekonstruierte Reiterzweig erreichbar. Ein expliziter FormSet-Selektor kann unter bereits eingelesenen FormSets suchen (`0x4988 → 0x128B0`). Er garantiert weder fehlerfreie Paketinitialisierung noch gültigen Reiter-/Layoutkontext. Die frühere HII-Zuordnung `confirmed` belegt Paketidentität und Publisher. Sie beobachtet keinen Bildschirmzustand und ersetzt den Navigationsnachweis nicht.

**Für eine spätere reine Anzeigeprüfung fehlen** die zur Setup-Phase aktive Reiter-GUID-Liste und ihre Herkunft, die erfolgreiche Zuordnung des Advanced-Handles in genau dieser Formsliste, der relevante Layout- und Sprachkontext sowie die Auflösung konkreter Notify-Ziele. Für native Anzeige müsste außerdem der nachgewiesene Schreibpfad mit belastbaren Belegen als unerreichbar abgegrenzt werden. Bis dahin liefert der vorhandene Offline-IFR-Viewer nachprüfbare Menüstruktur und Texte. Aktuelle Einstellungswerte und tatsächlich angezeigte Reiter bleiben offen. [Passiver Laufzeitnachweis und Grenzen](../../hii-advanced-runtime/v0.1/README.md)
