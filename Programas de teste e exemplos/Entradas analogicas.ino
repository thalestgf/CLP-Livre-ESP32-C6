/*
  PROGRAMA 2 - Teste MCP4725 (saída analógica/DAC) e INA3221 (tensão/corrente)
  Placa: ESP32-C6

  ------------------------------------------------------------
  BIBLIOTECAS NECESSÁRIAS:
    - Adafruit MCP4725   [by Adafruit]
  (o driver do INA3221 foi implementado direto via Wire neste sketch,
   não precisa de biblioteca externa)
  ------------------------------------------------------------
  LIGAÇÕES:
    SDA -> GPIO7
    SCL -> GPIO6
    MCP4725 -> endereço 0x60 (saída analógica)
    INA3221  -> endereço 0x40 (3 canais de tensão/corrente)

  IMPORTANTE: ajuste SHUNT_OHMS conforme o resistor shunt usado
  em cada canal do seu INA3221 (padrão comum: 0.1 ohm).

  Este programa não usa Wi-Fi nem servidor web: os valores são
  impressos direto na Serial a cada 500ms.
*/

#include <Wire.h>
#include <Adafruit_MCP4725.h>

// ---------------- PINOS ----------------
#define PIN_SDA 7
#define PIN_SCL 6

#define MCP4725_ADDR 0x60
#define INA3221_ADDR 0x40

#define SHUNT_OHMS 0.01f   // <-- ajuste conforme o shunt real do seu circuito

Adafruit_MCP4725 dac;

int dacValue = 0; // 0-4095

// ---------------- controle do print periódico via Serial ----------------
unsigned long lastSerialPrint = 0;
const unsigned long SERIAL_INTERVAL_MS = 500;

// ---------------- Driver simples do INA3221 (registrador a registrador) ----------------
void ina3221WriteReg(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(INA3221_ADDR);
  Wire.write(reg);
  Wire.write((value >> 8) & 0xFF);
  Wire.write(value & 0xFF);
  Wire.endTransmission();
}

uint16_t ina3221ReadReg(uint8_t reg) {
  Wire.beginTransmission(INA3221_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom((int)INA3221_ADDR, 2);
  uint16_t val = 0;
  if (Wire.available() == 2) {
    val = (Wire.read() << 8) | Wire.read();
  }
  return val;
}

void ina3221Init() {
  // Config register (0x00): reset=0, avg=1, VBUS/VSH conv time padrão, modo contínuo, 3 canais habilitados
  // 0x7127 = todos os canais habilitados, modo shunt+bus contínuo
  ina3221WriteReg(0x00, 0x7127);
}

// Retorna tensão de barramento em Volts para o canal (1,2,3)
float ina3221BusVoltage(uint8_t channel) {
  uint8_t reg = 0x02 + (channel - 1) * 2; // 0x02, 0x04, 0x06
  int16_t raw = (int16_t)ina3221ReadReg(reg);
  raw >>= 3; // 13 bits úteis
  return raw * 0.008f; // LSB = 8mV
}

// Retorna corrente em Amperes para o canal (1,2,3), baseado no shunt
float ina3221Current(uint8_t channel) {
  uint8_t reg = 0x01 + (channel - 1) * 2; // 0x01, 0x03, 0x05
  int16_t raw = (int16_t)ina3221ReadReg(reg);
  raw >>= 3; // 13 bits úteis
  float shuntVoltage = raw * 0.00004f; // LSB = 40uV
  return shuntVoltage / SHUNT_OHMS;
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Wire.begin(PIN_SDA, PIN_SCL);

  if (!dac.begin(MCP4725_ADDR)) {
    Serial.println("ERRO: MCP4725 nao encontrado no endereco 0x60!");
  }
  dac.setVoltage(dacValue, false);

  ina3221Init();

  Serial.println("Iniciando leitura do INA3221...");
}

void loop() {
  unsigned long now = millis();
  if (now - lastSerialPrint >= SERIAL_INTERVAL_MS) {
    lastSerialPrint = now;

    float ch1v = ina3221BusVoltage(1);
    float ch2a = ina3221Current(2) * 1.0f; // em mA

    Serial.print("Tensao Canal 1: ");
    Serial.print(ch1v, 3);
    Serial.print(" V\t");

    Serial.print("Corrente Canal 2: ");
    Serial.print(ch2a, 3);
    Serial.println(" mA");
  }
}
