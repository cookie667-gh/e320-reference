# Statische Prüfung des ausgelieferten EFI-Builds

Das ausgelieferte Binary ist PE32+, Maschinenarchitektur x86-64, Subsystem `0x0A` (EFI Application). Die PE-Importverzeichnisse sind leer. Die Dienstaufrufe wurden im Produktionsquellpfad und im zugehörigen ELF-Linkartefakt `E320AdvancedViewer.debug` geprüft. Linkartefakt-SHA-256 `3ca3f336de6b0f549cfd31f566fefe26bee2d5a384cc831cf735b20fcf370532`.

| Schnittstelle | Linkadresse | Zweck |
| --- | --- | --- |
| Simple Text Output `OutputString` | `0x348` | Katalog, Einträge und Details |
| Simple Text Output `SetAttribute` | `0x399`, `0x433` | Originalattribut wiederherstellen und lokale Ausgabefarben setzen |
| Simple Text Output `QueryMode`, `ClearScreen` | `0x1664`, `0x1CF5` | Konsolenmaße und Bildschirmdarstellung |
| Boot Services `WaitForEvent` | `0x265E` | Auf vorhandenes Eingabeereignis warten |
| Simple Text Input `ReadKeyStroke` | `0x2678` | Tasten lesen |
| Boot Services `GetMemoryMap`, `AllocatePool`, `FreePool` | `0x16CA/0x1768`, `0x172F`, `0x4B8` | Lesbarkeit und RAM-Puffer für die SMBIOS-Erkennung |
| Runtime Services `GetVariable` | `0x551`, `0x5D1`, `0x64C` | Größenabfrage, Lesen und zweite unabhängige Leseprüfung |

Der EDK-II-Einstieg bei `0x2957` speichert Tabellenzeiger im Anwendungs-RAM. Indirekte Sprünge bei `0xA9A` und `0xBBC` gehören zu lokalen PrintLib-Sprungtabellen. Ab `0x2976` liegen Konstanten und Sprungtabellendaten. Die lineare Disassemblierung dieses Bereichs kann scheinbare indirekte Aufrufe erzeugen.

Die beiden `ViewerRead`-Aufrufstellen bei `0x1B2A` und `0x1B59` liegen hinter der unveränderten SMBIOS-Prüfung und einem vorhandenen Runtime-Services-Zeiger. Bei Ablehnung springt `0x1B09` an beiden Aufrufen vorbei. Der Runtime-Funktionszeiger stammt ausschließlich aus Slot `+0x48` für `GetVariable`.

| Variable | GUID | Mindestgröße | Obergrenze |
| --- | --- | --- | --- |
| `Setup` | `4DFBBAAB-1392-4FDE-ABB8-C41CC5AD7D5D` | 735 Byte | 4096 Byte |
| `System` | `E947FCF9-DD01-4965-B808-32A7B6815657` | 21 Byte | 4096 Byte |

Die erste Abfrage hat Länge null und keinen Datenpuffer. Die anschließenden Aufrufe begrenzen ihre Eingabegröße auf die geprüfte Pufferkapazität. Melden sie eine Vergrößerung, beginnt ein neues Lesepaar, höchstens innerhalb dreier Versuche. Byteinhalt, Länge und Attribute müssen übereinstimmen. Die beiden Puffer sind vorab unterschiedlich gefüllt, damit dieselben unbeschriebenen Bytes keine Übereinstimmung vortäuschen. Fehler ergeben eine bestätigte Länge von null. Feldzugriffe prüfen nochmals die zurückgegebene Länge. Daten bleiben im Anwendungs-RAM.

`SetAttribute` betrifft die aktive Textkonsole. Bei fehlender Funktion bleibt der Viewer monochrom. Antwortet die Konsole mit einem Fehler, versucht der Viewer das Originalattribut wiederherzustellen und deaktiviert weitere Farbwechsel. Beim Verlassen wird ein noch ausstehender Wiederherstellungsversuch wiederholt. Die Anwendung erzeugt keine ANSI-Sequenzen.

Weder Produktionscode noch aufgelöster Aufrufgraph enthalten Pfade zu `SetVariable`, `ResetSystem`, `UpdateCapsule`, ConfigAccess, ConfigRouting, FormBrowser, HII-Export, SPI, Flash oder Dateisystemschreibzugriffen. Die interne Umsetzung von Lenovo-UEFI-Diensten wurde in diesem Release nicht durch einen physischen Lauf geprüft.
