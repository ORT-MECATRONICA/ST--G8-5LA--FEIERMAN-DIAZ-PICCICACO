
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>

Adafruit_BMP280 bmp;

void setup() {
  Serial.begin(115200);
  Wire.begin();

  Serial.println("Iniciando BMP280...");

  if (!bmp.begin(0x76)) {
    Serial.println("Error: no se encontro el BMP280");
    while (1);
  }

  Serial.println("BMP280 detectado correctamente!");
}

void loop() {
  Serial.print("Temperatura: ");
  Serial.print(bmp.readTemperature());
  Serial.println(" *C");

  Serial.print("Presion: ");
  Serial.print(bmp.readPressure());
  Serial.println(" Pa");

  delay(500);
}
