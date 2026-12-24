# E320 Reference

Zentrale, versionierte Referenzablage für technische Informationen und Analysen zum Lenovo ThinkPad Edge E320 (Typ 129883G).

## Struktur

- `general/` – allgemeine System- und Hardwaredaten
- `bios/` – BIOS, Firmware, Whitelist und Recovery
- `uefi/` – UEFI, HII, IFR und erweiterte Setup-Formulare
- [`efi/`](efi/README.md) – E320 EFI Inspector, Build und Offline-Auswertung
- [`artifacts/`](artifacts/) – exportierte Ergebnisanhänge und Prüfsummen

## Firmware-Analysen

- [E320 Advanced Viewer v0.1 · eigenständige x64-UEFI-Anwendung](artifacts/e320-advanced-viewer/v0.1/README.md)
- [E320 v1.21 · Advanced-Anzeigeweg, WLAN-Zulassung und PEI-Recovery](artifacts/e320-firmware-paths/v0.1/README.md)

## Umgang mit Dateien

- Ergebnisanhänge direkt unter `artifacts/<arbeitspaket>/<version>/` im Repository ablegen und im jeweiligen Arbeitsbranch mitführen. Für Downloadpakete `SHA256SUMS.txt` beilegen.
- Nur nicht vertrauliche Informationen in diesem öffentlichen Repository ablegen.
- Originaldateien und Analyseergebnisse klar unterscheiden.
- Bei abgeleiteten JSON-Dateien Herkunft, Erstellungsdatum und Prüfsummen dokumentieren.
- Keine Firmware-Schreibversuche oder Änderungen am Gerät aus diesem Repository ableiten, ohne den jeweiligen Sicherheits- und Recovery-Status gesondert zu prüfen.
