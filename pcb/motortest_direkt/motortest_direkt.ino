// BlindSight Motortest direkt, ein N20 Motor mit Treiber DRV8220 direkt am ESP32
// Keine Schieberegister, kein Puffer, der Encoder hängt direkt am ESP32
// Board in der Arduino IDE: ESP32 Dev Module
// Serieller Monitor: 115200 Baud und "Neue Zeile"

#include "esp_arduino_version.h"

// Pins am ESP32
const int PIN_IN1 = 25;   // an DRV8220 Pin 1 (IN1)
const int PIN_IN2 = 26;   // an DRV8220 Pin 2 (IN2)
const int PIN_A = 32;     // an Encoder C1 (A)
const int PIN_B = 33;     // an Encoder C2 (B)

// Einstellungen
const bool ENCODER_UMDREHEN = false;        // true, wenn bei v die Position kleiner wird
const int IMPULSE = 7;                      // Impulse je Motorumdrehung, laut Händler
const unsigned long MAX_LAUFZEIT = 10000;   // ms, danach hält der Motor von selbst an
const int PWM_FREQ = 20000;                 // 20 kHz, nicht zu hören
const int PWM_BITS = 8;                     // Tastgrad 0 bis 255
const int VOLL = 255;

const byte AUS = 0;
const byte VOR = 1;
const byte RUECK = 2;
const byte BREMSE = 3;

// Schritt je Wechsel von A und B, Index ist alter Zustand * 4 + neuer Zustand
const int8_t SCHRITT[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

// werden im Interrupt geändert, darum volatile
volatile long position = 0;
volatile long fehler = 0;
volatile byte zustand = 0;

byte befehl = AUS;
int tempo = 100;           // Prozent
bool zielAktiv = false;
long ziel = 0;
long startRest = 0;
unsigned long startZeit = 0;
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

// PWM an einem Pin, die Funktion heißt je nach Version der ESP32 Boardpakete anders
void pwm(int pin, int wert) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pin, wert);
#else
  ledcWrite(pin == PIN_IN1 ? 0 : 1, wert);
#endif
}

void setzeMotor(byte neu) {
  befehl = neu;
  int wert = tempo * VOLL / 100;
  if (neu == VOR) { pwm(PIN_IN1, wert); pwm(PIN_IN2, 0); }          // OUT1 bekommt 12 V
  else if (neu == RUECK) { pwm(PIN_IN1, 0); pwm(PIN_IN2, wert); }   // OUT2 bekommt 12 V
  else if (neu == BREMSE) { pwm(PIN_IN1, VOLL); pwm(PIN_IN2, VOLL); }
  else { pwm(PIN_IN1, 0); pwm(PIN_IN2, 0); }                        // läuft frei aus
  startZeit = millis();
}

// wartet, der Encoder zählt im Interrupt trotzdem weiter
void warte(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) delay(1);
}

const char* richtungText(byte b) {
  if (b == VOR) return "vorwärts";
  if (b == RUECK) return "rückwärts";
  if (b == BREMSE) return "bremst";
  return "aus";
}

void hilfe() {
  Serial.println("Befehle: v vorwärts, r rückwärts, s aus, b bremsen, t Test, 0 Position auf 0");
  Serial.println("g50 setzt das Tempo auf 50 Prozent, eine Zahl wie 2000 oder -2000 fährt so viele Schritte");
}

void fahreUm(long schritte) {
  ziel = position + schritte;
  startRest = abs(schritte);
  zielAktiv = true;
  setzeMotor(schritte > 0 ? VOR : RUECK);
  Serial.printf("Fahre %ld Schritte bis Position %ld\n", schritte, ziel);
}

void selbsttest() {
  Serial.println("Test, 1 s vorwärts und 1 s rückwärts");
  zielAktiv = false;
  long p0 = position;
  setzeMotor(VOR);
  warte(1000);
  setzeMotor(BREMSE);
  warte(300);
  long p1 = position;
  setzeMotor(RUECK);
  warte(1000);
  setzeMotor(BREMSE);
  warte(300);
  long p2 = position;
  Serial.printf("vorwärts %ld Schritte, rückwärts %ld Schritte, Fehler %ld\n", p1 - p0, p2 - p1, fehler);
  if (p1 - p0 > 0 && p2 - p1 < 0) {
    Serial.println("Encoder passt");
  } else if (p1 - p0 < 0 && p2 - p1 > 0) {
    Serial.println("Encoder falsch herum, oben ENCODER_UMDREHEN = true setzen");
  } else {
    Serial.println("Encoder zählt nicht, siehe Fehlersuche (VCC am Encoder, C1 an GPIO 32, C2 an GPIO 33)");
  }
}

