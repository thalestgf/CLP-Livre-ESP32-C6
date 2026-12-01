/*
  PROGRAMA 3 - Potenciômetro (ADS1115, canal 2) controla a saída analógica (MCP4725)
  Placa: ESP32-C6 (CLP Livre)

  ------------------------------------------------------------
  BIBLIOTECAS NECESSÁRIAS:
    - Adafruit MCP4725     [by Adafruit]
    - Adafruit ADS1X15     [by Adafruit]
  ------------------------------------------------------------
  LIGAÇÕES:
    SDA -> GPIO7
    SCL -> GPIO6
    MCP4725 -> endereço 0x60 (saída analógica)
    ADS1115 -> endereço 0x49 (entradas analógicas)
    Potenciômetro -> canal 2 (A2) do ADS1115

  Abra o Monitor Serial em 115200 para acompanhar os valores.
*/

#include <Wire.h>
#include <Adafruit_MCP4725.h>
#include <Adafruit_ADS1X15.h>

// ---------------- PINOS / ENDEREÇOS ----------------
#define PIN_SDA 7
#define PIN_SCL 6

#define MCP4725_ADDR 0x60
#define ADS1115_ADDR 0x49

// ---------------- CONFIGURAÇÕES ----------------
#define ADS_CANAL_POT 2      // canal do ADS1115 onde está o potenciômetro (0 a 3)
#define POT_VMAX      3.3f   // tensão no ADS1115 com o potenciômetro no máximo (ajuste se houver divisor)
#define DAC_VMAX      10.0f  // tensão de saída com o DAC em 4095 (estágio 0-10V da placa)

#define N_AMOSTRAS    8      // média de leituras para reduzir ruído
#define ZONA_MORTA    3      // só atualiza o DAC se variar mais que isso (evita oscilação)

Adafruit_MCP4725 dac;
Adafruit_ADS1115 ads;

int ultimoDac = -1;
unsigned long ultimoPrint = 0;

void setup() {
  Serial.begin(115200);
  delay(300);

  Wire.begin(PIN_SDA, PIN_SCL);

  if (!dac.begin(MCP4725_ADDR)) {
    Serial.println("ERRO: MCP4725 nao encontrado no endereco 0x60!");
  }
  dac.setVoltage(0, false);

  if (!ads.begin(ADS1115_ADDR, &Wire)) {
    Serial.println("ERRO: ADS1115 nao encontrado no endereco 0x49!");
  }
  ads.setGain(GAIN_ONE);                      // faixa de +-4.096V (bom para sinais até 3.3V)
  ads.setDataRate(RATE_ADS1115_860SPS);       // leitura rápida

  Serial.println("Pronto! Gire o potenciometro para controlar a saida analogica.");
}

void loop() {
  // Média de várias leituras do potenciômetro
  float soma = 0;
  for (int i = 0; i < N_AMOSTRAS; i++) {
    int16_t raw = ads.readADC_SingleEnded(ADS_CANAL_POT);
    soma += ads.computeVolts(raw);
  }
  float tensaoPot = soma / N_AMOSTRAS;

  // Converte 0..POT_VMAX  ->  0..4095
  int novoDac = (int)(tensaoPot / POT_VMAX * 4095.0f + 0.5f);
  novoDac = constrain(novoDac, 0, 4095);

  // Atualiza o DAC só se mudou o suficiente (ou se chegou nos extremos)
  bool extremo = (novoDac == 0 || novoDac == 4095) && novoDac != ultimoDac;
  if (extremo || abs(novoDac - ultimoDac) >= ZONA_MORTA) {
    dac.setVoltage(novoDac, false);
    ultimoDac = novoDac;
  }

  // Mostra os valores 4x por segundo
  if (millis() - ultimoPrint >= 250) {
    ultimoPrint = millis();
    float tensaoSaida = ultimoDac * (DAC_VMAX / 4095.0f);
    Serial.printf("Pot: %.3f V | DAC: %d | Saida estimada: %.2f V\n",
                  tensaoPot, ultimoDac, tensaoSaida);
  }
}
