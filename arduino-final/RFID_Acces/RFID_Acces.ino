// Lecteur RFID : envoie l'UID a Qt, puis attend OK ou NO
// Bibliotheques : MFRC522, Servo
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>

const byte PIN_SS = 10;
const byte PIN_RST = 9;
const byte PIN_SERVO = 3;
const byte LED_VERTE = 4;
const byte LED_ROUGE = 5;

MFRC522 rfid(PIN_SS, PIN_RST);
Servo porte;

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(3000);
  SPI.begin();
  rfid.PCD_Init();
  pinMode(LED_VERTE, OUTPUT);
  pinMode(LED_ROUGE, OUTPUT);
  porte.attach(PIN_SERVO);
  porte.write(0);
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return;

  while (Serial.available()) Serial.read();   // vide les anciennes reponses

  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();

  String reponse = Serial.readStringUntil('\n');
  reponse.trim();

  if (reponse == "OK") {
    digitalWrite(LED_VERTE, HIGH);
    porte.write(90);
    delay(3000);
    porte.write(0);
    digitalWrite(LED_VERTE, LOW);
  } else {
    digitalWrite(LED_ROUGE, HIGH);
    delay(1500);
    digitalWrite(LED_ROUGE, LOW);
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
