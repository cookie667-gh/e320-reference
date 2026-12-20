# E320 BIOS-Funktionsinventar

**Plattform:** ThinkPad Edge E320, Typ 129883G  
**BIOS:** Lenovo 8NET37WW (1.21), 2013-07-16  
**CPU:** Intel Core i5-2430M  
**Chipsatz:** Intel HM65  
**Grafik:** Intel HD Graphics 3000, keine dedizierte GPU  
**Quelle:** `results/advanced-viewer-v1.json`, BIOS-IFR-Analyse und ergänzende Hardwaredaten.

## Bewertungsregeln

- **Bestätigt:** Die Funktion ist für CPU/Plattform belegt und hat einen konkreten Zweck. Das bestätigt nicht automatisch die tatsächliche Wirkung jeder BIOS-Implementierung.
- **Bedingt:** Die Funktion ist vorhanden; Nutzen oder Verfügbarkeit hängen von Hardware, Betriebssystem oder Einsatzfall ab.
- **Nicht übernehmen:** Für diese E320-Konfiguration fehlt Unterstützung oder ein sinnvoller Anwendernutzen.

**Wichtig:** Frage-IDs werden nur eingetragen, wenn sie im bisherigen Analyseprotokoll eindeutig zugeordnet sind. `noch zuzuordnen` bedeutet ausdrücklich nicht, dass die ID unbekannt oder nicht vorhanden ist, sondern dass die Zuordnung vor einer späteren Tool-Implementierung nochmals direkt aus dem IFR-Datensatz verifiziert werden muss.

## 1. CPU und Energieverwaltung

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| Active Processor Cores | noch zuzuordnen | Bestätigt | Anzahl aktiver CPU-Kerne festlegen |
| Intel Hyper-Threading | noch zuzuordnen | Bestätigt | Zwei logische Threads je physischem Kern nutzen |
| Intel SpeedStep | noch zuzuordnen | Bestätigt | Takt und Spannung dynamisch anpassen |
| Boot Performance Mode | noch zuzuordnen | Bestätigt | CPU-Leistungszustand während des Starts |
| Turbo Mode | noch zuzuordnen | Bestätigt | Kurzzeitig höhere CPU-Taktrate bei ausreichender Reserve |
| Long Power Limit (PL1) | noch zuzuordnen | Bestätigt | Dauerhafte CPU-Leistungsaufnahme begrenzen |
| Short Power Limit (PL2) | noch zuzuordnen | Bestätigt | Kurzzeitige CPU-Leistungsaufnahme begrenzen |
| C-States | noch zuzuordnen | Bestätigt | CPU-Ruhezustände und Energieverbrauch steuern |
| C3-State / C6-State | noch zuzuordnen | Bestätigt | Tiefere CPU-Ruhezustände |
| C-State Auto Demotion | noch zuzuordnen | Bestätigt | Bei Bedarf einen weniger tiefen Ruhezustand wählen |
| XD / Execute Disable | noch zuzuordnen | Bestätigt | Ausführung von Code in geschützten Speicherbereichen verhindern |
| Intel VT-x | noch zuzuordnen | Bestätigt | Hardwareunterstützung für virtuelle Maschinen |
| Intel TXT | noch zuzuordnen | Nicht übernehmen | i5-2430M unterstützt TXT nicht |
| C7/C7s | noch zuzuordnen | Nicht übernehmen | Für Sandy Bridge nicht als nutzbare E320-Funktion belegt |
| Dynamic FSB Switching | noch zuzuordnen | Nicht übernehmen | Kein belegter praktischer Nutzen |
| CPU Flex Ratio | noch zuzuordnen | Nicht übernehmen | Kein belegter sinnvoller Anwenderregler |
| Fast Strings / Machine Check | noch zuzuordnen | Nicht übernehmen | Prozessorinterne Funktionen, keine sinnvollen Leistungsregler |
| Turbo Power Limit Lock | noch zuzuordnen | Nicht übernehmen | Sperrt Änderbarkeit; erzeugt selbst keinen Leistungsgewinn |

