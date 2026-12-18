#include <DHT.h>

#define DHTPIN 2
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(9600);
  dht.begin();
}

void loop() {
  const float temperatureC = dht.readTemperature();

  if (isnan(temperatureC)) {
    Serial.println("ERR:SENSOR");
  } else {
    Serial.print("TEMP:");
    Serial.println(temperatureC, 1);
  }

  delay(2000);
}
