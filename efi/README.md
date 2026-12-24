# E320 EFI Inspector

Native x64-UEFI-Diagnoseanwendung für das ThinkPad Edge E320. Der erste Build erfasst die laufende Plattform und schreibt den Bericht auf das eigene, bestätigte USB-Bootvolume. Der zweite Build testet den vollständigen HII-Capture ausschließlich in QEMU mit OVMF.

| Datei | Profil |
|---|---|
| `E320Inspector.efi` | Passives Geräteprofil. HII-Handle-Inventur und Config-Access-Präsenz. Der Code für den Paketexport ist in diesem Build nicht enthalten. |
| `E320Inspector-Languages.efi` | Optionales passives Sprachprofil. Erfasst Sprachcodes geeigneter Paketlisten. Der Build benötigt eine ausdrückliche Auswahl. |
| `E320Inspector-OVMF.efi` | Virtuelles Exportprofil. Prüft den TCG-Hypervisor und einen bekannten OVMF-Herstellerstring vor der Laufzeitdiagnose. Ausschließlich für virtuelle Tests vorgesehen. |

Die [passive HII-Inventur in v0.2](HII-INVENTORY.md) dokumentiert Pakettypen, bestätigte EFI-Handle-Zuordnungen und veröffentlichte Datenquellen im JSON-Bericht.

Der eigenständige [E320 Advanced Viewer](../artifacts/e320-advanced-viewer/v0.3/README.md) zeigt den eingebetteten Advanced-Katalog auf der UEFI-Textkonsole. Bei passendem Firmwareprofil liest er zwei bekannte Variablen. Quellcode und Build liegen unter [AdvancedViewer/](AdvancedViewer/).

## Build

Verwendet wird TianoCore EDK II `edk2-stable202511` bei `46548b1adac82211d8d11da12dd914f41e7aa775`. Die geprüfte Werkzeugkette ist GCC 14.2, GNU Binutils, Make, NASM, Python 3 und die UUID-Entwicklungsbibliothek für EDK II BaseTools. Für Windows ist ein Linux-Build unter WSL möglich. Ein Windows- oder WSL-Build wurde in diesem Arbeitspaket nicht ausgeführt.

```sh
git clone --branch edk2-stable202511 --depth 1 https://github.com/tianocore/edk2.git ../edk2
git -C ../edk2 submodule update --init --depth 1 \
  BaseTools/Source/C/BrotliCompress/brotli MdePkg/Library/MipiSysTLib/mipisyst
efi/tools/build.sh ../edk2 ../e320-artifacts
```

Der Befehl erzeugt das passive Standardprofil und das OVMF-Exportprofil als PE32+-EFI-Anwendungen außerhalb des Repositorys. Der Arbeitsordner des EDK-II-Checkouts erhält die Build-Zwischendateien. [EDK-II-Quellstand](https://github.com/tianocore/edk2/tree/edk2-stable202511)

Für einen zusätzlichen Host-Build des Sprachprofils:

```sh
E320_BUILD_LANGUAGE_INVENTORY=1 efi/tools/build.sh ../edk2 ../e320-artifacts
```

Der optionale Build erzeugt zusätzlich `E320Inspector-Languages.efi`. Im JSON hat er `profile: "passive-languages"` und ergänzt `hii.string_service` und `hii.string_languages`. Ein global aufgelöster String-Dienst fragt Sprachcodes für bestätigte ALL- und STRINGS-Mitglieder ab. Die USB- und Speicherbestätigung entspricht dem passiven Profil. Die Abfragen und die JSON-Daten wurden ausschließlich mit Host-Fixtures und statischer Prüfung verifiziert. Ein E320-Start des Sprachprofils ist ungeprüft. [Voraussetzungen und Ausgabefelder](HII-INVENTORY.md#optionale-sprachinventur-v05) · [Prüfbericht](../artifacts/hii-language-inventory/v0.5/README.md)

## Vorbereitung des Datenträgers

Für einen später freigegebenen Gerätetest gehört der **passive** Build auf einen externen FAT-Datenträger nach `\EFI\BOOT\BOOTX64.EFI`. Der Name ist der x64-UEFI-Wechselmedienpfad. Unter Windows genügt es, die Verzeichnisse auf einem geeigneten FAT-USB-Datenträger anzulegen und die Datei dorthin zu kopieren. Das folgende Host-Skript erstellt alternativ eine **neue Image-Datei** für ein FAT32-MBR-Medium. Es öffnet kein vorhandenes Volume zum Überschreiben.

```sh
python3 efi/tools/make_media.py ../e320-artifacts/E320Inspector.efi ../e320-artifacts/E320-Inspector-USB.img
```

Das Medium und der Ablauf sind vorbereitet. **Ein Test am E320 bleibt bis zur Klärung des Lenovo-Exportpfads aufgeschoben.** Bei einem später genehmigten Start das **einmalige** Bootmenü mit F12 verwenden und den USB-Eintrag im x64-UEFI-Modus wählen. Wenn das Gerät die Datei unter der vorhandenen Richtlinie nicht startet oder das USB-Volume nicht als solches erkennt, bleibt der Test an dieser Stelle stehen. Der konkrete E320-Bootdialog und die Akzeptanz des Images sind unbestätigt. Die Anwendung fordert vor dem Speichern die Bestätigung mit **S** an. Danach schreibt sie `E320-0001/report.json` oder einen freien Folgedateinamen und wartet vor der Rückkehr zur Firmware auf eine Taste. Die Produktionsdatei kann auf diesem Weg derzeit ausschließlich die passive HII-Inventur erfassen. [Lenovo Hardware Maintenance Manual](https://download.lenovo.com/pccbbs/mobiles_pdf/0a96079_01.pdf) · [UEFI Boot Manager und Wechselmedienpfad](https://uefi.org/specs/UEFI/2.10/03_Boot_Manager.html)

## HII-Captures auswerten

Der OVMF-Build schreibt pro erfolgreichem Capture eine `HII-####.bin` und vermerkt Paketgrenzen sowie Status im Bericht. Die Auswertung läuft am PC.

```sh
python3 efi/tools/hii.py /pfad/zu/E320-0001 /pfad/zur/auswertung \
  --reference results/advanced-viewer-v1.json
```

`hii-inspection.json` enthält den Paketindex, dekodierte Sprachpakete und den IFR-Opcode-Baum. Für ein beobachtetes E320-Advanced-FormSet kann zusätzlich `HII-####-advanced.json` im bestehenden Viewer geöffnet werden. Dazu müssen die vom Viewer benötigten vier Sprachpakete vollständig dekodierbar sein. OVMF enthält kein Lenovo-Advanced-FormSet und erzeugt dafür keinen Ersatz. Bericht und Capture-Dateien können sensible gerätespezifische Daten enthalten und bleiben auf dem vorgesehenen lokalen Medium.

[Sicherheitsgrenzen](SAFETY.md) · [Architektur](ARCHITECTURE.md) · [Tests](TESTING.md)
