// PLAN B : RFID + capteur de temperature DHT11 sur la MEME carte Arduino.
// Bibliotheques : MFRC522, Servo, DHT sensor library (Adafruit)
//
// Arduino -> Qt :  "COMBO:RFID_TEMP"  au demarrage (permet a Qt d'identifier la carte)
//                  "TEMP:23.5"        toutes les 2 s   (ou "ERR:SENSOR")
//                  "A1B2C3D4"         UID d'un badge
// Qt -> Arduino :  "OK" ou "NO"       reponse apres un UID
//
// Branchements : RC522 SDA=10 SCK=13 MOSI=11 MISO=12 RST=9 (3.3V !)
//                DHT11 data=2 | servo=3 | LED verte=4 | LED rouge=5
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>
#include <DHT.h>

#define SS_PIN     10
#define RST_PIN    9
#define SERVO_PIN  3
#define LED_VERTE  4
#define LED_ROUGE  5
#define DHTPIN     2
#define DHTTYPE    DHT11

// false = servo normal (angles), true = servo 360 (rotation continue)
const bool SERVO_360 = true;
// Servo 360 : vitesses (90 = stop) et duree pour faire 90 degres (ms), a regler par essais
const int VITESSE_OUVERTURE = 108;
const int VITESSE_FERMETURE = 72;
const int DUREE_90_DEGRES   = 650;
// Servo normal : angle d'ouverture
const int ANGLE_OUVERT = 90;
const unsigned long TEMPS_OUVERT = 3000;
const unsigned long TIMEOUT_REPONSE = 3000;
const unsigned long PERIODE_TEMP = 2000;

MFRC522 rfid(SS_PIN, RST_PIN);
Servo porte;
DHT dht(DHTPIN, DHTTYPE);
unsigned long derniereTemp = 0;

String lireUID() {
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  return uid;
}

String attendreReponse() {
  String rep = "";
  unsigned long debut = millis();
  while (millis() - debut < TIMEOUT_REPONSE) {
    while (Serial.available()) {
      char c = Serial.read();
      if (c == '\n') {
        rep.trim();
        return rep;
      }
      if (c != '\r') rep += c;
    }
  }
  return "";
}

void activerServo() {
  porte.attach(SERVO_PIN);

  if (SERVO_360) {
    porte.write(VITESSE_OUVERTURE);
    delay(DUREE_90_DEGRES);
    porte.write(90);                // stop
    delay(TEMPS_OUVERT);
    porte.write(VITESSE_FERMETURE);
    delay(DUREE_90_DEGRES);
    porte.write(90);                // stop
    delay(500);
  } else {
    porte.write(0);
    delay(500);
    porte.write(ANGLE_OUVERT);
    delay(TEMPS_OUVERT);
    porte.write(0);
    delay(500);
  }

  porte.detach();
  digitalWrite(SERVO_PIN, LOW);
}

void accesAutorise() {
  digitalWrite(LED_VERTE, HIGH);
  activerServo();
  digitalWrite(LED_VERTE, LOW);
}

void accesRefuse() {
  digitalWrite(LED_ROUGE, HIGH);
  delay(1000);
  digitalWrite(LED_ROUGE, LOW);
}

// Envoie la temperature a Qt, sans bloquer la lecture des badges
void envoyerTemperature() {
  if (millis() - derniereTemp < PERIODE_TEMP) return;
  derniereTemp = millis();

  const float t = dht.readTemperature();
  if (isnan(t)) {
    Serial.println("ERR:SENSOR");
  } else {
    Serial.print("TEMP:");
    Serial.println(t, 1);
  }
}

void setup() {
  pinMode(SERVO_PIN, OUTPUT);
  digitalWrite(SERVO_PIN, LOW);
  pinMode(LED_VERTE, OUTPUT);
  pinMode(LED_ROUGE, OUTPUT);

  Serial.begin(9600);
  SPI.begin();
  SPI.setClockDivider(SPI_CLOCK_DIV16);   // indispensable avec des fils Dupont non soudes
  rfid.PCD_Init();
  dht.begin();

  digitalWrite(LED_VERTE, HIGH);
  digitalWrite(LED_ROUGE, HIGH);
  delay(500);
  digitalWrite(LED_VERTE, LOW);
  digitalWrite(LED_ROUGE, LOW);

  Serial.println("COMBO:RFID_TEMP");
}

void loop() {
  envoyerTemperature();

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return;

  String uid = lireUID();
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  while (Serial.available()) Serial.read();
  Serial.println(uid);

  String reponse = attendreReponse();

  if (reponse == "OK") {
    accesAutorise();
  } else {
    accesRefuse();
  }
}