## 2. PCI Express

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| Root-Port Enable/Disable | 0x0014–0x0019, 0x001B–0x001C; Frage-ID je Port noch zuzuordnen | Bedingt | Einzelnen Root-Port aktivieren; tatsächliche Board-Verbindung muss bekannt sein |
| PCIe Speed | gleiche Port-Formulare; Frage-ID je Port noch zuzuordnen | Bestätigt | Auto/Gen1/Gen2; Verbindungsgeschwindigkeit |
| ASPM | gleiche Port-Formulare; Frage-ID je Port noch zuzuordnen | Bestätigt | Energiesparzustände der PCIe-Verbindung |
| Root Port Clock Gating | 0x0013 / Q00CC | Bestätigt | Nicht benötigte PCIe-Taktsignale abschalten |
| DMI Energiesparmodus | 0x0013 / Q00CD | Bestätigt | Energiesparzustände der Chipsatz-CPU-Verbindung |
| PCIe Hot Plug | Port-Formulare; Frage-ID je Port noch zuzuordnen | Bedingt | Nur bei dafür ausgelegtem Anschluss und Gerät |
| PCIe-USB Glitch Workaround | 0x0013 / Q00CE | Bedingt | Nur bei entsprechendem USB-Kompatibilitätsproblem |
| URR/FER/NFER/CER, CTD, SEFE/SENFE/SECE und PME-Meldungen | Port-Formulare; IDs noch zuzuordnen | Nicht übernehmen | Diagnose- und Fehlerweiterleitung, keine allgemeinen Leistungsregler |
| PEG-Konfiguration | 0x002A | Nicht übernehmen | Keine dedizierte Grafikkarte vorhanden |

## 3. SATA und Laufwerke

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| SATA Controller | 0x000F / Q005A | Bestätigt | SATA-Controller aktivieren/deaktivieren |
| SATA Mode IDE/AHCI/RAID | 0x000F / Q005B | Bestätigt | Controller-Betriebsmodus; AHCI ist für die Plattform relevant |
| RAID Alternate Device ID | 0x000F / Q005C | Nicht übernehmen | Spezielle RAID-Treiberkompatibilität |
| Aggressive Link Power | 0x000F / Q005D | Bestätigt | SATA-Link-Energiesparen |
| ALPM Mode Select | 0x000F; Frage-IDs je Port noch zuzuordnen | Bestätigt | Partial/Slumber/Disabled für SATA-Links |
| SATA Hot Plug / Interlock / External Port / Port Multiplier / PortTopology | 0x000F; IDs je Port noch zuzuordnen | Nicht übernehmen | Hardwareverdrahtung und Controller-Unterstützung nicht nachgewiesen |
| RAID 0/1/5/10, IRRT | 0x0037 | Nicht übernehmen | HM65 bietet keine entsprechende RAID-Unterstützung |
| LED Locate | 0x0037 | Nicht übernehmen | SGPIO-/LED-Hardware nicht nachgewiesen |

## 4. USB

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| BIOS Level USB | 0x0002 / Q0020 | Bestätigt | USB-Unterstützung im BIOS/Setup; Abschalten kann USB-Tastatur im Setup verhindern |
| USB Legacy | 0x0002 / Q0021 | Bestätigt | Firmware-Unterstützung für ältere Betriebssysteme |
| EHCI1 | 0x0021 / Q0150 | Bestätigt | Ersten USB-2.0-Controller steuern |
| EHCI2 | 0x0021 / Q0151 | Bestätigt | Zweiten USB-2.0-Controller steuern |
| USB Per-Port Disable Control | 0x0021 / Q0152 | Bestätigt | Einzelne Chipsatz-USB-Ports schaltbar machen |
| USB Port 0–13 | 0x0021 / Q0153–Q0160 | Bedingt | Einzelne Ports; physische Buchsen-Zuordnung noch nicht belegt |
| USB Provision / USB-R Feature | 0x001F / Q003A, Q0040 | Nicht übernehmen | Praktischer Effekt nicht ausreichend dokumentiert |
| PCIe-USB Glitch Workaround | 0x0013 / Q00CE | Bedingt | Nur bei konkretem Kompatibilitätsproblem |

## 5. Netzwerk

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| PCH Internal LAN | 0x0011 / Q0168 | Bestätigt | Internen kabelgebundenen Netzwerkcontroller aktivieren |
| LAN OPROM Selection | 0x0011 / Q0169 | Bedingt | Netzwerk-Boot-Unterstützung |
| Wake on PCH LAN | 0x0011 / Q016A | Bestätigt | Rechner über das Netzwerk aufwecken; zusätzlich OS-/Standby-Konfiguration nötig |
| ASF Support | 0x0011 / Q016B | Nicht übernehmen | Unternehmensweite Fernverwaltung |

