# Statische Prüfung des ausgelieferten EFI-Builds

Der geprüfte Build ist PE32+, Maschinenarchitektur x86-64, Subsystem `0x0A` (EFI Application). Die PE-Importverzeichnisse sind leer. Die Liste der Dienstaufrufe basiert auf dem Produktionsquellpfad aus `efi/AdvancedViewer/Viewer.inf` und der Disassemblierung der zugehörigen ELF-Linkdatei des reproduzierten Builds. Die folgenden Adressen beziehen sich auf dieses Linkartefakt (`E320AdvancedViewer.debug`), SHA-256 `4bf9d281f59541b8bf0e57d14b78cf63cfe3cea40fd466ff4834abc134ae68a0`.

| Schnittstelle | Linkadresse | Zweck |
| --- | --- | --- |
| Simple Text Output `OutputString` | `0x2DC` | Katalog, Status und einzelne dekodierte Werte anzeigen |
| Simple Text Output `QueryMode`, `ClearScreen` | `0x129C`, `0x1862` | Zeilen und Spalten bestimmen, Konsole aktualisieren |
| Boot Services `WaitForEvent` | `0x1D22` | Auf das vorhandene Tastaturereignis warten |
| Simple Text Input `ReadKeyStroke` | `0x1D3C` | Tastaturereignis lesen |
| Boot Services `GetMemoryMap`, `AllocatePool`, `FreePool` | `0x1302/0x13A1`, `0x1367`, `0x46D` | Freigegebene Speicherbereiche für die SMBIOS-Prüfung ermitteln und RAM-Puffer freigeben |
| Runtime Services `GetVariable` | `0x37F/0x3C0` | Nach bestandenem Profiltest genau die zwei benannten Variablen lesen, jeweils mit unabhängigem Vergleichslesen |

Der EDK-II-Einstieg bei `0x1F5D` speichert die eigenen Tabellenzeiger im Anwendungs-RAM und verzweigt zu `UefiMain`. Die indirekten Sprünge bei `0x729` und `0x84B` sind lokale PrintLib-Sprungtabellen. Adressen ab `0x1F7C` in diesem Textabschnitt gehören zu Konstanten und Sprungtabellendaten. Eine lineare Disassemblierung kann diese Bytes als scheinbare Aufrufe darstellen.

Der SMBIOS-Zugriff verwendet ausschließlich die vom EFI System Table referenzierte SMBIOS-2.x-Tabelle. Der Code prüft lesbare Speicherdeskriptoren, Prüfsummen, Tabellenlänge, Typ-0-Mindestlänge, BIOS-Versionsindex sowie vorhandene Hersteller- und Datumsindizes. Die beiden exakten Versionsformen werden Byte für Byte verglichen (Schleife ab `0x16B3`). Genau ein Typ 0 und ein Typ 127 mit 4-Byte-Header, leerem Stringbereich und Ende am deklarierten Tabellenende sind erforderlich. Die Anzahl schließt Typ 127 ein. Das SMBIOS-Versionsfeld dient als Layout-Merkmal.

Der Profilstatus wird bei `0x1716` geprüft. Der Ablehnungspfad springt von `0x173F` direkt zur Ausgabe bei `0x1799`. Beide Einstiegspunkte in `ViewerRead` (`0x1760` für Setup und `0x178E` für System) liegen hinter bestätigtem Profil und vorhandenem Runtime-Services-Zeiger. Sie übergeben ausschließlich den Funktionszeiger aus dem Runtime-Services-Slot `+0x48` für `GetVariable`. Gegenüber v0.1 kommen keine UEFI-Dienstaufrufe hinzu.

| Variable | GUID | Exakte Länge |
| --- | --- | --- |
| `Setup` | `4DFBBAAB-1392-4FDE-ABB8-C41CC5AD7D5D` | 775 Byte |
| `System` | `E947FCF9-DD01-4965-B808-32A7B6815657` | 21 Byte |

Erforderlich sind pro Variable zwei erfolgreiche Abfragen mit exakt dieser Länge und identischen Attributen und Bytes. Die Dekodierung prüft ihre Grenzen nochmals pro Feld. Variableninhalte bleiben im Speicher der Anwendung. Die Anwendung öffnet kein Dateisystem und speichert keinen Bericht.

Quell- und Binärprüfung ergaben keinen Einstieg zu `SetVariable`, `ResetSystem`, `UpdateCapsule`, Config Access, Config Routing, `RouteConfig`, Form Browser, `SendForm`, HII-Export oder HII-Callbacks. Es gibt keinen SPI-, Flash- oder Registerzugriff und keine Protokollinstallation. Der Aufrufgraph beschreibt die Anwendung. Interne Abläufe der Lenovo-Dienste sind durch die OVMF-Prüfung nicht verifiziert.
