# Prusa-Kiosk – TODO: Kammertemperatur und Job-Temperaturdaten

Arbeitsnotiz zur Abstimmung zwischen dem Firmware-Fork `Prusa-Firmware-Buddy-READY` (Branch `ready-api`) und dem Prusa-Kiosk. Diese Datei hält Rechercheergebnisse und offene Prüfungen fest. Sie dokumentiert **keine bereits implementierte oder am Drucker getestete Funktion**.

## 1. Kammertemperatur über die Firmware-API bereitstellen

### Rechercheergebnisse (29.12.2026)

- Der CORE One besitzt einen Kammertemperatursensor; die Firmware liest dessen Messwert bereits aus.
- In `src/feature/xbuddy_extension/xbuddy_extension.cpp` wird `puppies::xbuddy_extension.get_chamber_temp()` verwendet.
- Die Kammer-Komponente in `src/feature/chamber/chamber.cpp` hält den Messwert in `thermistor_temperature_`.
- `Chamber::current_temperature()` liefert einen gegebenenfalls anhand der Betttemperatur korrigierten Wert.
- Die Druckeroberfläche verwendet die Kammertemperatur ebenfalls, unter anderem in `src/gui/footer/footer_item_chamber_temp.cpp`.
- Die bestehende lokale Antwort `GET /api/v1/status` in `lib/WUI/nhttp/status_renderer.cpp` enthält derzeit Düsen- und Betttemperatur (Ist/Soll), aber keine Kammertemperatur.

### Noch zu prüfen / umzusetzen

- Die konkrete öffentliche Schnittstelle der Kammer-Komponente und die zulässige Zugriffsmöglichkeit aus dem Status-Renderer prüfen.
- Fachlich festlegen, welcher Wert ausgegeben werden soll: roher Sensorwert oder der von der Firmware korrigierte Anzeigewert aus `current_temperature()`.
- Geeigneten Feldnamen und Datentyp für die Statusantwort festlegen; bestehende API-Felder rückwärtskompatibel lassen.
- Firmware bauen und auf dem CORE One testen; anschließend die tatsächliche JSON-Antwort und das Verhalten bei nicht verfügbarem Sensor prüfen.
- Erst nach erfolgreichem Firmware-Test die Einbindung in die Prusa-Kiosk-Statusabfrage planen.

## 2. Kammertemperaturvorgaben aus dem Druckjob (Kontext für die Druckhistorie)

Dieser Teil betrifft primär das Auslesen der vom Slicer erzeugten Jobdatei bzw. die serverseitige Jobaufnahme – nicht die Firmware-API. Er wird hier als zusammenhängender Recherchekontext festgehalten.

### Rechercheergebnisse (29.12.2026)

- PrusaSlicer verwendet die Konfigurationswerte `chamber_minimal_temperature` und `chamber_temperature`.
- Das CORE-One-Druckerprofil gibt diese Werte abhängig von Bedingungen im Start-G-Code aus:
  - `M191 S<Temperatur>`: auf die Mindest-Kammertemperatur warten.
  - `M141 S<Temperatur>`: nominale Kammertemperatur setzen.
- Mindesttemperatur und nominaler Sollwert haben unterschiedliche Bedeutungen: `M191` definiert eine Warte-/Startschwelle; `M141` setzt den Sollwert.
- Das CORE-One-Profil verwendet `binary_gcode: 1`. Bei `.bgcode` sind die Befehle nicht als gewöhnlicher Klartext lesbar und müssen vor der Auswertung dekodiert werden.
- Die tatsächlich enthaltenen Befehle können je nach Filament, Profilvariante und bedingtem Start-G-Code abweichen. Im CORE-One-MMU3-Profil ist beispielsweise für PLA ein abweichender Befehl `M141 S20` vorgesehen.
- Für die tatsächlichen Jobwerte ist daher die erzeugte Jobdatei maßgeblich, nicht allein ein allgemeines Slicer-Profil.

### Noch zu prüfen

- Einen geeigneten Weg zur Extraktion aus hochgeladenen Jobdateien bestimmen, einschließlich Dekodierung von `.bgcode`.
- Prüfen, ob die relevanten G-Code-Befehle zuverlässig und eindeutig ausgelesen werden können.
- Entscheiden, wann die Werte in die Druckhistorie übernommen werden und wie fehlende bzw. mehrfach gesetzte Befehle behandelt werden.
- Erst danach mögliche zusätzliche Datenbankfelder festlegen. Bis dahin keine Änderung am bestehenden Datenmodell.

## 3. Abgrenzung

- Die Bereitstellung der gemessenen Kammertemperatur in der Firmware-Status-API ist ein Firmware-Thema.
- Das Auslesen der Mindest- und Solltemperatur aus der Jobdatei ist ein Thema der Jobaufnahme/Prusa-Kiosk-Serverlogik.
- Die Messung des tatsächlichen Temperaturverlaufs während des Drucks und die im Job hinterlegten Vorgaben sind unterschiedliche Datenquellen und dürfen nicht verwechselt werden.

## Quellen

- Firmware-Fork: `sbernd78/Prusa-Firmware-Buddy-READY`, Branch `ready-api`.
- PrusaSlicer CORE-One-Profil: https://github.com/prusa3d/PrusaSlicer/blob/master/resources/presets/prusa-research-fff/PrusaResearch/preset-printer-coreone.yaml
- PrusaSlicer G-Code-Erzeugung: https://github.com/prusa3d/PrusaSlicer/blob/master/src/libslic3r/src/libslic3r/GCode.cpp
- PrusaSlicer G-Code-Writer: https://github.com/prusa3d/PrusaSlicer/blob/master/src/libslic3r/src/libslic3r/GCode/GCodeWriter.cpp
- PrusaSlicer-Konfigurationsdefinitionen: https://github.com/prusa3d/PrusaSlicer/blob/master/src/slic3r-domain/src/Slic3r/Domain/ConfigDefsFDM.cpp
