# Statische Prüfung des ausgelieferten EFI-Builds

Der geprüfte Build ist PE32+, Maschinenarchitektur x86-64, Subsystem `0x0A` (EFI Application). Die PE-Importverzeichnisse sind leer. Die Liste der Dienstaufrufe basiert auf dem Produktionsquellpfad aus `efi/AdvancedViewer/Viewer.inf` und der Disassemblierung der zugehörigen ELF-Linkdatei des reproduzierten Builds. Die folgenden Adressen beziehen sich auf dieses Linkartefakt (`E320AdvancedViewer.debug`), SHA-256 `bf5889d81fac3f55fe4396054d0a983b0f53245065ef912d0f6861a4c7e88f49`.

| Schnittstelle | Linkadresse | Zweck |
| --- | --- | --- |
| Simple Text Output `OutputString` | `0x2DC` | Katalog, Status und einzelne dekodierte Werte anzeigen |
| Simple Text Output `QueryMode`, `ClearScreen` | `0x129C`, `0x17FD` | Zeilen und Spalten bestimmen, Konsole aktualisieren |
| Boot Services `WaitForEvent` | `0x1CC5` | Auf das vorhandene Tastaturereignis warten |
| Simple Text Input `ReadKeyStroke` | `0x1CDF` | Tastaturereignis lesen |
| Boot Services `GetMemoryMap`, `AllocatePool`, `FreePool` | `0x1302/0x13A1`, `0x1367`, `0x46D` | Freigegebene Speicherbereiche für die SMBIOS-Prüfung ermitteln und RAM-Puffer freigeben |
| Runtime Services `GetVariable` | `0x37F/0x3C0` | Nach bestandenem Profiltest genau die zwei benannten Variablen lesen, jeweils mit unabhängigem Vergleichslesen |

Der EDK-II-Einstieg bei `0x1F00` speichert die eigenen Tabellenzeiger im Anwendungs-RAM und verzweigt zu `UefiMain`. Die indirekten Sprünge bei `0x729` und `0x84B` sind lokale PrintLib-Sprungtabellen. Adressen ab `0x1F1F` in diesem Textabschnitt gehören zu Konstanten und Sprungtabellendaten. Eine lineare Disassemblierung kann diese Bytes als scheinbare Aufrufe darstellen.

Der SMBIOS-Zugriff verwendet ausschließlich die vom EFI System Table referenzierte SMBIOS-2.x-Tabelle. Der Code prüft lesbare Speicherdeskriptoren, Prüfsummen, Tabellenlänge, Stringindex, Eindeutigkeit des BIOS-Informationssatzes und Terminierung. Das Versionsfeld qualifiziert das bekannte Layout und ist kein kryptografischer Identitätsnachweis.

| Variable | GUID | Exakte Länge |
| --- | --- | --- |
| `Setup` | `4DFBBAAB-1392-4FDE-ABB8-C41CC5AD7D5D` | 775 Byte |
| `System` | `E947FCF9-DD01-4965-B808-32A7B6815657` | 21 Byte |

Erforderlich sind pro Variable zwei erfolgreiche Abfragen mit exakt dieser Länge und identischen Attributen und Bytes. Die Dekodierung prüft ihre Grenzen nochmals pro Feld. Variableninhalte bleiben im Speicher der Anwendung. Die Anwendung öffnet kein Dateisystem und speichert keinen Bericht.

Quell- und Binärprüfung ergaben keinen Einstieg zu `SetVariable`, `ResetSystem`, `UpdateCapsule`, Config Access, Config Routing, `RouteConfig`, Form Browser, `SendForm`, HII-Export oder HII-Callbacks. Es gibt keinen SPI-, Flash- oder Registerzugriff und keine Protokollinstallation. Der Aufrufgraph beschreibt die Anwendung. Interne Abläufe der Lenovo-Dienste sind durch die OVMF-Prüfung nicht verifiziert.
