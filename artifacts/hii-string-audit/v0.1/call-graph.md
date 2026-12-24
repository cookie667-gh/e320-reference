# Aufrufgraph

Alle Adressen sind PE-RVAs. Ohne Modulpräfix liegt ein Ziel in `SystemHiiDatabaseDxe`. Der Graph enthält die drei Methodeneinstiege, ihre lokalen Helfer, die aufgelösten Standard-DXE-Ziele und die dynamischen Grenzen. [Call-Sites und Herkunft](evidence.md)

```text
GetLanguages 6D20
 ├─ 26DC  HII-Objektsignatur prüfen
 ├─ B8CC  ASCII-Bytezahl mit NUL
 └─ B8B4  ASCII-Kopie mit NUL

GetSecondaryLanguages 6E34
 ├─ 26DC  HII-Objektsignatur prüfen
 ├─ BCBC  Sprachheadervergleich mit Trennersonderfällen
 ├─ BABC  Teilstringsuche nach ";"
 ├─ B8CC  ASCII-Bytezahl mit NUL
 └─ B8B4  ASCII-Kopie mit NUL

GetString 6A50
 ├─ 26DC  HII-Objektsignatur prüfen
 ├─ BCBC  Sprachheadervergleich
 └─ 5E50  Token holen, Ausgabe aufbereiten
     ├─ 57AC  Blocksuche, Tokenzählung und Referenzauflösung
     │   ├─ BootServices.SetMem -> DxeMain:B6A0 -> B82C/C4C0
     │   ├─ BootServices.CopyMem -> DxeMain:B6D0
     │   ├─ B8CC  ASCII-Bytezahl mit NUL
     │   ├─ 5730  Unicode-Größe, optional CopyMem
     │   └─ interner Font-Definitionszweig
     │       ├─ BB90 -> BB64 -> BootServices.AllocatePool
     │       │        └─ BootServices.SetMem bei Erfolg
     │       ├─ 9268 -> B840/BAF0  Fontinfo aus interner Liste vergleichen
     │       ├─ B7C4  Eintrag in RAM-Liste verketten
     │       ├─ BootServices.CopyMem für Fontdaten
     │       └─ BCA4 -> BootServices.FreePool
     ├─ 5730  Unicode-Ausgabe -> BootServices.CopyMem
     ├─ B8CC/B8A0  SCSU-Größe und -Länge, Byteerweiterung im Worker
     └─ optionaler Ausgabe-Fontzweig
         ├─ BB90 -> BB64 -> BootServices.AllocatePool/SetMem
         └─ BootServices.CopyMem für Fontdaten
```

Der direkte Trefferpfad für das geprüfte Advanced-Profil verwendet `SetMem` zum Initialisieren eines Stackwerts und `CopyMem` zum Lesen von Skip-Zählern beziehungsweise zum Befüllen des Caller-Puffers. Beide Slotziele wurden in der originalen DXE-Systemtabelle nachgewiesen. Die Kopier- und Füllblätter enthalten direkte RAM-Operationen und keine weiteren indirekten Aufrufe. [Boot-Services-Zuordnung](evidence.md#boot-services)

## Grenze der transitiven Auflösung

`AllocatePool` führt in `DxeMain:0x7ED8 → 0x9254 → 0x900C` und `0x7C84`. `0x7C84` verwendet Typ- und Freilisten um `0x7E0C` und kann über `0x87FC` Seiten nachfordern. `FreePool` führt über `0x80E0 → 0x8118 → 0x9254` und `0x7F70` zur Poolfreigabe. `0x7F70` kann über `0x8D94` Seiten zurückgeben. Beide Wrapper lösen die Pool-Sperre über `0x8124 → 0x9290 → 0x9050`. Bei ausstehenden Events dispatcht `0x42D0` über den registrierten Funktionszeiger bei `0x4326`. Der `0x8FD4`-Zweig kann zudem über das im Kern bei `0xCA18` gehaltene dynamische Interface Interrupt-Steuerung anfordern. Zieladressen und transitive Wirkungen der Event- bzw. Plattformfunktionen sind hier nicht festlegbar. Diese Grenze gilt für Poolzweige und ist von den direkt aufgelösten Speicherblättern getrennt.

Die drei Stringmethoden rufen in ihren nachverfolgten Modulpfaden keinen HII-Paketbenachrichtigungs-Dispatcher auf. Die Möglichkeit eines allgemeinen DXE-Eventaufrufs im Poolpfad ist davon unabhängig. Die Analyse endet an den dynamischen Zielen. Die freigegebene Advanced-Teilmenge erreicht diese Pfade statisch nicht. [Belegte indirekte Aufrufe](evidence.md#boot-services)
