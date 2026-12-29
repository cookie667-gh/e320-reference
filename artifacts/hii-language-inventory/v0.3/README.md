# Passive HII-Sprachinventur v0.3

Das neue, separat aktivierbare Profil `passive-languages` fügt `hii.string_languages` hinzu. Pro vorhandener HII-Inventur-ID enthält es den String-Protokollstatus am nachgewiesenen EFI-Publisher, die gültigen Sprachcodes, die Ergebnisse der begrenzten Sekundärabfragen und einen Ergebniszustand. Die Spracheinträge stammen ausschließlich aus der jeweiligen Abfrage. [Datenmodell und Zustände](../../../efi/HII-INVENTORY.md#optionale-sprachinventur-v03) · [Statischer Lenovo-Audit](../../hii-string-audit/v0.1/README.md)

## Eingrenzung

- Für ein geeignetes Handle müssen ALL- und STRINGS-Mitgliedschaft, EFI-Publisher und dessen String-Interface belegt sein. Ein global veröffentlichtes Protokoll dient keiner Ersatzzuordnung.
- Je Abfrage gelten 1.024 Byte, 32 Codes und höchstens eine Wiederholung nach `EFI_BUFFER_TOO_SMALL`. Größen, Terminierung, korrekte zusammenhängende Listensegmente und ASCII-Sprachtags werden geprüft. Ungültige Antworten beenden die Abfrage des jeweiligen Handles. Bereits validierte Daten anderer Handles bleiben erhalten.
- Sekundäre Codes werden nur von belegbaren Primärcodes angefordert. Die flache Lenovo-Sprachliste verliert Paketgrenzen. Kann das nächste Segment nicht zugeordnet werden, zeigt die Zeile `partial`. Der EFI-Rückgabewert `EFI_INVALID_LANGUAGE` wird als dokumentiertes Ergebnis erfasst.
- Im Sprachprofil sind nur die beiden auditierten Sprachmethoden zusätzlich erreichbar. Der optionale Sprachcode kann nicht in das Exportprofil eingebaut werden. In den Host-Builds stimmen beide bisherigen EFI-Dateien bytegenau mit ihren Vergleichsbuilds überein. [Technische Grenzen](../../../efi/SAFETY.md#optionales-sprachprofil)

## Verifikation und verbleibende Grenzen

14 Hosttests bestanden, darunter die acht bestehenden HII-Parserprüfungen und sechs neue Tests mit 25 synthetischen Fällen. Zusätzlich bestanden alle 14 vorhandenen Offline-Viewer-Tests. Der gepinnte EDK-II-Host-Build erzeugte die x64-Datei `E320Inspector-Languages.efi`. Die Prüfung des Sprachprofils bestand ausschließlich aus Hosttests sowie Quellcode-, Build- und Binärprüfung. Das Profil wurde weder auf dem E320 noch in einer UEFI-VM ausgeführt.

Am separaten Lenovo-Advanced-Publisher ist das String-Interface bislang nicht belegt. Das Profil meldet `unavailable`, wenn dieser Publisher im realen Bestand kein String-Interface bereitstellt. Die E320-Laufzeitzuordnung, die tatsächlich sichtbaren Sprachcodes und die Rückgabestatus sind ungeprüft. Eine spätere Geräteausführung benötigt eine gesonderte Freigabe. [Prüfprotokoll](test-results.txt) · [Prüfsummen der Host-Builds](SHA256SUMS.txt) · [Build-Anleitung](../../../efi/README.md#build)
