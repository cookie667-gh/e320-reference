# Passive HII-Treiberzuordnung · E320 EFI Inspector

Eine HII-Liste kann über das zugeordnete EFI-Handle direkt mit einem geladenen Image verbunden sein. Ein zweiter standardisierter Weg führt über ein auf genau diesem Handle installiertes, sich selbst bestätigendes Driver Binding zu dessen ImageHandle. Der Inspector meldet nur eindeutige Beziehungen als bestätigt. Protokollpräsenz, unvollständige Beziehungen und widersprüchliche Image-Ziele erhalten eigene Zustände. [Felder und Zuordnungsregeln](../../../efi/HII-INVENTORY.md#zuordnung-zum-geladenen-efi-image)

## Befund am statischen Lenovo-Image

Für `PlatformSetupAdvancedDxe` aus 8NET37WW v1.21, FFS `CFEF94C4-4167-466A-8893-8779459DFA86`, wurden im extrahierten PE die folgenden **Modul-RVAs** nachverfolgt.

| Stelle | Beobachtung |
| --- | --- |
| `0x3B88A`, `0x3B933–0x3B948` | Das Modul speichert sein ursprüngliches ImageHandle und fragt Loaded Image auf diesem ImageHandle ab. |
| `0x3BE03–0x3BE2A`, `0x3F176–0x3F183` | Ein separates, zunächst leeres EFI-Handle wird durch Installation eines Device Path erzeugt. `NewPackageList()` erhält dieses Handle. |
| `0x3F0F9–0x3F172` | Der veröffentlichte Pfad besteht aus einem Hardware-Vendor-Knoten der Länge 28 mit der **HII-Datenbank-GUID**, einem dort abgelegten Monotonic Count und dem Endknoten. Der Knoten bezeichnet keine Firmware-Volume-Datei. |
| `0x3CDA2` und `0x3BE96` | Config Access und das private Advanced-Metadatenprotokoll werden im Initialisierungspfad am HII-assoziierten Handle veröffentlicht. Eine Driver-Binding-Verknüpfung zum ursprünglichen ImageHandle ist in diesem Pfad unbelegt. |

Der statische HII-Publisher ist damit identifiziert. Für den passiven Standard-Pfad fehlt bei der gezeigten Registrierung die Verbindung vom HII-assoziierten Handle zum geladenen Advanced-Image. Eine gleichlautende FFS-GUID in einem separat aufgefundenen Image reicht für eine Zuordnung nicht aus. Das private Metadatenprotokoll kann einen Lenovo-spezifischen Ausgangspunkt für spätere Analyse liefern. Sein Datenblock wird in dieser Version nicht gelesen. Das reale E320 wurde für diese Untersuchung nicht gestartet. [Firmware-Hash und Registrierung](../../../efi/HII-EXPORT-ANALYSIS.md) · [Bisheriger Abgleich mit den 22 gemeldeten Handles](../../hii-correlation/v0.1/README.md)

## Tests

- **Echte OVMF-Inventur:** Die passive Anwendung lief zweimal mit frischen FAT32-Medien und identischen HII-Berichten. Drei der zwölf Listen verwiesen direkt auf insgesamt zwei geladene Images. Fünf hatten ein Datenbank-Handle ohne passende Image-/Binding-Schnittstelle. Vier konnten mangels zugeordnetem EFI-Handle nicht geprüft werden. Der überwachte Export-Einstieg wurde in keinem Lauf erreicht.
- **Synthetische Fälle unter OVMF:** Eine separate Test-EFI führt denselben Resolver mit lokal bereitgestellten Schnittstellenstrukturen aus. Sie prüft bestätigte und fehlende Wege, widersprüchliche Image-Ziele, fehlerhafte Bindungen, fehlende Zielprotokolle und begrenzte Device-Path-Erkennung. Der Test installiert keine künstlichen HII- oder Driver-Binding-Protokolle und ruft keine HII-Exportfunktion auf.
- **Regression:** Acht vorhandene IFR-Parser-Tests und 14 Viewer-Tests bestanden. Die Belege enthalten aggregierte Zahlen, Testfallnamen und Softwarestände. Die von der VM erzeugten Rohberichte verbleiben im lokalen Testordner. [Testergebnisse](test-results.txt)

```sh
artifacts/hii-driver-correlation/v0.1/reproduce-ovmf.sh \
  /pfad/zu/edk2 /pfad/zu/OVMF_CODE_4M.fd /pfad/zu/OVMF_VARS_4M.fd /pfad/zu/neuen-testdaten
```
