# UEFI und Setup

UEFI-Komponenten, HII-/IFR-Analysen und Dokumentation der erweiterten Setup-Formulare.

## Offline-Viewer

1. [advanced-viewer.html](../advanced-viewer.html) lokal im Browser öffnen.
2. **JSON-Datei öffnen** wählen und [advanced-viewer-v1.json](../results/advanced-viewer-v1.json) auswählen.
3. Über die Formularliste navigieren. Unter **Ausdruck · IFR/Postfix** stehen die Operanden der jeweiligen Bedingung. Frageverweise zeigen Frage-ID und Quellformular, auch wenn dieses vom aktuell angezeigten Formular abweicht.

Der **Bedingungskörper** zeigt betroffene Fragen und Textanweisungen sowie untergeordnete Bedingungen in IFR-Reihenfolge. `SuppressIf`, `GrayOutIf` und `DisableIf` sind mit Typ und Offset bezeichnet. Ein bedingter Formularverweis behält seinen Scope im Quellformular. Mehrdeutige Zuordnungen oder defekte Scope-Grenzen werden an der betreffenden Stelle gemeldet. Betroffene Karten bleiben unter **Einträge ohne eindeutigen IFR-Scope** sichtbar. Das **IFR-Knoteninventar** zeigt unbekannte und nicht zugeordnete Knoten weiter als Rohdaten.

Die Darstellung ist rein strukturell. Gerätewerte mit `current_value: null` erscheinen als **Gerätewert nicht erfasst**. Die Ansicht benötigt nur die HTML- und die JSON-Datei.

## Browser-Tests

Das [Testskript](../tests/offline-viewer.test.cjs) verwendet Node.js und ein vorhandenes Playwright-/Chromium-Setup ausschließlich zum Testen. Mit lokalem Chromium aus dem Repository-Wurzelverzeichnis ausführen.

```sh
CHROMIUM=/usr/bin/chromium node --test tests/offline-viewer.test.cjs
```

Die Tests laufen mit deaktiviertem Netzwerk und prüfen den Originaldatensatz sowie Fehlerfälle mit veränderten Kopien im Arbeitsspeicher. Wenn ein verwalteter Browser `file://` sperrt, testet das Skript denselben HTML-Inhalt in einem leeren Dokument und meldet das im Testlauf.
