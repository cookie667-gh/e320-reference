# Belegregister und Reproduktion

## Firmware- und Modulidentität

PE-RVA bezeichnet eine Adresse relativ zum extrahierten PE. PEI-VA bezeichnet die Adresse mit der im jeweiligen PE hinterlegten ImageBase. FL1-Dateioffset bezeichnet einen Offset im ursprünglichen Update-Container. Ein komprimiert eingebettetes DXE-Modul hat eine belegbare Herkunft aus dem äußeren FV. Sein interner PE-Offset kann nicht durch Addition in einen FL1-Dateioffset umgerechnet werden.

| Lokale Quelle | SHA-256 | Rolle |
| --- | --- | --- |
| `8NET37WW/$0A8N000.FL1` | `782f83a785b0e360e6d5d7d48dae0c1a6f9da160d97bba26a2dc89d346457c51` | E320 v1.21, Basis aller drei Analysen. Bytegleich mit dem E320-FL1 aus dem vorhandenen DOS/El-Torito-Auszug. |
| `8SET34WW/$0A8S000.FL1` | `88da31bbf592cfa8a46cfffddaebb1f6c0d941f6ff0d238b01dc20b7653c3099` | E325-Vergleich, eigenständiges Image. |
| `FvRecovery.fd` | `eff08f0e2e4061866aec638b11579d5ecba5db6983c77e42996148970ff82ffc` | Host-FV des Windows-Pakets. |
| `environment.dll` | `67cb495b044bd65eaa47b411299b6a826357ae07098314001e2fd849a39406b3` | Belegquelle für das Einbinden des Host-FV. |
| `sections.tsv` aus der E320-Extraktion | `3c09a5f44441a63e5d2247e717b6c1396798e0d374944d678b3830bc1878e170` | Erfassungsmanifest der FFS- und PE-Herkunft. Bei frühen PEIMs zählt für den Rohpositionsbeleg die identische eingebettete Sektion. |
| `pci.ids` 2026.12.14 | `a8823166ec538bacd7979af2f5d6ea56667ac12e191a9cb26bae27757b40dd16` | Offline vorliegender gemeinschaftlich gepflegter PCI-Katalog, Zeilen `32502–32569` für Wireless 7260. |
| `usb.ids` 2026.11.25 | `c3d04520dbf4a2e02aa43753dff35d3acbe44900984dba2de9d7344d4fe281ee` | Offline vorliegender USB-Katalog, Zeile `23771` für `8087:07DC`. |

Die Modultabelle stammt aus der vorhandenen E320-Extraktion und wurde gegen die extrahierten PE-Dateien gehasht. Ein Gedankenstrich in der letzten Spalte bezeichnet komprimiert eingebettete DXE-Daten ohne direkten PE-Anfang im Original-FL1.

