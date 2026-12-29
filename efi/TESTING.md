# Prüfungen

## Hosttests

```sh
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=efi/tools python3 -m unittest discover -s efi/tests -v
```

Der optionale achte Test vergleicht die vorhandenen Originalpakete gegen das versionierte Viewer-Modell. Dafür `E320_ADVANCED_PE` auf das vorhandene extrahierte `PlatformSetupAdvancedDxe.efi` setzen. Der Test erzeugt zur Kontrolle ausschließlich einen Paketlistenkopf im Speicher. Er führt keine Firmware aus und ändert weder FL1 noch JSON.

Im Cloud-Arbeitsbereich bestanden alle acht Tests einschließlich der Originalpakete. Geprüft wurden Paket- und Opcode-Grenzen, fehlende END-Records, Scopes, unbekannte Opcodes, Stringblöcke, fehlgeschlagene Captures, fehlendes HII-Protokoll im Bericht und die serialisierte Advanced-Projektion. Dazu bestanden die 14 bestehenden Browser-Tests. Der Viewer öffnete außerdem das Adapter-JSON der Originalpakete mit allen 35 Formularen und korrekt verschachtelten Bedingungen. Das Browser-Testing verwendete wegen gesperrtem `file://` ein Offline-Dokument mit identischem HTML.

## Virtuelle UEFI-Tests

Geprüft mit QEMU 10.0.13 im TCG-Modus und Debian OVMF 2025.02-8+deb13u1. QEMU erhält pro Test eine neue Kopie des OVMF-Variablenspeichers, keinen Netzadapter und ein neues FAT-Image. Für den passiven Test sendet der Host die Bestätigung nur an die virtuelle Konsole. Das Hostskript beendet QEMU nach der ausgegebenen Abschlussmarke.

```sh
python3 efi/tools/ovmf_smoke.py \
  --code /usr/share/OVMF/OVMF_CODE_4M.fd --vars /usr/share/OVMF/OVMF_VARS_4M.fd \
  --efi ../e320-artifacts/E320Inspector-OVMF.efi --work ../e320-ovmf-export
```

Für den Gerätenachbau das passive Binary, einen neuen Arbeitsordner sowie `--passive --mbr` angeben. `--passive --fat16` prüft zusätzlich FAT16. `--non-usb` mit dem OVMF-Binary startet über VirtIO und prüft die Ablehnung des Ausgabeziels.

| Prüfung | Beobachtung |
|---|---|
| OVMF-Exportprofil, FAT32-USB | Gültiger JSON-Bericht mit CPUID, PCI, ACPI, SMBIOS, Protokoll- und Variableninventur. 12 Paketlisten exportiert, davon sechs Handles mit Forms. Nativ erfasste Typen, Offsets und Längen stimmen mit dem Host-Parser überein. Dieser dekodierte sieben Formularpakete, insgesamt 185 IFR-Knoten, sowie 15 Sprachpakete mit en-US und fr-FR. |
| Passives Profil, MBR-FAT32 und FAT16 | Start, Bestätigung und JSON-Ausgabe. Jeweils fünf PCI-Geräte, sieben ACPI-Tabellen, acht SMBIOS-Einträge, 25 Variableinträge und zwölf HII-Handles. Keine HII-Paketdateien. |
| VirtIO-Start ohne USB-Gerätepfad | Anwendung meldet die Ablehnung des Ausgabeziels. Kein Berichtsordner auf dem virtuellen Medium. |
| Wiederholter EDK-II-Build | Beide x64-EFI-Dateien waren bei zwei Builds desselben Quellstands und Werkzeugsets bytegleich. |

Nicht geprüft sind das Startverhalten, das Layout des Firmwareprotokollbestands und die physische Datenträgererkennung am E320. Für eine fehlende HII-Schnittstelle wurde der Hostpfad mit einem synthetischen Report geprüft. Es wurde keine speziell beschnittene OVMF-Firmware gebaut. Die Standard-OVMF-Captures enthalten kein Lenovo-Advanced-FormSet. Die Prüfung dieses Adapters beruht auf den bereits extrahierten Originalpaketen. Eine native Windows-Verifikation wurde nicht durchgeführt.

## Passive HII-Inventur v0.2

```sh
artifacts/hii-inventory/v0.2/reproduce-ovmf.sh \
  /pfad/zu/edk2 /pfad/zu/OVMF_CODE_4M.fd /pfad/zu/OVMF_VARS_4M.fd /pfad/zu/neuen-testdaten
```

