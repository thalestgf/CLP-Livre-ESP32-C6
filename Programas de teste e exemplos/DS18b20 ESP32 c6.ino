#include "OneWireNg_CurrentPlatform.h"
#include "drivers/DSTherm.h"
#include "utils/Placeholder.h"

#define OW_PIN 5

static Placeholder<OneWireNg_CurrentPlatform> ow;

void setup() {
  Serial.begin(115200);
  delay(1000);

  // false = não ativa o pull-up interno (você tem o R94 de 4k7 externo)
  new (&ow) OneWireNg_CurrentPlatform(OW_PIN, false);
}

void loop() {
  DSTherm drv(ow);
  Placeholder<DSTherm::Scratchpad> scrpd;

  // Inicia a conversão (um sensor só, sem endereçar)
  drv.convertTempAll(DSTherm::SKIP_ROM, false);
  delay(800);

  if (drv.readScratchpadSingle(scrpd) == OneWireNg::EC_SUCCESS) {
    long mC = scrpd->getTemp();  // temperatura em milésimos de °C
    Serial.printf("Temperatura: %.2f C\n", mC / 1000.0);
  } else {
    Serial.println("Erro na leitura do DS18B20");
  }

  delay(1000);
}