| PE-Name | FFS-GUID | SHA-256 der PE-Datei | PE-Anfang im Original-FL1 |
| --- | --- | --- | --- |
| `SystemBootManagerDxe` | `73DAB30F-3F9C-4160-B064-439CE16C3EDE` | `225853157697fab3e87da6f2277d8b8abb4be96353b453922c4899676b4ffe96` | – |
| `SystemSetup2Dxe` | `721C8B66-426C-4E86-8E99-3457C46AB0B9` | `ac8aa785113068de02cab9f609ca6ecca083207e33b24302b8fdbc62f60a7318` | – |
| `SystemFormBrowser2Dxe` | `BF646364-2ECE-4D9F-84C7-C33F28689363` | `eef775343b6f23b06f57ceccddaba71425f0c87e60c6c06a6c6daded1d6bcb8b` | – |
| `SystemFormBrowserLayoutDxe` | `245FD85D-6731-41B0-B55F-49A1FC5B0216` | `91ae65477b7bfb2ed9b000c4324290d12f3521774d7b0d76b2427933640ab672` | – |
| `PlatformSetupAdvancedDxe` | `CFEF94C4-4167-466A-8893-8779459DFA86` | `8cb314596358995db698d20a36d1ba046a141aade86242650e312136b7a1ed6a` | – |
| `SystemHiiDatabaseDxe` | `348C4D62-BFBD-4882-9ECE-C80BB1C4783B` | `aec24b7bbcd936983935177bef7462f04db1d726045f4c2ef206dd40ba1197b6` | – |
| `LenovoSetupSecurityDxe` | `6A7B1C86-590E-47A7-971A-C49B408D5ED7` | `c95fa94869dc28ffb98d4e3ac3c8dc12982152c35ffbd36144ac6fffef57edf9` | – |
| `LenovoWmaPolicyDxe` | `79E0EDD7-9D1D-4F41-AE1A-F896169E5216` | `41ebb0bddee99f4906c2811cdb1c4e9474dd5d3a8129ab08d5bc95005306778c` | – |
| `LenovoWmaPciDxe` | `90E01103-F784-4020-91AC-C51E8BF553B2` | `f365250d7eb1d0bc880ff511382d7bd7fad69bacf615c5b1e298625d284dfba2` | – |
| `LenovoWmaUsbDxe` | `E0ADB57E-E1B6-44EC-BF2E-842874A26C83` | `4d5f6a2afdad92f277952ff11aae732fe8c9d10a504af99d7c1f44a6b6567d26` | – |
| `PlatformSetup` | `A4F2909C-5E2A-438A-91BA-272B0923049A` | `1f5ee09c9a2ef663ea291572c06f4a18f39243872aa62369d95cbc9a746c0ffa` | – |
| `PchInitDxe` | `DE23ACEE-CF55-4FB6-AA77-984AB53DE823` | `27ba8f40886f1808df3a55bac0aed2815e95a56c9d8e4aededf423ec4180844a` | – |
| `SmmAslSmi` | `C3EE3EF0-63E6-4F59-A437-AFA63C46C835` | `d21986502eebb32e13cbafc7de9a8bed7d1fbcfe90d2b49239ea770a2178e835` | – |
| `PeiMain` | `52C05B14-0B98-496C-BC3B-04B50211D680` | `53f21cda8d382019ce6d2800959e4cc12ddb850fda457d98daa69e131d8d41d3` | `0x39009c` |
| `SystemFindFvPei` | `DCA41C06-FD2B-41E4-BBE7-946444DB0BD9` | `b4ef20545f1b7a4b958f1d25bc1c3e6efa8455c16d597cdabca82550767e3200` | `0x39239c` |
| `PlatformStage1` | `53984C6A-1B4A-4174-9512-A65E5BC8B278` | `d47e173772bb39e7d9b207ca184ec689987bff168975c239ca8e0611f90b4781` | `0x3d482c` |
| `SystemBootModePei` | `863095D8-3BF4-447C-AE10-15B3AE9936FD` | `09a5979cbecbe07a8570b526ba9a9628dae058465d64552da33390bd4fbb0679` | `0x396074` |
| `SystemUsbBotPei` | `8401A046-6F70-4505-8471-7015B40355E3` | `82bb934cdb6876c1727e4d8d6941a3a626e3a836a208271f020c531dbc99cea2` | `0x3a12cc` |
| `SystemFatLitePei` | `5B60CCFD-1011-4BCF-B7D1-BB99CA96A603` | `4d7dc8b755dfe3c26c84fdd63fdd9717bbf49d5afc61642de3244c5c8624c1b0` | `0x398034` |
| `SystemCdExpressPei` | `31E147A6-D39A-4147-9DA3-BEFD4D523243` | `8602ede7e8f5cf3fc631ed794537a83c584d7dd95dd7bf78e03c5fc0493fc076` | `0x39994c` |
| `SystemCrisisRecoveryPei` | `C6602CDF-E16A-4147-9B9A-0B399498722A` | `0b3f5dc81bf97ed5962d0c09fa657d390f7656def28b62bda601dcbb912a0482` | `0x3a2374` |
| `SystemDxeIplX64Pei (FFS-Dateiname)` | `86D70125-BAA3-4296-A62F-602BEBBB9081` | `dfed30f0e06ede1482e95e2e84f63807d525df7d52ce26ae31389e9d37298b83` | `0x3d6e3c` |
| `SystemCapsuleRt` | `9EA5DF0F-A35C-48C1-BAC9-F63452B47C3E` | `4f6df190b8238c873bd88613dee8b7598f064a0929fe809c75fcbbb2ebd8cc26` | – |
| `SystemCapsulePei` | `C779F6D8-7113-4AA1-9648-EB1633C7D53B` | `d75f5f54a196bd2b465abccf5469519069b5acbd8e90b9608f17ad326ccc532a` | `0x3974dc` |
| `MemoryInit` | `3B42EF57-16D3-44CB-8632-9FDB06B41451` | `cdead757c953b1c77cd2a9df8c5fb8117f708e59c13ff30dcfa92a06c0b903f5` | `0x3a5174` |
| `SystemSecureFlashBootModePei` | `D2CB970C-8622-46E1-9083-DB2EA20CA6E3` | `f969bdc462b5941880428007d83142d1b6cf60bd7fa626e1f660b10a66bb153a` | `0x3969f4` |
| `SystemSecureFlashFvHobPei` | `37DCBC92-179C-4786-A2C7-732E0F3F24DB` | `1e23ab26c6de74bf7c26f3320f404fa44197ef77b345b304b8600e99b90af390` | `0x396df8` |
| `SystemFlashCommunicationSmm` | `B9CABA9B-E5C5-41DC-86E2-E7CEF87B81CB` | `fe1b8bd2d32f2ae5243ff1d3b2e300ce1e79e334ebb6e908fe40a6c24f1f93ef` | – |
| `UsbDongle` | `882C5E65-D37B-441B-A1D9-6C89C5CC3AE1` | `0222bcbe15840392d2ad51ef9c8e88ec8f2cb40fcea0a6e375d7b1a49e001060` | `0x3c6388` |
| `LenovoSecureUpdateDxe` | `A4928C81-0703-4AD7-A32B-7525BC3FE1F5` | `d0bb28691122d1e8b5860111efc3501a028a0ce5f2dfc6da498ecb4c35959735` | – |
| `LenovoOemSecPei` | `5920F406-5868-44F5-A9B9-6D4031481CC9` | `4f70a197495a00d71673ff979753f425081f9797d1080fe18d728bd4aaacda6f` | `0x3cfcec` |
| `SystemVariableSmm` | `65246A3B-33EF-4F7E-B657-A4A633F130B0` | `a54120cc72300c87ac8f0d764bd535354824ce975fc526a7bc600f62f9c49f60` | – |

