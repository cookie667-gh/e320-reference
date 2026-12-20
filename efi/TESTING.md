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