void fuehreAus(String t) {
  t.trim();
  t.toLowerCase();
  if (t.length() == 0) return;
  if (t == "v") { zielAktiv = false; setzeMotor(VOR); }
  else if (t == "r") { zielAktiv = false; setzeMotor(RUECK); }
  else if (t == "s") { zielAktiv = false; setzeMotor(AUS); }
  else if (t == "b") { zielAktiv = false; setzeMotor(BREMSE); }
  else if (t == "t") selbsttest();
  else if (t == "0") { position = 0; letztePosition = 0; fehler = 0; Serial.println("Position auf 0"); }
  else if (t.startsWith("g")) {
    tempo = constrain(t.substring(1).toInt(), 0, 100);
    if (befehl == VOR || befehl == RUECK) setzeMotor(befehl);   // läuft er, gleich übernehmen
    Serial.printf("Tempo %d Prozent\n", tempo);
  }
  else if (t.toInt() != 0) fahreUm(t.toInt());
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

void pruefeZiel() {
  bool laeuft = befehl == VOR || befehl == RUECK;
  if (zielAktiv) {
    long rest = befehl == VOR ? ziel - position : position - ziel;
    if (rest <= 0) {
      setzeMotor(BREMSE);
      zielAktiv = false;
      Serial.println("Ziel erreicht");
    } else if (rest > startRest + 50) {
      // Zähler läuft in die falsche Richtung, sonst würde der Motor nie anhalten
      setzeMotor(AUS);
      zielAktiv = false;
      Serial.println("Position läuft falsch herum, oben ENCODER_UMDREHEN = true setzen");
    }
  }
  if (laeuft && millis() - startZeit > MAX_LAUFZEIT) {
    setzeMotor(BREMSE);
    zielAktiv = false;
    Serial.println("Sicherheitsstopp nach MAX_LAUFZEIT");
  }
}

// alle 250 ms eine Zeile, aber nur wenn sich etwas tut
void ausgabe() {
  if (millis() - letzteAusgabe < 250) return;
  letzteAusgabe = millis();
  long jetzt = position;
  long diff = jetzt - letztePosition;
  letztePosition = jetzt;
  if (diff == 0 && befehl != VOR && befehl != RUECK) return;
  // 4 Ausgaben je Sekunde, je Impuls 4 Schritte (A und B, steigend und fallend)
  float motorUmin = diff * 4.0 / (IMPULSE * 4) * 60.0;
  Serial.printf("Position %7ld | A %d B %d | %-9s %3d %% | Motorwelle %6.0f U/min | Fehler %ld\n",
                jetzt, zustand >> 1, zustand & 1, richtungText(befehl), tempo, motorUmin, fehler);
}

void setup() {
  // IN1 und IN2 haben im DRV8220 Pulldowns, bis hier steht der Motor
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_IN1, PWM_FREQ, PWM_BITS);
  ledcAttach(PIN_IN2, PWM_FREQ, PWM_BITS);
#else
  ledcSetup(0, PWM_FREQ, PWM_BITS);
  ledcAttachPin(PIN_IN1, 0);
  ledcSetup(1, PWM_FREQ, PWM_BITS);
  ledcAttachPin(PIN_IN2, 1);
#endif
  setzeMotor(AUS);

  // Pull-ups im ESP32, falls die Encoder Platine keine eigenen hat
  pinMode(PIN_A, INPUT_PULLUP);
  pinMode(PIN_B, INPUT_PULLUP);
  zustand = leseZustand();
  attachInterrupt(digitalPinToInterrupt(PIN_A), encoderWechsel, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_B), encoderWechsel, CHANGE);

  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("BlindSight Motortest direkt");
  Serial.printf("Encoder A %d B %d\n", digitalRead(PIN_A), digitalRead(PIN_B));
  hilfe();
}

void loop() {
  leseSerial();
  pruefeZiel();
  ausgabe();
}
