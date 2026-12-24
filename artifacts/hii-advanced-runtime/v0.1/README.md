# Passive Lenovo-Advanced-Metadatenprüfung · v0.1

Die passive HII-Inventur bestätigt eine Lenovo-Advanced-Zuordnung nur bei einer einzelnen lesbaren Protokollinstanz, einem eindeutigen Treffer und einem identischen EFI-Handle aus `GetPackageListHandle()`. Das Ergebnis erscheint als zusätzlicher Abschnitt `hii.lenovo_advanced`. Er enthält eine lokale Inventur-ID, gezählte Treffer und feste Prüfkategorien. [Berichtsformat](../../../efi/HII-INVENTORY.md#lenovo-advanced-metadaten)

Die Prüfung folgt der [statischen Rekonstruktion des Lenovo-Publishers](../../hii-advanced-metadata/v0.1/README.md). Die Prüfung begrenzt den Zugriff anhand der Speicherkarte auf den 16-Byte-Block und wertet darin ausschließlich die bekannten Felder aus. Das unbekannte Feld bei `+0x06` wird übersprungen. Die vorhandene Rückzuordnung der Inventur wird wiederverwendet. Dadurch erreicht der aus dem Datenblock stammende Handle weder eine Firmwaremethode noch die JSON-Ausgabe. [Implementierung](../../../efi/HiiAdvanced.c)

## Nachweise und Grenzen

- **Reguläres OVMF.** Zwei vollständige passive Läufe liefern identische HII-Inventuren und melden das Lenovo-Protokoll erwartungsgemäß als `not-found`. Ein zusätzlicher FAT16-Lauf bestätigt den negativen Befund. Der überwachte HII-Export-Einstieg bleibt in allen drei Läufen unaufgerufen. Der passive Start von VirtIO wird weiterhin abgelehnt.
- **Synthetische Schnittstellen unter OVMF.** 14 Fälle prüfen die Produktionsimplementierung einschließlich ihrer JSON-Ausgabe. Darunter sind alle fünf Ergebniszustände, mehrere Protokoll-Handles, doppelte Inventurtreffer, ein ungültiger Zeiger, leere oder abweichende EFI-Rückzuordnungen und ein unvollständiges Inventar. Das unbekannte Feld ist im positiven Test absichtlich ungleich null. Ein exakter JSON-Vergleich erkennt zusätzliche Felder und die Ausgabe roher Handlewerte oder Interface-Bytes. Die Test-EFI registriert keine Protokolle und verwendet ihre eigenen Testdaten.
- **Host-Regression.** Acht IFR-Parser-Tests und 14 Viewer-Tests bestanden. Der statische Lenovo-Beleg ließ sich bytegleich reproduzieren.
- **Physischer E320.** Verfügbarkeit, Layout und Lebensdauer der tatsächlich veröffentlichten privaten Instanz, ihre konkrete lokale Inventur-ID und die Übereinstimmung der EFI-Handles sind erst in einem realen Lauf überprüfbar. Die aktuelle Arbeit enthält für diese Punkte keine Messwerte. Das private Interface verweist auf eine HII-Paketliste und liefert keinen Verweis auf das ursprüngliche Loaded-Image-Handle. [Testbelege](test-results.txt)

## Reproduktion

Der vorhandene Runner baut den Inspector und die getrennte Test-EFI. Er startet das passive Profil und die Test-EFI in separaten OVMF-VMs.

```sh
artifacts/hii-driver-correlation/v0.1/reproduce-ovmf.sh \
  /pfad/zu/edk2 /pfad/zu/OVMF_CODE_4M.fd /pfad/zu/OVMF_VARS_4M.fd /pfad/zu/neuen-testdaten
```

[Automatisierte Hosttests und OVMF-Prüfungen](../../../efi/TESTING.md)
