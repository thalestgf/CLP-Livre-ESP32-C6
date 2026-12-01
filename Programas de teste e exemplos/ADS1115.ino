// CLP Livre ESP32-C6 - ADS1115: mostra a tensão de cada entrada
// Biblioteca: Adafruit ADS1X15

#include <Wire.h>
#include <Adafruit_ADS1X15.h>

#define PIN_SDA 7
#define PIN_SCL 6

Adafruit_ADS1115 ads;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!ads.begin(0x49)) {
    Serial.println("ERRO: ADS1115 nao encontrado no endereco 0x49!");
    while (true) delay(1000);
  }
  ads.setGain(GAIN_ONE);  // ±4,096 V
}

void loop() {
  float tecladoV = ads.computeVolts(ads.readADC_SingleEnded(1));
  float potV     = ads.computeVolts(ads.readADC_SingleEnded(2));
  float ntcV     = ads.computeVolts(ads.readADC_SingleEnded(3));

  Serial.printf("Teclado: %.3f V  |  Pot: %.3f V  |  NTC: %.3f V\n",
                tecladoV, potV, ntcV);

  delay(500);
}
