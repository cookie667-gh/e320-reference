# Statische Prüfung des ausgelieferten EFI-Builds

Das ausgelieferte Binary ist PE32+, Maschinenarchitektur x86-64, Subsystem `0x0A` (EFI Application). Die PE-Importverzeichnisse sind leer. Die Dienstaufrufe wurden im Produktionsquellpfad und im zugehörigen ELF-Linkartefakt `E320AdvancedViewer.debug` geprüft. Linkartefakt-SHA-256 `b4e7a28fafb876f8bae8dd26e1473d0cac798f633fb9f1c377f7529828173a2d`.

| Schnittstelle | Linkadresse | Zweck |
| --- | --- | --- |
| Simple Text Output `OutputString` | `0x30F` | Katalog, Werte und Diagnosemetadaten auf der Konsole |
| Simple Text Output `SetAttribute` | `0x3B6`, `0x450` | Lokale Ausgabefarben und Restaurierung des Ausgangsattributs |
| Simple Text Output `QueryMode`, `ClearScreen` | `0x1919`, `0x2036` | Konsolenmaße und Bildschirmdarstellung |
| Boot Services `WaitForEvent` | `0x2A55` | Auf vorhandenes Eingabeereignis warten |
| Simple Text Input `ReadKeyStroke` | `0x2A73` | Tastatureingabe lesen |
| Boot Services `GetMemoryMap`, `AllocatePool`, `FreePool` | `0x1980/0x1A1E`, `0x19E5`, `0x4D5` | Lesbarkeit und RAM-Puffer für die SMBIOS-Prüfung |
| Runtime Services `GetVariable` | `0x387` | Einzige indirekte Aufrufstelle für Probe, Lesen und Vergleich |

Der EDK-II-Einstieg bei `0x2EB7` speichert Tabellenzeiger im Anwendungs-RAM. Indirekte Sprünge bei `0xBE2` und `0xD04` gehören zu lokalen PrintLib-Sprungtabellen. Ab `0x2ED6` liegen Konstanten und Sprungtabellendaten. Eine lineare Disassemblierung kann dort scheinbare indirekte Aufrufe erzeugen.

Die Profilprüfung vergleicht bei `0x1E3E` auf `ProfileMatched`. Beim Fehlschlag verzweigt `0x1E45` hinter beide Leseaufrufe. Der Runtime-Zeiger wird bei `0x1E56` ausschließlich aus Slot `+0x48` geladen. Die einzigen Aufrufe von `ViewerRead` sind `0x1E7F` und `0x1EA9`. Der indirekte Aufruf bei `0x387` ist über die drei Aufrufe von `ReadStep` bei `0x598`, `0x634` und `0x6DC` erreichbar. Der gespeicherte EFI-Status geht in die Diagnose ein. Ohne Runtime-Funktionszeiger gibt es keinen Variablenaufruf.

| Variable | GUID | Mindestgröße | Obergrenze |
| --- | --- | ---: | ---: |
| `Setup` | `4DFBBAAB-1392-4FDE-ABB8-C41CC5AD7D5D` | 735 Byte | 4096 Byte |
| `System` | `E947FCF9-DD01-4965-B808-32A7B6815657` | 21 Byte | 4096 Byte |

Die Größenprobe nutzt Länge null und Datenzeiger NULL. Der Leser prüft die angebotene Kapazität vor jedem Datenzugriff und lässt bei Wachstum höchstens drei Leseversuche zu. Vergleichte Länge, Attribute und Inhalt müssen übereinstimmen. Unterschiedlich vorbefüllte Puffer machen übereinstimmende unbeschriebene Bereiche erkennbar. Ein fehlgeschlagener Snapshot erhält Länge null und wird nicht für Feldzugriffe oder Optionsmarkierungen verwendet. Jede Felddekodierung prüft ihre Grenzen erneut. Diagnosen geben Zustände, Größenparameter, Attribute, EFI-Status und statische IFR-Metadaten aus. Die Diagnoseansicht gibt keine Variableninhalte oder physischen Adressen aus.

Weder Produktionscode noch aufgelöster Aufrufgraph enthalten Pfade zu `SetVariable`, `ResetSystem`, `UpdateCapsule`, ConfigAccess, ConfigRouting, FormBrowser, HII-Export, SPI, Flash oder Dateisystemschreibzugriffen. Die interne Umsetzung von Lenovo-UEFI-Diensten wurde in diesem Release nicht durch einen physischen Lauf geprüft.
