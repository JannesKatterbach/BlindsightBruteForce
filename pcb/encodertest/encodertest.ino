// BlindSight Encodertest, nur der Encoder eines N20 Motors am ESP32
// Kein Treiber, keine Chips. Der Motor hängt am Labornetzteil, das hat nichts mit dem ESP32 zu tun
// Board in der Arduino IDE: ESP32 Dev Module
// Serieller Monitor: 115200 Baud und "Neue Zeile"

// Pins am ESP32
const int PIN_A = 32;     // an Encoder C1 (A)
const int PIN_B = 33;     // an Encoder C2 (B)

// Einstellungen
const bool ENCODER_UMDREHEN = false;   // true, wenn vorwärts die Position kleiner wird
const int IMPULSE = 7;                 // Impulse je Motorumdrehung, laut Händler
const int UNTERSETZUNG = 100;          // geschätzt, mit m messen

// Schritt je Wechsel von A und B, Index ist alter Zustand * 4 + neuer Zustand
const int8_t SCHRITT[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

// werden im Interrupt geändert, darum volatile
volatile long position = 0;
volatile long fehler = 0;
volatile byte zustand = 0;

bool messAktiv = false;
long messPosition = 0;
unsigned long messZeit = 0;
unsigned long letzteAusgabe = 0;
long letztePosition = 0;
String eingabe = "";

byte leseZustand() {
  byte a = digitalRead(PIN_A);
  byte b = digitalRead(PIN_B);
  if (ENCODER_UMDREHEN) return b * 2 + a;
  return a * 2 + b;
}

// läuft bei jedem Wechsel von A oder B von selbst
void IRAM_ATTR encoderWechsel() {
  byte neu = leseZustand();
  if (neu == zustand) return;
  int8_t s = SCHRITT[zustand * 4 + neu];
  if (s == 0) fehler++;            // A und B zugleich gewechselt, ein Schritt fehlt
  position += s;
  zustand = neu;
}

void hilfe() {
  Serial.println("Befehle: 0 Position auf 0, m Messung starten, m10 Messung beenden (10 Umdrehungen am Abtrieb), h Hilfe");
}

void startMessung() {
  messAktiv = true;
  messPosition = position;
  messZeit = millis();
  Serial.println("Messung läuft. Zähle die Umdrehungen der Abtriebswelle (Markierung), dann m10 mit deiner Zahl");
}

void endeMessung(int umdrehungen) {
  if (!messAktiv) { Serial.println("Erst m eingeben, dann drehen lassen"); return; }
  if (umdrehungen <= 0) { Serial.println("Zahl fehlt, zum Beispiel m10"); return; }
  messAktiv = false;
  long schritte = position - messPosition;
  unsigned long ms = millis() - messZeit;
  float jeUmdrehung = abs(schritte) / (float)umdrehungen;
  float untersetzung = jeUmdrehung / (IMPULSE * 4);
  float umin = umdrehungen * 60000.0 / ms;
  Serial.printf("Messung: %ld Schritte in %.1f s, %.0f Schritte je Umdrehung am Abtrieb\n", schritte, ms / 1000.0, jeUmdrehung);
  Serial.printf("Untersetzung gemessen 1 zu %.1f, Abtrieb %.1f U/min. Trage UNTERSETZUNG = %.0f ein\n", untersetzung, umin, untersetzung);
}

void fuehreAus(String t) {
  t.trim();
  t.toLowerCase();
  if (t.length() == 0) return;
  if (t == "0") { position = 0; letztePosition = 0; fehler = 0; Serial.println("Position und Fehler auf 0"); }
  else if (t == "m") startMessung();
  else if (t.startsWith("m")) endeMessung(t.substring(1).toInt());
  else hilfe();
}

void leseSerial() {
  while (Serial.available()) {
    char z = Serial.read();
    if (z == '\n' || z == '\r') {
      fuehreAus(eingabe);
      eingabe = "";
    } else {
      eingabe += z;
    }
  }
}

// alle 250 ms eine Zeile, aber nur wenn sich die Position geändert hat
void ausgabe() {
  if (millis() - letzteAusgabe < 250) return;
  letzteAusgabe = millis();
  long jetzt = position;
  long diff = jetzt - letztePosition;
  letztePosition = jetzt;
  if (diff == 0) return;
  // 4 Ausgaben je Sekunde, je Impuls 4 Schritte (A und B, steigend und fallend)
  float motorUmin = abs(diff) * 4.0 / (IMPULSE * 4) * 60.0;
  float abtriebUmin = motorUmin / UNTERSETZUNG;
  Serial.printf("Position %7ld | A %d B %d | %-9s | Motorwelle %6.0f U/min | Abtrieb %6.1f U/min | Fehler %ld\n",
                jetzt, zustand >> 1, zustand & 1, diff > 0 ? "vorwärts" : "rückwärts", motorUmin, abtriebUmin, fehler);
}

void setup() {
  // Pull-ups im ESP32, falls die Encoder Platine keine eigenen hat
  pinMode(PIN_A, INPUT_PULLUP);
  pinMode(PIN_B, INPUT_PULLUP);
  zustand = leseZustand();
  attachInterrupt(digitalPinToInterrupt(PIN_A), encoderWechsel, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_B), encoderWechsel, CHANGE);

  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("BlindSight Encodertest");
  Serial.printf("Encoder A %d B %d\n", digitalRead(PIN_A), digitalRead(PIN_B));
  hilfe();
}

void loop() {
  leseSerial();
  ausgabe();
}
