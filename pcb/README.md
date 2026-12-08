# Motormatrix Platine

Plan für den Prototyp der Lippenstift Ebene. Jeder N20 Motor (12 V, 140 U/min, Hall Encoder) sitzt unter seinem Pin und wird mit sechs Kabeln auf diese Platine gelötet.

- `index.html` interaktive Seite mit zwei Reitern. "Platine" mit Verkabelungsdiagramm, Animation, Stückliste und ZIP Download (Reihen und Spalten 1 bis 40). "Code" mit vier Tests nacheinander: 1 Encoder ohne Treiber, 2 Motor mit Treiber, 3 Mit Schieberegistern, 4 Ganze Matrix. Je Test Steckplan je Bauteil, Strom und Polung, Liste zum Abhaken und Sketch
- `encodertest/encodertest.ino` Test 1, nur der Encoder am ESP32, Motor am Labornetzteil, ohne Treiber und ohne Chips (GPIO 32 und 33, mit Messung der Untersetzung)
- `motortest_direkt/motortest_direkt.ino` Test 2, ein Motor mit DRV8220 direkt am ESP32 (GPIO 25, 26, 32, 33)
- `motortest/motortest.ino` Test 3, Arduino Sketch für einen Motor über 74HC244, 74HC595 und 74HC165 auf dem Breadboard (ESP32 Dev Module, 115200 Baud)
- `baue.js` baut die drei Sketche in `index.html` ein (`node baue.js`), mit `--einzeln datei.html` entsteht eine Einzeldatei ohne `kicad-matrix.js` daneben
- `kicad-matrix.js` erzeugt den KiCad Schaltplan, läuft im Browser und in Node
- `kicad/` fertiger Schaltplan für 14 x 14 (KiCad 7 Format, KiCad 8 und 9 lesen es ein)

Aufbau
- Je Motor ein Treiber DRV8220DRL und sechs Lötpads
- Ausgangskette aus 74HC595 setzt IN1 und IN2 aller Treiber, Eingangskette aus 74HC165 liest A und B aller Encoder
- Je Reihe ein 74HC244 als Puffer für die Takte
- ESP32 braucht 7 Signale und GND

Geprüft mit `kicad-cli sch export netlist` für 1 x 1, 2 x 3, 3 x 5, 14 x 14 und 40 x 40. Jede Verbindung von Treiber, Lötpads, Schieberegistern, Ketten und Takten stimmt mit dem Plan überein.
