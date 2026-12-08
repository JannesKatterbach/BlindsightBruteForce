// BlindSight Motortest, ein N20 Motor über 74HC244, 74HC595, DRV8220 und 74HC165
// Board in der Arduino IDE: ESP32 Dev Module
// Serieller Monitor: 115200 Baud und "Neue Zeile"

// Pins am ESP32, gleich wie auf der großen Platine
const int PIN_SCK_O = 18;   // über 244 Pin 2 -> Pin 18 an 595 Pin 11 (Schiebetakt)
const int PIN_MOSI = 23;    // direkt an 595 Pin 14 (Daten)
const int PIN_LATCH = 22;   // über 244 Pin 4 -> Pin 16 an 595 Pin 12 (Übernehmen)
const int PIN_OE_N = 21;    // über 244 Pin 6 -> Pin 14 an 595 Pin 13, 10k Pull-up nach 3,3 V
const int PIN_SCK_I = 14;   // über 244 Pin 8 -> Pin 12 an 165 Pin 2 (Lesetakt)
const int PIN_LOAD_N = 26;  // über 244 Pin 11 -> Pin 9 an 165 Pin 1 (Schnappschuss)
const int PIN_MISO = 27;    // direkt von 165 Pin 9 (Daten zurück)

// Einstellungen
const bool ENCODER_UMDREHEN = false;        // true, wenn bei v die Position kleiner wird
const int IMPULSE = 7;                      // Impulse je Motorumdrehung, laut Händler
const unsigned long MAX_LAUFZEIT = 10000;   // ms, danach hält der Motor von selbst an

// Bits im 74HC595, QA (Bit 0) geht an IN1, QB (Bit 1) an IN2
const byte AUS = 0b00;     // läuft frei aus
const byte VOR = 0b01;     // IN1 an, OUT1 bekommt 12 V
const byte RUECK = 0b10;   // IN2 an, OUT2 bekommt 12 V
const byte BREMSE = 0b11;  // beide an, Motor bremst

// Schritt je Wechsel von A und B, Index ist alter Zustand * 4 + neuer Zustand
const int8_t SCHRITT[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

byte befehl = AUS;
long position = 0;         // gezählte Encoderschritte
long fehler = 0;           // übersprungene Schritte, sollte 0 bleiben
byte zustand = 0;          // letzter Zustand von A und B
bool zielAktiv = false;
long ziel = 0;
long startRest = 0;
unsigned long startZeit = 0;
unsigned long letzteAusgabe = 0;
long letztePosition = 0;
String eingabe = "";

// Schiebt ein Byte in den 74HC595, höchstes Bit zuerst, danach alle Bits gleichzeitig an die Ausgänge
void sende595(byte wert) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_MOSI, bitRead(wert, i));
    digitalWrite(PIN_SCK_O, HIGH);
    delayMicroseconds(1);
    digitalWrite(PIN_SCK_O, LOW);
  }
  digitalWrite(PIN_LATCH, HIGH);
  delayMicroseconds(1);
  digitalWrite(PIN_LATCH, LOW);
}

// Liest die acht Eingänge des 74HC165, Eingang A landet in Bit 0
byte lese165() {
  digitalWrite(PIN_LOAD_N, LOW);    // Schnappschuss von A bis H
  delayMicroseconds(1);
  digitalWrite(PIN_LOAD_N, HIGH);
  byte wert = 0;
  for (int i = 7; i >= 0; i--) {
    // erst lesen, dann takten, sonst geht Eingang H verloren (darum kein shiftIn)
    bitWrite(wert, i, digitalRead(PIN_MISO));
    digitalWrite(PIN_SCK_I, HIGH);
    delayMicroseconds(1);
    digitalWrite(PIN_SCK_I, LOW);
  }
  return wert;
}

byte zustandAus(byte ein) {
  byte a = bitRead(ein, 0);
  byte b = bitRead(ein, 1);
  if (ENCODER_UMDREHEN) return b * 2 + a;
  return a * 2 + b;
}

// Encoder lesen und Position mitzählen, so oft wie möglich aufrufen
void zaehle() {
  byte neu = zustandAus(lese165());
  if (neu == zustand) return;
  int8_t s = SCHRITT[zustand * 4 + neu];
  if (s == 0) fehler++;            // A und B zugleich gewechselt, zu langsam gelesen
  position += s;
  zustand = neu;
}

// wartet, zählt dabei aber weiter
void warte(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) zaehle();
}

void setzeMotor(byte neu) {
  befehl = neu;
  sende595(befehl);
  startZeit = millis();
}

const char* richtungText(byte b) {
  if (b == VOR) return "vorwärts";
  if (b == RUECK) return "rückwärts";
  if (b == BREMSE) return "bremst";
  return "aus";
}

void druckeBinaer(byte b) {
  for (int i = 7; i >= 0; i--) Serial.print(bitRead(b, i));
  Serial.println();
}

void hilfe() {
  Serial.println("Befehle: v vorwärts, r rückwärts, s aus, b bremsen, t Test, 0 Position auf 0");
  Serial.println("Zahl wie 2000 oder -2000 fährt so viele Schritte und bremst dann");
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
    Serial.println("Encoder zählt nicht, siehe Fehlersuche (VCC am Encoder, A an 165 Pin 11, B an Pin 12)");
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
  long diff = position - letztePosition;
  letztePosition = position;
  if (diff == 0 && befehl != VOR && befehl != RUECK) return;
  // 4 Ausgaben je Sekunde, je Impuls 4 Schritte (A und B, steigend und fallend)
  float motorUmin = diff * 4.0 / (IMPULSE * 4) * 60.0;
  Serial.printf("Position %7ld | A %d B %d | %-9s | Motorwelle %6.0f U/min | Fehler %ld\n",
                position, zustand >> 1, zustand & 1, richtungText(befehl), motorUmin, fehler);
}

void setup() {
  pinMode(PIN_MOSI, OUTPUT);
  pinMode(PIN_SCK_O, OUTPUT);
  pinMode(PIN_LATCH, OUTPUT);
  pinMode(PIN_SCK_I, OUTPUT);
  pinMode(PIN_LOAD_N, OUTPUT);
  pinMode(PIN_MISO, INPUT);
  digitalWrite(PIN_SCK_O, LOW);
  digitalWrite(PIN_LATCH, LOW);
  digitalWrite(PIN_SCK_I, LOW);
  digitalWrite(PIN_LOAD_N, HIGH);

  Serial.begin(115200);
  delay(300);

  // OE_N ist noch Eingang, der 10k Pull-up hält die Ausgänge des 595 aus
  sende595(AUS);
  pinMode(PIN_OE_N, OUTPUT);
  digitalWrite(PIN_OE_N, LOW);     // ab jetzt hört der Treiber auf den 595

  byte ein = lese165();
  zustand = zustandAus(ein);
  Serial.println();
  Serial.println("BlindSight Motortest");
  Serial.print("74HC165 liest HGFEDCBA = ");
  druckeBinaer(ein);
  if ((ein & 0b11111100) != 0) {
    Serial.println("Achtung, C bis H sollten 0 sein. Freie Eingänge an GND? MISO an 165 Pin 9?");
  }
  hilfe();
}

void loop() {
  zaehle();
  leseSerial();
  pruefeZiel();
  ausgabe();
}
