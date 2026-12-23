# Passive HII-Inventur im E320 EFI Inspector v0.2

Vor der Inventur gelten die bisherigen Startbedingungen. Das x64-Programm verlangt ein passendes externes USB-FAT-Startvolume und wartet im passiven Profil auf **S**. Die Erfassung läuft während der UEFI-Boot-Services-Phase. Der passive Build enthält keinen Aufruf von `ExportPackageLists()`. Der Inspector registriert keine HII-Callbacks. [Sicherheitsgrenzen](SAFETY.md) · [Analyse des Lenovo-Exportpfades](HII-EXPORT-ANALYSIS.md)

## Bericht lesen

Das äußere Format bleibt `e320.inspector.report`, Version 1. `hii.inventory_version: 2` kennzeichnet die zusätzlichen Metadaten. Der Hostparser akzeptiert weiterhin v1-Berichte und erkennt fehlende Paketdateien. Der IFR-Viewer liest wie bisher `e320.advanced.ifr` oder die entsprechende Ausgabe des Hostadapters aus einem **Rohpaketexport**. Dieser passive Bericht liefert eine Inventur und keine Daten für die Rekonstruktion von IFR-Formularen oder Einstellungen. Die vorhandenen `forms_count`- und Statusfelder bleiben für ältere Auswerter vorhanden. Für eine belastbare Zählung bei Fehlern dient `package_type_queries[].handle_count`. [Berichtscode](Hii.c) · [Hostparser](tools/hii.py)

| Feld unter `hii` | Bedeutung |
| --- | --- |
| `package_type_queries` | `ALL` und die standardisierten Typen Forms, Strings, Fonts, Images, Simple Fonts, Device Path, Keyboard Layout und Animations. Jede Abfrage meldet Typcode, Status und Handle-Anzahl. `EFI_NOT_FOUND` bei ausgeführter Typabfrage bedeutet null Treffer. Bei Fehler oder übersprungener Abfrage ist `handle_count: null` ausgegeben. Der Typ GUID bleibt mit `guid-selector-required` offen. Der Standard verlangt für diesen Filter eine konkrete GUID des Erweiterungspakets und bietet keine Wildcard. |
| `observed_handle_count`, `truncated`, `type_only_handles_observed` | Vereinigung der beobachteten Handles aus `ALL` und den Typfiltern. Der Inspector hält höchstens 256 Handles. Sind Handles nur in Typfiltern sichtbar, kennzeichnet das dritte Feld diesen Befund. Dieses Signal kann durch getrennte Abfragezeitpunkte oder unvollständiges `ALL` entstehen. |
| `lists[].id`, `all_member`, `forms`, `package_types` | `id` gilt innerhalb des Berichts. `package_types` nennt die beobachteten Typcodes je Handle, ohne Stückzahl pro Typ, GUID oder Paketlänge. `null` für `all_member` oder `forms` bedeutet, dass die zugehörige Abfrage keine belastbare negative Aussage erlaubt. Hersteller-/Systemtypen und der END-Record werden nicht als Typfilter abgefragt. |
| `lists[].driver_association` | `database-associated` bedeutet, dass `GetPackageListHandle()` erfolgreich ein EFI-Handle geliefert hat. Der Inspector prüft Driver Binding, Component Name und Component Name 2, Device Path, Loaded Image, Loaded Image Device Path und HII Package List **auf genau diesem EFI-Handle**. Das belegt dieselbe Handle-Zuordnung und kein bestimmtes Firmwaremodul oder physisches Gerät. `no-driver-handle` bedeutet Erfolg ohne EFI-Handle, `unresolved` einen nicht auflösbaren Bezug. In beiden Fällen sind die Protokollprüfungen `null`. |
| `lists[].config_access_status` | Getrennte Prüfung auf Config Access am bestätigten EFI-Handle. Ohne zugeordnetes Handle bleibt sie `EFI_NOT_STARTED`. `config_access_interface_nonnull` und die gleichnamigen Informationen der anderen Protokollprüfungen zeigen ausschließlich, ob der Interface-Zeiger bei erfolgreicher Abfrage gesetzt ist. |
| `protocols` | Systemweite Präsenzprüfung standardisierter HII-Protokolle auf bereits installierte Schnittstellen. Der Inspector ruft ausschließlich die bekannten Abfragefunktionen der HII-Datenbank auf. Methodentabellen anderer HII-/Treiberprotokolle, Komponentennamen, Device-Path-Inhalte und HII-Paketressourcen bleiben ungelesen. |
| `sources` | Separater Eintrag für HII-Datenbanksnapshot und Konfigurationssnapshot. Zustände sind `published-pointer`, `not-published`, `null-interface`, `ambiguous` bei Duplikaten und `indeterminate` bei unvollständigem Scan. Der Inspector meldet beobachtete Treffer und Nicht-NULL-Zeiger. Er liest keinen Snapshot-Payload. Die HII Package List Interface-Präsenz erscheint zusätzlich global und am zugeordneten EFI-Handle. |