## Unabhängige Prüfungen

**Advanced-Einstieg.** Die Rohbytes des F1-Datensatzes, die Setup-FFS-Datei und `07 08` aus der DEPEX stimmen mit dem Disassemblierungsweg überein. Die sechs GUID-Einträge aus Browser-`0x280–0x2D0` wurden unabhängig als EFI-GUIDs dekodiert und mit dem Nullabschluss bei `0x2E0` geprüft. Der Suchraum aus 333 extrahierten PE-, zwei TE- und 275 DEPEX-Dateien bestätigt nur je einen statischen Fund für private Advanced-GUID und FormSet-GUID im Advanced-PE sowie für die optionale Listen-GUID im Browser. Der bestehende Metadaten-Verifikator prüft zusätzlich die VTables, Vergleiche, Verknüpfungen und Zugriff auf den globalen String-Dienst gegen die Original-Binärdateien. Der IFR-Parser bestätigt bei separater Prüfung die 35 Forms und den Titel „Advanced“. [Metadaten-Verifikator](../../hii-advanced-metadata/v0.1/verify_metadata.py) · [IFR-Auswertung](../../e320-advanced-ifr/v0.1/README.md)

**Offline-Ausführung.** 86 adressierte Instruktionen wurden über GNU objdump 2.44 erneut gegen die dokumentierten Operanden bzw. Aufruftypen geprüft. Alle 16 vorhandenen nativen Hosttests bestanden, einschließlich Original-PE-Abgleich und Sprachinventur. Alle 14 Offline-Viewer-Tests bestanden. Die Arbeit führte Hostparser, Disassembler und Viewer-Tests aus. Es gab keinen Start von Firmware, EFI-Anwendung oder UEFI-VM und keinen Zugriff auf einen realen Gerätebericht.

```sh
PYTHONDONTWRITEBYTECODE=1 python3 artifacts/hii-advanced-metadata/v0.1/verify_metadata.py /pfad/zur/extraktion
E320_EDK2=/pfad/zu/edk2 E320_ADVANCED_PE=/pfad/zu/PlatformSetupAdvancedDxe.efi \
  PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=efi/tools python3 -m unittest discover -s efi/tests -v
CHROMIUM=/pfad/zu/chromium node --test tests/offline-viewer.test.cjs
```

## WLAN-Regeln und Katalog

