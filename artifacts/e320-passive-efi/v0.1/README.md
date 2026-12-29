# E320 EFI Inspector · passives Startmedium v0.1

Dieses Paket enthält die x64-EFI-Anwendung und ein 64-MiB-Abbild mit MBR und einer FAT32-Partition. Seine einzige Nutzdatei ist `EFI/BOOT/BOOTX64.EFI`. Sie ist bytegleich mit `E320Inspector.efi`. Der Inspector meldet weiterhin seine Anwendungsfassung 0.2. Die Kennung v0.1 bezeichnet dieses Artefaktpaket. [EFI-Datei](E320Inspector.efi) · [USB-Abbild](E320Inspector-USB.img) · [SHA-256](SHA256SUMS.txt)

## Späterer kontrollierter Start

Das Abbild ist für ein dediziertes USB-Testmedium vorgesehen. Alternativ kann die EFI-Datei auf einem bestehenden USB-FAT-Volume unter `EFI/BOOT/BOOTX64.EFI` bereitgestellt werden. Der E320 muss ein x64-UEFI-USB-Startmedium über sein einmaliges Bootmenü akzeptieren. Das Binary ist unsigniert. Die vorhandene Firmware- und Signaturrichtlinie bestimmt, ob es gestartet werden kann. Die konkrete F12-Auswahl, der angenommene USB-Gerätepfad und der sichtbare Lenovo-HII-Zustand sind am E320 noch nicht geprüft. [Voraussetzungen des Inspectors](../../../efi/README.md)

Nach dem Start den angezeigten externen Startdatenträger prüfen. `S` speichert den Bericht in einem neuen Ordner wie `E320-0001/report.json`. Eine andere Taste am ersten Dialog bricht ab. Nach erfolgreicher Ausgabe meldet die Anwendung den Berichtsweg. Eine weitere Taste gibt die Kontrolle an die Firmware zurück. Der Bericht kann gelesene Variableninhalte und individuelle Geräteinformationen enthalten. Reale Geräteberichte gehören in die private Ablage. [Sicherheitsgrenzen und Berichtsdaten](../../../efi/SAFETY.md)

## Produktionspfad und Verifikation

Basis ist Commit `9c052e96836961a63ee7c393d1afd30d91e1d031` mit EDK II `46548b1adac82211d8d11da12dd914f41e7aa775`. Der Build verwendete `X64`, `RELEASE`, GCC und `VM_EXPORT=0`. EDK II `GenFw --zero` entfernte die CodeView-Daten und den lokalen Buildpfad aus dem PE32+-Image. Code und Relokationen wurden dabei byteweise abgeglichen. Der Produktionsbuild enthält die passive HII-Inventur und die Lenovo-Metadatenprüfung. [Build- und Testprotokoll](build-and-test.txt)

Die kontrollierten Produktionspfade verwenden HII-Listenabfragen, die HII-Rückzuordnung, Protokoll-Präsenzprüfungen, begrenzte Metadaten-Lesezugriffe und die vorhandene Datenerfassung. Ausgeschlossen wurden HII-Export, HII-Callback-Aufrufe oder -Registrierungen, Config Access, HII-Konfigurations- und Browsermethoden, Firmwarevariablen- oder Registerschreibzugriffe, SPI-/Flash-Zugriffe und Update- oder Neustartfunktionen im Anwendungspfad. Der beabsichtigte Schreibpfad ist die bestätigte Berichtsausgabe auf dem USB-Startvolume. [Produktionsaudit](build-and-test.txt)

Zwei frische OVMF-VMs starteten jeweils von einer Kopie des bereitgestellten Abbilds. Beide Berichte waren vollständig und der HII-Abschnitt war identisch. `hii.lenovo_advanced.status` war `not-found`, die für normales OVMF erwartete Meldung. Es entstanden keine HII-Rohpaketdateien. Überwachte Exporteinstiege wurden während der HII-Inventur nicht erreicht. Die zusätzliche Beobachtung mit QEMU-Haltepunkten bestätigte den Rücksprung mit `EFI_SUCCESS` und verzeichnete ab der ersten HII-Inventurabfrage keine Aufrufe von `SetVariable`, `ResetSystem` oder `UpdateCapsule`. Der private OVMF-Variablenspeicher war zwischen Bestätigungsdialog und Rücksprung bytegleich. Die Ergebnisse beziehen sich auf das Produktionsbinary und den gewählten OVMF-Aufrufpfad. [Testergebnisse](build-and-test.txt)

Die statische Lenovo-Analyse beschreibt das erwartete Layout der privaten Schnittstelle. Ob im tatsächlichen Startkontext eine passende Protokollinstanz veröffentlicht ist und sich ihr Handle bestätigen lässt, bleibt offen. [Lenovo-Metadatenprüfung](../../hii-advanced-runtime/v0.1/README.md)

## Reproduktion

Im gepinnten EDK-II-Checkout die vorhandenen Build-Konventionen verwenden. Für die Produktionsvariante genügt der erste Build aus `efi/tools/build.sh`, gefolgt von der Bereinigung seiner PE-Debugdaten. `PACKAGES_PATH` auf das `efi`-Verzeichnis des Quellcheckouts setzen. Das USB-Abbild wird immer als neue Datei angelegt.

```sh
export SOURCE_DATE_EPOCH=1764547200
export PACKAGES_PATH=/pfad/zum/e320-reference/efi
export EDK_TOOLS_PATH="$PWD/BaseTools"
make -C BaseTools -j4
source ./edksetup.sh BaseTools
build -a X64 -b RELEASE -t GCC -n 4 -p E320Inspector.dsc -D VM_EXPORT=0
GenFw --zero -o /pfad/zur/ausgabe/E320Inspector.efi \
  Build/E320Inspector/RELEASE_GCC/X64/E320Inspector.efi
python3 "$PACKAGES_PATH/tools/make_media.py" /pfad/zur/ausgabe/E320Inspector.efi \
  /pfad/zur/ausgabe/E320Inspector-USB.img
```

Der vorhandene [OVMF-Smoke-Test](../../../efi/TESTING.md) kann mit `--passive --mbr`, `--watch-hii-export` und den lokalen Symbolen dieses Builds wiederholt werden. Die Header- und LTO-Prüfungen benötigen nur lokal erzeugte Builddateien. Das FAT-Dateisystem trägt Erstellungsmetadaten, daher kann der Image-Hash bei einer Neuerstellung variieren. Die Prüfsummen gelten für die ausgelieferten Dateien.
