# Statischer Audit der HII-String-Schnittstelle

**ThinkPad Edge E320, BIOS 8NET37WW v1.21.** Die native Implementierung liegt in `SystemHiiDatabaseDxe` (FFS `348C4D62-BFBD-4882-9ECE-C80BB1C4783B`). Die Methodenzuordnung wurde aus der veröffentlichten VTable und die Standard-Speicherfunktionen aus der Boot-Services-Tabelle von `DxeMain` rekonstruiert. [Binärbelege](evidence.md) · [Prüfsummen](SHA256SUMS)

| Methode | RVA | Statische Freigabe | Maßgeblicher Befund |
| --- | --- | --- | --- |
| `GetLanguages` | `0x6D20` | **freigegeben** | Der geschlossene Kontrollfluss liest Datenbanklisten und Sprachheader. Er schreibt in den Ausgabepuffer, den Größenparameter und den eigenen Stack. |
| `GetSecondaryLanguages` | `0x6E34` | **freigegeben** | Der geschlossene Kontrollfluss durchsucht Sprachheader und kopiert bei Erfolg den sekundären Sprachanteil. Die Methode kann auch bei vorhandenem Primärcode `EFI_INVALID_LANGUAGE` liefern. |
| `GetString` | `0x6A50` | **bedingt freigegeben** | Der eingegrenzte Leseweg für bekannte reguläre Tokens eines verifizierten Advanced-Pakets verwendet zusätzlich Boot-Services-Speicherkopien und Stackinitialisierung. Der allgemeine Pfad umfasst optionale Font-Allokation und einen Sonderpfad mit Änderungen an RAM-internen Font-Listen. |

Die Freigaben gelten für korrekt initialisierte Boot Services, aktuelle über die HII-Datenbank bezogene Handles, konsistente Paketlisten und gültige Caller-Puffer. Für `GetString` gelten zusätzlich eine vorab belegte Sprache und Token-Präsenz in dieser Sprache, `StringFontInfo=NULL` und ein verifizierter, zum statischen Paket passender Laufzeitbestand. Die bestätigte Zuordnung des Advanced-Handles belegt diese Übereinstimmung der Stringpakete noch nicht. Damit rechtfertigt der Audit die spätere passive Sprachinventur. Ein Live-Aufruf von `GetString` bleibt bis zur Klärung seines Laufzeit-Datenbestands und einer gesonderten Freigabe offen. [Parameter, Statuscodes und Grenzen](method-analysis.md) · [Aufrufgraph](call-graph.md)

Im untersuchten direkten Modulcode gibt es für diese drei Methoden keinen belegten Zugriff auf NVRAM, Flash oder Hardware-Register und keinen HII-Export-, Config-Access-, Config-Routing- oder Browser-Dispatch. Die generischen DXE-Poolpfade können beim Absenken des TPL bereits wartende EFI-Ereignisse aufrufen. Deren Laufzeitziele und Auswirkungen liegen außerhalb der Freigabe. [Aufrufgraph](call-graph.md)

Acht bestehende Offline-Parserprüfungen einschließlich des Advanced-Originaldatensatzes bestanden. Eine zweite, unabhängige Dekodierung bestätigte die zentralen Call-Sites und die vier Sprachpakete. Die Prüfung war rein statisch. [Reproduktion und Prüfergebnisse](evidence.md)
