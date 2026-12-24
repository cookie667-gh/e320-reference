# C · Capsule Update und PEI-Recovery

**Statisch nachgewiesen.** Das E320-Image besitzt einen Medien-Recovery-Pfad über PEI-Bootmodus `0x20` sowie einen getrennten speicherbasierten Capsule-Update-Pfad über `0x12`. Beide können später beim DXE-Dispatch zusammenlaufen. Belegt sind frühe Entscheidungen, Suche, Laden in RAM und Übergabe an DXE. Eine vollständige E320-Wiederherstellung bis zum bestätigten Neustart ist aus den vorhandenen Daten nicht nachweisbar. [Modul-GUIDs, Rohpositionen und Prüfsummen](evidence.md#firmware--und-modulidentität)

## Normaler Flashbestand und Abhängigkeiten

- Das frühe FFS-Volume bei FL1-Dateioffset `0x390000` enthält SEC, `PeiMain`, die frühen Recovery-PEIMs und den DXE-IPL. Der Resetvektor bei FL1 `0x3FFFF0` verweist auf frühen SEC-Code. Der normale DXE-Bestand liegt im komprimierten FV ab FL1 `0x190000`. Das äußere FFS bei `0x190048` hat GUID `4A538818-5AE0-4EB2-B2EB-488B23657022`. Lesbarer Bootblock und verfügbarer RAM sind Voraussetzungen für den verfolgten Pfad.
- `SystemFindFvPei` entscheidet auf bestimmten Fehlern des äußeren FFS-Headers. `FFF92ABC → FFF92BBC` setzt Bootmodus `0x20`, danach wird bei `FFF92BCE` der Recovery-Marker `17EE496A-D8E4-4B9A-94D1-CE8272300850` installiert. Ein Fehler ausschließlich in der komprimierten DXE-Nutzlast muss diesen Headerzweig nicht erreichen. Ein weiterer belegter Pfad in `PlatformStage1` kann ein Signal über den Dienst mit GUID `882C5E65-D37B-441B-A1D9-6C89C5CC3AE1` als Recovery-Vorschlag an den Bootmodus-Dienst weitergeben (`FFFD53FA/FFFD5411/FFFD549D`). Praktischer physischer Auslöser, Port- und Boardbezug bleiben offen.
- `SystemFatLitePei` und `SystemCdExpressPei` haben dieselbe nachgeprüfte DEPEX aus Recovery-Marker und Recovery-Block-I/O-PPI `695D8AA1-42EE-4C46-805C-6EA6BCE799E3`. `SystemUsbBotPei` kann bei `FFFA174D` den Block-I/O-Anbieter veröffentlichen. Voraussetzung ist unter anderem der Massenspeicher-/Bulk-Only-Zweig bei `FFFA1654`. Der Übergang beweist keine tatsächliche Initialisierung eines bestimmten Mediums oder Anschlusses. [Adressabgleich und DEPEX](evidence.md#capsule--und-fv-belege)

## Statischer Ablaufgraph

Achtstellige Adressen ab `FFF...` bezeichnen die referenzierte virtuelle PEI-Adresse der vorliegenden Module. Kürzere DXE-Adressen sind PE-RVAs. Kein Pfeil steht für einen beobachteten Gerätelauf.

```text
Medien-Recovery 0x20
  SEC → PeiMain FFF90708/FFF9073E → SystemDxeIplX64Pei
  → Bootmodusprüfung FFFD7C04/FFFD7C0D → bei 0x20 Crisis-PPI FFFD7C31/FFFD7C39
       │
       ├─ Recovery-Marker + Block-I/O → FAT- oder ISO9660-Provider
       │    → Suche nach BIOS.cap
       └─ SystemCrisisRecoveryPei FFFA26F5
            → Anbieter und Treffer enumerieren FFFA27EB/FFFA275B/FFFA277A
            → RAM bereitstellen und laden FFFA2823/FFFA283D
            → Headerweiche FFFA2850
                 ├─ passender Header → optionaler Hook FFFA286D/FFFA287C
                 │       → Capsule-HOB Typ 8 und FV-HOB Typ 5
                 └─ anderer Header → alternativer FV-HOB-Zweig FFFA292C
  → DXE-IPL sucht FV-Image und DXE-Core FFFD7C4B/FFFD7C5D → FFFD7A18
                                                        │
Speicher-Capsule 0x12                                   │
  vorhandenes CapsuleUpdateData → SystemSecureFlashBootModePei FFF96D07/FFF96D15
  → MemoryInit und SystemCapsulePei verarbeiten RAM-Daten und bilden HOBs
  → SystemSecureFlashFvHobPei bei erfüllter DEPEX und Modus 0x12
                                                        │
                                                        ▼
  SystemBootManagerDxe Standardpfad 0x12C24 bei Modus 0x20 oder 0x12
  → nur bei Capsule-HOB: ProcessFirmwareVolume 0x12C8C → Dispatch 0x12CBD
  … Inhalt des tatsächlich akzeptierten Mediums, Zielregionen und Ergebnis offen
```

**Dateiname als Codebefund.** FAT referenziert den vollständigen 8.3-Namen `BIOS.cap` im Wurzelverzeichnis über `FFF985D1/FFF9861C/FFF98705` und `FFF984FE`. Die Namenbytes stehen bei FL1 `0x3982A0`. Der vorhandene Parser verarbeitet FAT12/16/32-Felder. ISO verwendet über `FFF99E15` das Wurzelverzeichnis des primären Volume-Deskriptors und vergleicht den Namen bei `FFF99CC5` (FL1 `0x399B98`). Das sind implementierte Dateisystemzweige. Weder ein allgemein unterstütztes Datenträgerformat noch eine funktionierende Recovery-Datei ist daraus abzuleiten.

**HOB-Übergabe.** `SystemCrisisRecoveryPei` vergleicht bei RVA `0x4DC` die geladene Struktur über die intern zusammengesetzte GUID `3B6686BD-0D76-4030-B70E-B5519E2FC5A0`. Die zugehörigen HOB- und FV-Zeiger unterscheiden sich vom alternativen HOB-Zweig bei einer anderen GUID. Die PPI `E7AB88F6-150D-453E-9604-83571CDD630E` ist im gezeigten Pfad eine gesuchte Schnittstelle. Beim negativen Ergebnis der aufgerufenen Methode ist ein Reset-Aufruf bei `FFFA2887` erreichbar. Der vorhandene Bestand liefert keinen eindeutig aufgelösten Anbieter dieses Hooks und keinen Nachweis eines einheitlichen Validierungsverhaltens. `SystemDxeIplX64Pei` setzt nach dem Crisis-Aufruf die FV-Suche fort. Es kann dabei weiter scheitern. Die Benutzung eines HOBs weist Verarbeitung im RAM nach. Ein erfolgreicher permanenter Write oder ein sicherer Rückfall ist daraus nicht belegt.

## Was „Capsule Update“ hier belegt

| Fundstelle | Bewertung |
| --- | --- |
| `SystemCapsuleRt` RVA `0x3B1–0x3CB` | **Implementiert.** Trägt `0x3FC` und `0x5B4` in die Slots `+0x70/+0x78` der EFI Runtime Services ein. Das sind `UpdateCapsule` und `QueryCapsuleCapabilities`. Der Runtime-Publisher liegt im normalen DXE-Bestand. |
| Runtime-Capsule-Methoden `0x3FC/0x5B4` | **Implementierte Zweige mit Einschränkung.** Ein persistierender Pfad prüft über `0x471` bzw. `0x654` den lokalen Helfer `0x6A8`. Der liefert in diesem PE konstant false. Dadurch endet dieser Zweig in der hier veröffentlichten Implementierung bei `EFI_UNSUPPORTED`. Der vorhandene `SetVariable`-Code bei `0x4B7 → 0xA04` beweist für diesen Zweig keine erfolgreiche Registrierung. Der andere Zweig verwendet vor der Runtime-Phase bei `0x544/0x556` DXE-`ProcessFirmwareVolume` und `Dispatch`. Das zeigt eine Verarbeitung in einem bereits laufenden DXE. |
| `CapsuleUpdateData` und PEI | **Implementiert.** Gleicher Variablenname und Namensraum `711C703F-C285-4B10-A3B0-36ECBD3C8BE2` in der Update-Kette. Eine erfolgreiche Abfrage bei `FFF96D07` führt bei `FFF96D15` zu Bootmodus `0x12`. `SystemCapsulePei` und `MemoryInit` arbeiten danach mit RAM-Daten. `SystemFlashCommunicationSmm:0x739` enthält einen getrennten SMM-Variablenschreibaufruf für denselben Namen. Der Slot `+0x10` gehört zur Variablenschnittstelle `CDFCA3E8-C45C-47BA-BA50-F5C2EAE33E7E`, die `SystemVariableSmm` bei `0x0EFD` mit der Tabelle bei `0x0240` veröffentlicht. Aus dieser Referenz allein folgt keine tatsächliche Verwendung in einem bestimmten Lenovo-Updateablauf. |
| `LenovoSecureUpdateDxe` und eingebettete PEI-Kopie | **Separater OEM-Pfad.** Der vorhandene DXE-Treiber liest die eingebettete Rohsektion bei `0x10B5` und enthält einen davon getrennten Verarbeitungspfad bei `0x1A4B → 0x0C00`. Er setzt einen bereits laufenden DXE-Kontext voraus. Eine Verknüpfung als Recovery-Hook oder ein eigenständiger Start der eingebetteten Kopie wurde nicht nachgewiesen. |
| `FvRecovery.fd` aus WinFlash | **Vorhandenes Host-FV.** Die Datei beginnt mit einem FV-Header und enthält WinNT-/NT32-Bausteine. `environment.dll:0x42B0` öffnet und mappt sie als Host-Komponente. Der DXE-Core aus dieser Datei unterscheidet sich vom E320-Firmware-Core. Dieses Artefakt ist keine nachgewiesene akzeptierte E320-Crisis-Eingabe. |
| Windows-Paket und El-Torito-/DOS-Auszug | **Dateibefund.** In den vorhandenen extrahierten Verzeichnissen wurde keine `.cap`-Datei gefunden. Das E320-FL1 aus dem DOS-Update ist bytegleich mit dem aus dem Windows-Paket. Die Standard-Update-ISO benötigt ihren normalen Bootpfad. Der ISO9660-Reader im Crisis-PEI beweist keine Benutzung dieses Standardmediums für Crisis-Recovery. |

Die frühere Kurzform „Crisis kann Recovery starten“ meint den belegten Medien- und Dispatchpfad. Der Runtime-Befund betrifft den Einstieg im bereits laufenden DXE. Die Medienkette beginnt in frühem PEI. Zudem ist die gleichlautende Capsule-GUID kein Beleg dafür, dass beide Wege identische Nutzdaten, Vertrauensentscheidungen oder Flashregionen verwenden. [Unabhängige Belege und ältere Quellen](evidence.md#capsule--und-fv-belege)

**Offen** bleiben ein authentisches, für 8NET belegtes Input-Artefakt, ein eindeutiger Anbieter des optionalen Hooks, die tatsächlich geladene FV-Payload, der aufgelöste Schreib- und Verifikationspfad und die Verfügbarkeit des frühen Codes im Fehlerfall. Eine vorhandene unveränderte Herstellerdatei mit nachvollziehbarer Herkunft wäre der nächste geeignete Offline-Beleg. Die untersuchten Dateien begründen keinen belastbaren Wiederherstellungsweg für einen Ausfall des Bootblocks oder eines unbekannten Flashbereichs.