## 6. Intel HD Graphics 3000

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| Primary Display Selection | 0x001D / Q2722 | Bestätigt | IGD/Auto als primäre Grafik; PEG nicht verwenden |
| Switchable Graphics Mode | 0x001D / Q00A3 | Nicht übernehmen | Keine dedizierte GPU vorhanden |
| GTT Size | 0x001D / Q00A4 | Nicht übernehmen | Interner Implementierungsparameter |
| Aperture Size | 0x001D / Q2720 | Bedingt | Grafikspeicher-Adressfenster, nicht mit VRAM gleichzusetzen |
| DVMT Pre-Allocated | 0x001D / Q271D | Bestätigt | Fest reservierter Grafikspeicher |
| DVMT Total Gfx Mem | 0x001D / Q00A5 | Bestätigt | Obergrenze dynamisch genutzten Hauptspeichers |
| Render Standby | 0x001D / Q00A6 | Bestätigt | Energiesparen der integrierten Grafik |
| IGD Thermal Control | 0x001D / Q00A7 | Bestätigt | Thermische Steuerung der integrierten Grafik |
| GT Turbo Mode Control | 0x001D / Q00A8 | Bestätigt | Grafikturbo steuern |
| IGD Boot Type / Secondary Boot Type | 0x002F / Q00AA, Q00AB | Bedingt | Startausgang auswählen; abhängig von Displayanschlüssen |
| LCD Panel Type | 0x002F / Q00AC | Bedingt | Panel-Modus; VBIOS Default empfohlen |
| Panel Scaling | 0x002F / Q00AD | Bestätigt | Bild an Panel-Auflösung anpassen |
| Portrait Mode | 0x002F / Q00AE | Nicht übernehmen | Für internes Panel ohne erkennbaren Nutzen |
| Inverter Connection / GMCH BLC Control | 0x002F / Q00AF, Q00B0 | Nicht übernehmen | Elektrische Panel-/Backlight-Anbindung nicht belegt |
| BIA | 0x002F / Q00B1 | Bedingt | Helligkeits-/Bildanpassung, abhängig von Panel-Unterstützung |
| Spread Spectrum Clock | 0x000E / Q0058; zusätzlich IGD-Form 0x002F / Q00B2 | Bedingt | Taktmodulation zur Reduzierung elektromagnetischer Störungen |
| TV/TV2 Controls | 0x002F / Q00B3, Q00B4 | Nicht übernehmen | TV-Ausgänge nicht nachgewiesen |
| IGD Active LFP / Panel Color Depth | 0x002F / Q00B5, Q00B6 | Nicht übernehmen | Interne elektrische Panel-Anbindung/Farbtiefe nicht belegt |

**Displaydaten:** LG Display LP133WH2-TLM7, 1366×768 bei etwa 60 Hz. EDID belegt nicht die elektrische Anbindung, Inverter-Schaltung oder interne LVDS-Farbtiefe.

## 7. Temperatur und Kühlung

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| Thermal Monitor | 0x0007 / Q0173 | Bestätigt | CPU-interne thermische Schutzfunktion |
| Bi-directional PROCHOT# | 0x0007 / Q0174 | Bestätigt | Externe Komponenten dürfen thermische Drosselung anfordern |
| ACPI 3.0 T-States | 0x0007 / Q0175 | Bedingt | Betriebssystemgesteuerte thermische Drosselung |
| DTS | 0x0007 / Q0176 | Bestätigt | Digitalen CPU-Temperatursensor verwenden |
| DTS Calibration | 0x0007 / Q0177 | Nicht übernehmen | Keine Notwendigkeit oder sichere Kalibriergrundlage belegt |
| Critical Trip Point | 0x0032 / Q0178 | Bestätigt | ACPI-kritische Temperaturgrenze |
| Active Trip Point Hi/Lo Fan | 0x0032 / Q0179, Q017A | Bestätigt | ACPI-Lüfter-Schwellwerte |
| Passive Trip Point | 0x0032 / Q017B | Bestätigt | Beginn passiver CPU-Drosselung |
| Passive TC1/TC2/TSP | 0x0032 / Q017C–Q017E | Bestätigt | Parameter der passiven Kühlregelung |
| Sensor-/DIMM-/ME-SMBus-Reporting und Alarme | 0x0032 / Q017F–Q0191 | Nicht übernehmen | Zusätzliche Sensoren/Reporting-Hardware nicht belegt |

ACPI-Trip-Points sind Betriebssystemvorgaben und ersetzen nicht den unabhängigen CPU-Temperaturschutz. Für den i5-2430M ist Tjunction max mit 100 °C angegeben.

## 8. Boot

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| Quick Boot | 0x0002 / Q001C | Bestätigt | Startprüfungen verkürzen |
| High Resolution Graphics | 0x0002 / Q001D | Bedingt | Grafikdarstellung während des Starts; Wirkung noch zu verifizieren |
| UEFI Boot | 0x0002 / Q0023 | Bestätigt | UEFI-Startverfahren |
| Legacy Boot | 0x0002 / Q0024 | Bestätigt | Klassisches BIOS-Startverfahren |
| Boot in Legacy Video Mode | 0x0002 / Q0025 | Bedingt | Textmodus für Legacy-Start |
| Boot Priority | 0x0002 / Q0026 | Bestätigt | UEFI- oder Legacy-Start priorisieren |
| Diagnostic Splash/Summary | 0x0002 / Q001E, Q001F | Nicht übernehmen | Nur Diagnoseanzeigen |
| Console Redirection / RPB Terminal / Baudrate | 0x0002 / Q0022, Q0027, Q0028 | Bedingt | Nur bei belegter serieller/Remote-Konsole |