Für E320 wurde die Tabelle aus den Originalbytes bis Typ 6 dekodiert, mit der Schleife `0x6B5–0x704` und dem alten Parser `output/results_round2/scripts/wlan/read_wma.py` erneut geprüft. `wma.json` und `ids.json` waren bytegleich mit den bereits gespeicherten Ergebnissen aus `output/results_round2/evidence/wlan/`. Die getrennte Byteprüfung des E325 ergab zwei Typ-0-Regeln. Die Disassemblierung bestätigt den Verweis auf Tabellenstart `0x270`. Die E325-PE-Datei hat SHA-256 `df948fe5bc05719a73819cd5bbb4f63141e47783bf8c266da879e778d125dd22` und dieselbe FFS-GUID wie das E320-Modul. Die alten lokalen Berichte `output/results_round2/01_WLAN_PCI_WHITELIST.md` und `05_BLUETOOTH_USB_PFAD.md` liefern den Vergleich zum bisherigen Befund. Die Katalogbezeichnungen bewerten Modellnamen. Ob eine Firmware-Regel eine konkrete ID akzeptiert, folgt aus Tabelle und Kontrollfluss. [PCI ID Repository](https://pci-ids.ucw.cz/v2.2/pci.ids) · [USB ID Repository](https://usb-ids.gowdy.us/usb.ids)

Eine erneute unabhängige Dekodierung der Regelstruktur ist mit Python und den getrennten extrahierten Policy-Dateien möglich. Die Dateipfade werden als Argumente übergeben.

```sh
python3 - /pfad/e320/LenovoWmaPolicyDxe.efi /pfad/e325/LenovoWmaPolicyDxe.efi <<'PY'
from pathlib import Path
from struct import unpack_from
import sys
for name, offset in zip(sys.argv[1:], (0x220, 0x270)):
    data = Path(name).read_bytes()
    for pos in range(offset, len(data) - 11, 12):
        kind, vendor, device, subvendor, subdevice = unpack_from('<I4H', data, pos)
        print(f'{pos:#06x} {kind} {vendor:04X}:{device:04X} {subvendor:04X}:{subdevice:04X}')
        if kind == 6:
            break
    else:
        raise ValueError(f'Kein Terminator in {name}')
PY
```

## Capsule- und FV-Belege

Acht frühe PE-Dateien (`PeiMain`, `SystemFindFvPei`, `SystemSecureFlashBootModePei`, `SystemCapsulePei`, `SystemFatLitePei`, `SystemCdExpressPei`, `SystemCrisisRecoveryPei`, `SystemDxeIplX64Pei`) wurden byteweise gegen die originalen FL1-Sections verglichen. Das frühe Volume, beide Dateinamen und die identischen FAT/ISO-DEPEX-Bytes wurden zusätzlich direkt aus den Quelldaten geprüft. Die Dateiname-Referenzen im Loader und in den Medien-PEIMs sind damit von der Literalsuche als bloßem Hinweis abgegrenzt.

Die alte PEI-Analyse verwendet häufig absolute PEI-Adressen. Beispielsweise ist `SystemCrisisRecoveryPei` mit ImageBase `0xFFFA2374` eingebunden, sodass die Headerweiche bei `0xFFFA2850` der RVA `0x4DC` entspricht. Für DXE-Module werden die angegebenen Stellen als PE-RVA gelesen. Beispiele für Stichproben:

```sh
objdump -d -M intel --start-address=0xfffa283d --stop-address=0xfffa2944 SystemCrisisRecoveryPei.efi
objdump -d -M intel --start-address=0x3a0 --stop-address=0x6b4 SystemCapsuleRt.efi
objdump -d -M intel --start-address=0x12c24 --stop-address=0x12ccb SystemBootManagerDxe.efi
```

Der vorhandene Vorbericht `work/e320-recovery-concept/v1.0/pei-recovery.md` und die detaillierte Dateisuche in `output/results_round2/03_RECOVERY_CAPSULE.md` wurden als Vergleich gelesen. Wo sie die Möglichkeit eines Recovery-Starts nennen, geht es um den Einstieg und eine Folge von RAM-/DXE-Operationen. Der daraus gerade nicht ableitbare Reparaturabschluss und der nachgeprüfte Runtime-Services-Zweig wurden separat dokumentiert. Das Host-FV besitzt laut separater Extraktion eine andere DXE-Core-Sektion (SHA-256 `0a2c59f2a6656c544f948cbfa502b7e5c7890e271e8928f1c12e12a351ea928c`). Die ausgewerteten Windows- und DOS-Verzeichnisse sowie die `capsule`-Literale beweisen keine vollständige Hersteller-Recovery-Datei. [Lenovo-Readme zur Boot-ISO, 02.08.2013](https://download.lenovo.com/ibmdl/pub/pc/pccbbs/mobiles/8nuj13uc.txt)
