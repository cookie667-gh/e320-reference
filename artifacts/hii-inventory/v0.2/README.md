# E320 EFI Inspector v0.2 · passive HII-Inventur

- [E320Inspector.efi](E320Inspector.efi) ist die getestete passive x64-EFI-Datei. [SHA-256](SHA256SUMS.txt)
- [OVMF-Beispiel](ovmf-hii-example.json) zeigt den vollständigen HII-Abschnitt und die relevanten Firmware-Metadaten aus einem VM-Lauf. Der Auszug enthält keine Variableninhalte.
- [Testbelege](test-results.txt) dokumentieren drei passive OVMF-Läufe mit überwachtem Export-Einstieg, die Ablehnung des VirtIO-Startmediums und die unveränderten Parser-/Viewer-Prüfungen.
- [Reproduktionsskript](reproduce-ovmf.sh) baut und startet die VM-Prüfungen mit bestehendem EDK II und OVMF. [Ausführung und Testgrenzen](../../../efi/TESTING.md)
- [Berichtsschema und Sicherheitsbewertung](../../../efi/HII-INVENTORY.md)

Die zwei FAT32-Läufe ergaben identische HII-Inventuren. Der passive Inspector erfasste unter diesem OVMF-Build zwölf HII-Handles, davon sechs mit Forms. Die Datenbank lieferte für acht Paketlisten ein EFI-Handle. Das HII Package List Interface war systemweit vorhanden. Bei keinem dieser acht zugeordneten EFI-Handles war es verfügbar. Die Systemtabelle enthielt weder einen Datenbank- noch einen Konfigurationssnapshot. Das E320 wurde nicht gestartet. [OVMF-Beispiel](ovmf-hii-example.json)