## 9. Arbeitsspeicher

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| Memory Frequency | 0x0033 / Q0094 | Bestätigt | Auto/1066/1333 MHz für i5-2430M |
| Max TOLUD | 0x0033 / Q2721 | Bestätigt | Speicheradressgrenze für PCI-Geräte; Dynamic bevorzugt |
| OneN Mode Support | 0x0033 / Q0095 | Nicht übernehmen | Kein belegter praktischer Vorteil |
| Scrambler Support | 0x0033 / Q0096 | Nicht übernehmen | Interne Speicherfunktion, kein sinnvoller Anwenderregler |

## 10. ACPI, Chipsatz und Audio

| Funktion | IFR-Formular / Frage | Status | Zweck / Voraussetzung |
|---|---|---|---|
| FACP RTC S4 Flag | 0x0003 / Q0029 | Bedingt | ACPI-Kompatibilität für S4/Ruhezustand |
| APIC / IO APIC Mode | 0x0003 / Q002A | Bestätigt | Interrupt-Verwaltung; Standard aktiviert lassen |
| ALS Support | 0x0003 / Q002B | Nicht übernehmen | Umgebungslichtsensor nicht nachgewiesen |
| EMA / MEF Support | 0x0003 / Q002C, Q002D | Nicht übernehmen | Spezielle Plattformfunktionen ohne E320-Nachweis |
| Enabled PTID | 0x0003 / Q002E | Bedingt | Energie-/Temperaturinformationen bereitstellen |
| FACP PM Timer Flag | 0x0003 / Q002F | Bedingt | ACPI-Timer-Kompatibilität |
| Intel VT-d | 0x0009 / Q00A2 | Nicht übernehmen | i5-2430M unterstützt VT-d nicht |
| Azalia Audio Controller | 0x0022 / Q0161 | Bestätigt | HD-Audio-Controller steuern; Auto empfohlen |
| Azalia HDMI Codec | 0x0022 / Q0164 | Bedingt | HDMI-Audio, wenn über HDMI verwendet |
| Azalia PME/VCI | 0x0022 / Q0162, Q0163 | Nicht übernehmen | Interne Energie-/Übertragungssteuerung |
| DMI VC-/Sync-Parameter | 0x0034 | Nicht übernehmen | Interne Chipsatz-Verbindungsparameter |
| Serial IRQ | 0x0035 / Q0165–Q0167 | Nicht übernehmen | Interne Chipsatzkommunikation |
| SMBIOS Event Log | 0x001E / Q016C, Q2710–Q2712 | Nicht übernehmen | Diagnose-/Ereignisverwaltung |
| AMT-/ME-/Anti-Theft-Konfiguration | 0x001F, 0x0020 | Nicht übernehmen | Keine belegte AMT-Funktion; keine Experimente mit ME-/Unconfigure-Optionen |

## 11. Noch offene Zuordnungen und Grenzen

1. Für mehrere CPU- und PCIe-Fragen fehlen in diesem Dokument die endgültig verifizierten Question-IDs. Diese sind vor einer maschinenlesbaren Zuordnung aus dem JSON-Datensatz zu ergänzen.
2. Die BIOS-IFR-Daten beschreiben Formulare und Variablen, nicht zwingend die tatsächlich verdrahtete Hardware.
3. `current_value: null` bedeutet, dass kein Gerätewert erfasst wurde. Es darf daraus kein aktueller BIOS-Zustand abgeleitet werden.
4. Bedingungen wie `SuppressIf`, `GrayOutIf` und `DisableIf` müssen erhalten bleiben. Eine sichtbare Frage ist nicht automatisch änderbar.
5. Keine Funktion in diesem Inventar ist eine Freigabe für BIOS-/NVRAM-Schreibzugriffe oder Firmware-Modifikationen.

## 12. Quellenbasis

- BIOS 8NET37WW (1.21), IFR-Extraktion und Datensatz `results/advanced-viewer-v1.json`.
- Intel-Spezifikationen zum Core i5-2430M und HM65 für CPU-, Speicher-, SATA-, USB- und Grafikfähigkeiten.
- E320-Hardwarebeobachtungen und bisherige Board-/Displayanalyse.
- Statusbewertungen sind technische Arbeitshypothesen mit den oben genannten Grenzen, keine vollständige Validierung am laufenden Gerät.