Die Typabfragen erfolgen nacheinander. Ihre Übereinstimmung ist keine atomare Momentaufnahme. Negative Befunde gelten jeweils für die betreffende Abfrage. Die Ausgabe enthält keine Rohadressen und keine aus Handle-Nummern abgeleiteten Modulidentitäten. [UEFI HII Database Protocol](https://uefi.org/specs/UEFI/2.11/34_HII_Protocols.html#efi-hii-database-protocol-listpackagelists)

## Zuordnung zum geladenen EFI-Image

Jede Inventurzeile ergänzt `driver_association.image_association`. Das äußere Berichtsformat und die bisherigen Felder bleiben für ältere Parser gültig. Eine bestätigte Zuordnung beschreibt ein in diesem Lauf registriertes EFI-Image. Der Eigentümer des HII-Pakets lässt sich daraus nur bestimmen, soweit der HII-Publisher tatsächlich diese standardisierte Bindung verwendet.

1. `GetPackageListHandle()` gibt das EFI-Handle zurück, das der Publisher beim Registrieren der Paketliste angegeben hat.
2. Ein gültiges `EFI_LOADED_IMAGE_PROTOCOL` auf diesem Handle liefert den direkten Weg (`associated-handle`). Alternativ prüft der Inspector `EFI_DRIVER_BINDING_PROTOCOL` auf demselben Handle. `DriverBindingHandle` muss auf das abgefragte Handle zurückzeigen. `ImageHandle` muss gesetzt sein und ein gültiges `EFI_LOADED_IMAGE_PROTOCOL` liefern (`driver-binding`). Bestätigen beide Wege dasselbe Image, ist `via: "both"` ausgegeben.
3. Der Inspector prüft die veröffentlichten Interface-Strukturen und gegebenenfalls den Dateipfad gegen lesbare, begrenzte Bereiche der UEFI-Speicherkarte. Er erkennt nur einen einzelnen Firmware-Volume-Dateiknoten mit gültigem Endknoten. `advanced-firmware-file` bezeichnet einen Abgleich mit der bekannten Advanced-FFS-Datei-GUID. Das Kennzeichen bestätigt keinen Binärhash oder BIOS-Build. Sonstige Firmwaredateien erscheinen als `firmware-file` ohne GUID. Weitere Pfade erscheinen als `other`, `not-supplied`, `unreadable` oder `unverified`.

| Feld | Bedeutung |
| --- | --- |
| `state: confirmed` | Ein eindeutiger Imagepfad. `image_id` ist ein lokaler Zähler. Mehrere HII-Listen können dieselbe ID teilen. |
| `state: ambiguous` | Das HII-zugeordnete Handle und der validierte Driver-Binding-Verweis führen zu verschiedenen geladenen Images. `image_id` bleibt `null`. |
| `state: unavailable` | Auf dem zugeordneten Handle waren weder Loaded Image noch Driver Binding abrufbar. |
| `state: unresolved` | Protokollstatus oder Interfacefelder erlauben keine Bestätigung. Beispiele sind ein abweichender `DriverBindingHandle`, ein unlesbares Interface oder ein nicht auflösbares `ImageHandle`. |
| `state: not-probed` | Die Datenbank lieferte kein verwendbares zugeordnetes EFI-Handle. |
| `reason`, `binding_image_status` | Grund der fehlenden Zuordnung und Status der Loaded-Image-Abfrage auf dem Binding-Ziel. Bei identischem Ziel wird die direkte Abfrage wiederverwendet. `EFI_NOT_STARTED` kennzeichnet eine unterbliebene Zielabfrage. |

Gerätepfad-, Loaded-Image-Device-Path- und Component-Name-2-Protokolle auf dem HII-zugeordneten EFI-Handle bleiben Präsenzsignale. Ein Device Path beschreibt einen Pfad. `GetDriverName()` wäre ein Aufruf in den Treibercode. Controller-Zuordnungen aus offenen Protokollen sowie `ParentHandle` und `DeviceHandle` eines Images beschreiben andere Beziehungen. Der Inspector zieht daraus keine Zuordnung zum HII-Publisher. Er gibt weder Pointer, Handlewerte, Gerätepfade, Seriennummern noch beliebige Firmwaredatei-GUIDs aus. [Driver Binding](https://github.com/tianocore/edk2/blob/46548b1adac82211d8d11da12dd914f41e7aa775/MdePkg/Include/Protocol/DriverBinding.h#L169-L193) · [Loaded Image](https://github.com/tianocore/edk2/blob/46548b1adac82211d8d11da12dd914f41e7aa775/MdePkg/Include/Protocol/LoadedImage.h#L36-L74) · [Lenovo-Befund und Tests](../artifacts/hii-driver-correlation/v0.1/README.md)

## Lenovo-Advanced-Metadaten

Der passive Inspector ergänzt `hii.lenovo_advanced`. Auf Schema-Version 1 und Inventur-Version 2 kommen ausschließlich zusätzliche Felder hinzu. Die Prüfung basiert auf dem in 8NET37WW v1.21 rekonstruierten Interface `821D8B77-246D-4E96-8E10-3467D56AB1BA`. Sie erkennt eine passende Protokollinstanz und bestätigt damit eine Inventurzeile. Das ursprüngliche Loaded-Image-Handle und die Identität des tatsächlich gestarteten BIOS-Builds gehen aus dieser Zuordnung nicht hervor. [Statische Firmware-Belege](../artifacts/hii-advanced-metadata/v0.1/README.md)

1. `LocateHandleBuffer(ByProtocol)` sucht alle EFI-Handles mit der GUID. Nur bei genau einem verwendbaren Handle fragt `HandleProtocol()` den Datenzeiger ab.
2. `ReadableProtocol()` verlangt, dass alle 16 Byte in einem zulässigen lesbaren Bereich der aktuellen UEFI-Speicherkarte liegen. Das Format wird anhand von `0x10` bei `+0x00` und dem bekannten Titel-Token `0x0002` bei `+0x04` geprüft. Der Code überspringt `+0x06`. Der HII-Wert bei `+0x08` dient ausschließlich als Vergleichswert innerhalb der Inventur.
3. Pro Inventurzeile liegt das Ergebnis des ohnehin ausgeführten `GetPackageListHandle()` vor. Bestätigt wird nur ein eindeutiger Inventurtreffer mit erfolgreicher Rückzuordnung auf exakt das EFI-Handle, das die private Instanz veröffentlicht. Das Datenfeld liefert keinen neuen Aufrufparameter für die HII-Datenbank.

| `status` | Bedeutung |
| --- | --- |
| `confirmed` | Genau eine Instanz, gültiges Layout, ein Treffer und bestätigtes EFI-Handle aus der Rückzuordnung. Nur dieser Zustand setzt die lokale `inventory_id`. |
| `not-found` | Die Firmware meldet bei der GUID-Suche `EFI_NOT_FOUND`. |
| `unmatched` | Gültige Instanz ohne Treffer bei verfügbarer, konsistenter ALL-Inventur. |
| `ambiguous` | Mehr als ein gemeldetes Protokoll-Handle oder mehr als ein gleichwertiger Inventurtreffer. |
| `unresolved` | Fehler oder unzureichende Daten, etwa unlesbarer Zeiger, unbekanntes Layout, unvollständige Inventur ohne Treffer oder fehlender bzw. abweichender EFI-Handle aus der Rückzuordnung. |

`instance_count`, `match_count` und `inventory_complete` dokumentieren den Umfang der Abfragen. Ein nicht erhobener Zähler ist `null`. `checks` enthält feste Kategorien für GUID-Suche, Datenprüfung und HII-Rückzuordnung. Der Abschnitt enthält weder rohe Handlewerte noch Pointer, Titel-Tokens oder Interface-Bytes. Speicherkarte, Protokollabfrage und Inventur sind einzelne Momentaufnahmen. Die Bereichsprüfung bestätigt die Speichergrenze, nicht die Herkunft oder dauerhafte Gültigkeit einer beliebigen Instanz. [Ergebnis und Tests](../artifacts/hii-advanced-runtime/v0.1/README.md)

## Erkannte Schnittstellen

- **HII Database** (`EFI_HII_DATABASE_PROTOCOL`). Der Inspector verwendet `ListPackageLists()` und `GetPackageListHandle()`.
- **HII String, Font, Image, Image Ex, Image Decoder und Popup**. Sie stellen typabhängige String-, Schrift-, Bild-, Dekodier- und UI-Schnittstellen bereit. Die Inventur erfasst den Installationsstatus.
- **HII Config Routing, Config Access, Config Keyword Handler und Form Browser 2**. Die Schnittstellen betreffen Konfiguration, Callbacks und Präsentation. Der Inspector erfasst nur, ob sie installiert sind.
- **HII Package List** (`EFI_HII_PACKAGE_LIST_PROTOCOL`). Das Interface zeigt auf Daten einer eingebetteten HII-Ressource und hat keine Methodentabelle. Ein Treffer wird als vorhandener Interface-Zeiger protokolliert. [UEFI HII-Protokolle](https://uefi.org/specs/UEFI/2.11/34_HII_Protocols.html) · [Definition des Paketlisten-Interfaces](https://github.com/tianocore/edk2/blob/46548b1adac82211d8d11da12dd914f41e7aa775/MdePkg/Include/Protocol/HiiPackageList.h)

## Aussage zum vollständigen IFR-Export

Die Typinventur kann die Registrierung eines Forms-Pakets für ein Handle zeigen, aber weder dessen FormSet-GUID noch dessen Bytes. Ein bereits veröffentlichter Datenbanksnapshot wäre eine mögliche Datenquelle für IFR. Ein erkannter Zeiger allein belegt weder die genaue Puffergrenze noch die Herkunft oder Gültigkeitsdauer. Eine veröffentlichte HII-Paketressource kann die vom Image eingebetteten Daten bereitstellen. Auf spätere Ergänzungen in der HII-Datenbank lässt sich daraus nicht schließen. Für das E320 sind Präsenz, Zuordnung und Umfang beider Quellen offen. Der direkte Live-Export bleibt angesichts des nachgewiesenen Lenovo-Dispatchers und der ungeklärten Callback-Registrierungen gesperrt. [Lenovo-Befunde](HII-EXPORT-ANALYSIS.md)

Der [Abgleich der realen E320-Inventur mit dem Offline-IFR](../artifacts/hii-correlation/v0.1/README.md) dokumentiert die 22 gemeldeten Handles und die Grenzen der Zuordnung zu den 35 Advanced-Formularen.

<a id="optionale-sprachinventur-v03"></a>
## Optionale Sprachinventur v0.5

Das Profil `passive-languages` löst den nativen String-Dienst einmal pro Bericht über `LocateProtocol(EFI_HII_STRING_PROTOCOL)` auf. Die globale Systemprotokoll-Inventur, `hii.protocols` und die Sprachinventur verwenden denselben Befund. `SystemHiiDatabaseDxe` veröffentlicht den Dienst auf dem EFI-Handle der Datenbank. `PlatformSetupAdvancedDxe` registriert seine Paketliste mit einem eigenen EFI-Publisher. v0.3 verlangte fälschlich das String-Interface auf diesem Publisher. v0.5 verwendet den globalen Dienst und übergibt den HII-Handle der jeweiligen Paketliste als separates Argument. [Handle- und Installationsbelege](../artifacts/hii-string-publisher/v0.4/README.md) · [Statischer String-Audit](../artifacts/hii-string-audit/v0.1/README.md)

Eine Paketliste ist geeignet, wenn die ALL- und STRINGS-Abfragen erfolgreich waren, der HII-Handle in beiden Ergebnissen erfasst wurde und der globale Dienst verwendbar ist. Eine ungeklärte Publisher-Zuordnung bleibt in `hii.lists` dokumentiert und beeinflusst die Sprachabfrage nicht. Die bisherige Publisher- und Loaded-Image-Zuordnung bleibt unabhängig.

Das optionale Profil ergänzt `hii.string_service` mit `scope: "global"`, `locate_status`, `state` und gegebenenfalls `reason`. Die Dienstzustände sind `available` bei geprüfter VTable und ausführbarem `GetLanguages`-Einstieg, `unavailable` bei fehlendem Dienst und `error` bei Suchfehler, Nullzeiger oder nicht verwendbarem Interface. Der globale Status erscheint auch bei einem leeren `hii.string_languages`-Array. Die früheren `protocol_present`- und `protocol_status`-Felder je HII-Zeile entfallen. Sie hätten eine Installation auf dem Publisher suggeriert. Schema-Version, Inventur-IDs und die bisherigen Felder in `hii.lists` bleiben erhalten. Der Standardbuild führt keine Sprachabfragen aus.

| Feld je Zeile in `hii.string_languages` | Bedeutung |
| --- | --- |
| `id` | Bestehende HII-Inventur-ID. |
| `get_languages_status`, `codes` | EFI-Status des letzten Versuchs und vollständig validierte, unveränderte, flache Sprachliste. `EFI_NOT_STARTED` kennzeichnet eine unterbliebene Methodenabfrage. `codes: null` bei fehlender oder ungültiger Ausgabe. |
| `secondary` | Nur tatsächlich versuchte Abfragen. Jeweils `primary`, `status`, `codes` sowie bei Bedarf `reason`. `codes: null` kennzeichnet unbestätigte Sekundärcodes, `[]` eine gültige leere Liste. |
| `state`, `reason` | `complete` bei gültigem Ergebnis für alle abgegrenzten Primärcodes, einschließlich `EFI_INVALID_LANGUAGE` am letzten Primärcode als dokumentiertem Resultat ohne bestätigte Sekundärcodes. `partial` bei gültiger Sprachliste mit offener oder fehlerhafter Sekundärzuordnung. `unavailable` bei fehlenden Voraussetzungen. `error` bei Abfrage- oder Validierungsfehler vor einer gültigen Sprachliste. `reason` beschreibt die jeweilige Grenze. |

Lenovo hängt die Sprachheader einschließlich ihrer Sekundärcodes aneinander. Daraus ist nur der erste Code unmittelbar als Primärcode identifizierbar. Der Inspector fragt ihn ab und rückt nur dann zum nächsten Primärcode vor, wenn die validierten Sekundärcodes genau zum direkt folgenden Segment der flachen Liste passen. Ist der nächste Code wegen des Lenovo-Präfixvergleichs mehrdeutig oder kommt `EFI_INVALID_LANGUAGE` vor einem verbleibenden Segment, hält die Abfrage auf diesem Handle an. Der Status allein unterscheidet beim geprüften Lenovo-Treiber einen fehlenden Hauptsprachcode nicht von einem Header ohne Sekundärcodes. Die Inventur übernimmt keine erwarteten Sprachen aus dem Offline-IFR.

Jede Abfrage beginnt mit 64 Byte. Es gibt höchstens eine Wiederholung und ein Limit von 1.024 Byte, 32 Codes und 63 Zeichen pro Tag. Erfolgsgröße, NUL-Abschluss, Listengrenzen und die unterstützte ASCII-Sprachtag-Syntax werden geprüft. Die Syntaxprüfung prüft keine IANA-Registrierung. Historische irreguläre Tags können abgelehnt werden. Nach einem ungültigen oder inkonsistenten Resultat endet die Auswertung dieses Handles. Andere Inventurzeilen bleiben unabhängig. [Hosttests und Sicherheitsgrenzen](../artifacts/hii-language-inventory/v0.5/README.md)