Der Runner baut beide Profile mit dem gepinnten EDK II und startet ausschließlich die passive EFI-Datei. Er prüft zwei frische FAT32-VMs auf identische `hii`-Abschnitte, eine FAT16-VM und die Ablehnung eines VirtIO-Startvolumes. Pro VM startet der Runner mit einer privaten Kopie des OVMF-Variablenspeichers. Zur Laufzeit werden die Anzahl der HII-Handles, Pakettypabfragen, Zuordnungsstatus, Protokollinformationen und Snapshot-Indikatoren geprüft. Das Laufwerk darf keine HII-Rohpaketdateien enthalten.

Für den zusätzlichen Exportnachweis hält QEMU die passive EFI-Datei beim ersten `ListPackageLists(ALL)`-Aufruf an. Der Host ermittelt den Aufruf aus den passenden Buildsymbolen und den geladenen Instruktionsbytes. Der Versuch erreicht diesen Haltepunkt und bestätigt damit die Instrumentierung. Anschließend setzt derselbe Test einen QEMU-Ausführungshaltepunkt auf den `ExportPackageLists`-Eintrag derselben OVMF-Protokolltabelle. Ein Treffer vor der Abschlussmeldung lässt den Test fehlschlagen. Der Haltepunkt benötigt weder ein gepatchtes EFI-Programm noch eine Callback-Registrierung. Der temporäre, rein virtuelle QEMU-RAM-Abzug zur Adresszuordnung wird vor der Fortsetzung gelöscht.

Der Laufzeitnachweis gilt für die OVMF-Datenbank ab der ersten HII-Inventurabfrage bis zum Abschluss der Anwendung. Der Buildschalter und der Quellpfad belegen die fehlenden Exportaufrufe der passiven Anwendung. Der VM-Test beobachtet den für `EXPORT_PACK` relevanten Export-Einstieg. Eigenständige Firmwareaktivität vor oder außerhalb der Anwendung und die Callback-Lage auf dem realen E320 werden damit nicht geprüft. [Testbelege](../artifacts/hii-inventory/v0.2/README.md)

## Passive HII-Treiberzuordnung

Der [Reproduktionslauf](../artifacts/hii-driver-correlation/v0.1/README.md#tests) startet die passive Anwendung zweimal mit überwachtem Export-Einstieg und eine separate Test-EFI. Die Test-EFI verwendet echte OVMF-Ausführung und lokale synthetische Driver-Binding- und Loaded-Image-Antworten. Damit prüft sie gezielt Fälle, die in der regulären OVMF-Handle-Datenbank nicht auftreten. Gebaut wird sie nur bei `E320_BUILD_DRIVER_FIXTURES=1`. [Protokoll der Tests](../artifacts/hii-driver-correlation/v0.1/test-results.txt)

## Passive Lenovo-Advanced-Prüfung

Der Runner für die HII-Treiberzuordnung führt zusätzlich 14 Lenovo-Fälle im selben Test-Build aus. Er verwendet die produktive Abfolge und JSON-Serialisierung mit simulierten Ergebnissen der zwei Protokollabfragen. Der Host prüft die vollständige Ausgabe gegen feste Sollwerte und lehnt zusätzliche Felder ab. Die regulären passiven OVMF-Läufe prüfen die Integration des neuen Abschnitts sowie den fehlenden Lenovo-Publisher. [Prüfungen und Grenzen](../artifacts/hii-advanced-runtime/v0.1/README.md)

## Hostprüfung der optionalen Sprachinventur

```sh
E320_EDK2=/pfad/zu/edk2 E320_ADVANCED_PE=/pfad/zu/PlatformSetupAdvancedDxe.efi \
  PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=efi/tools python3 -m unittest discover -s efi/tests -v
```

`test_hii_languages.py` baut ein natives Hostprogramm aus dem produktiven Sprachcode, der Speicherbereichsprüfung und `HiiLanguagesHost.c`. Die 33 synthetischen Fälle prüfen genau eine Suche mit der HII-String-GUID und NULL-Registrierung pro Bericht, den gemeinsamen Instanzzeiger und den konkreten HII-Handle jeder Sprachabfrage. `HandleProtocol` und die drei ausgeschlossenen String-Slots sind Abbruchfallen. Python prüft globale Statusfelder, die davon getrennten Paketlistenzeilen, Mitgliedschaftsregeln und Fehlerisolation.

Ein Buildvergleich mit dem Ausgangsstand sowie Präprozessor- und Binärprüfung belegen die Profiltrennung. Im Sprachprofil verwenden `WriteSystem` und `WriteHii` den bereits aufgelösten String-Dienst. Die Prüfungen enthalten keinen UEFI-Start. Die Ausführung auf der E320-Firmware bleibt offen. [Prüfprotokoll](../artifacts/hii-language-inventory/v0.5/test-results.txt)
