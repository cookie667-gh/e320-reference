# E320 EFI Inspector v0.1 · HII-Export-Audit

Der [Analysebericht](../../../efi/HII-EXPORT-ANALYSIS.md) wertet die [statischen Belege und VM-Aggregate](static-evidence.txt) aus. Das [Skript](static-audit.py) benötigt Python 3 und GNU `objdump`. Verwende den vorhandenen Extraktionsordner für das E320-Image aus Lenovo-Paket 8NUJ13US mit den benannten PE- und TE-Dateien. Als zusätzliche Eingaben dienen das Original-FL1 und die vorhandenen OVMF-Berichte für das passive und das Exportprofil.

```sh
python3 artifacts/hii-export/v0.1/static-audit.py /pfad/zur/e320-extraktion \
  --fl1 '/pfad/zum/original/$0A8N000.FL1' \
  --vm-report /pfad/zum/passiven/report.json \
  --vm-report /pfad/zum/export/report.json
```

`--fl1` und `--vm-report` sind optional. Die bereitgestellte Ausgabe wurde mit beiden VM-Berichten erzeugt. Das Skript meldet Modulnamen, Hashes, Literal- und Instruktionsbefunde sowie aggregierte HII-Zahlen. Für die Binärbefunde liest es normalisierte Disassemblierung zwecks Sichtkontrolle. Die Heuristik zur Suche nach Notify-Registrierungen kann weder eine vollständige Liste noch den tatsächlichen Bootzustand belegen. Die erzeugten Belege enthalten keine Firmware-Binärdateien, Rohpakete oder Variableninhalte.
