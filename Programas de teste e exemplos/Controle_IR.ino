/*
  PROGRAMA 5 - Teste de Infravermelho (receptor e emissor)
  Placa: ESP32-C6

  ------------------------------------------------------------
  BIBLIOTECA NECESSÁRIA:
    - IRremote (by Armin Joachimsmeyer), versão 4.x
      Instale via Library Manager procurando por "IRremote".
      Essa versão tem suporte nativo a ESP32 (usa RMT internamente).
  ------------------------------------------------------------
  LIGAÇÕES:
    Entrada infravermelho (receptor) -> GPIO14
    Saída infravermelho (emissor)    -> GPIO15

  Fluxo de uso:
    1) Na página web, existem dois slots: "Ligar" e "Desligar".
    2) Clique em "Capturar" no slot desejado. O ESP32 fica
       armado aguardando o próximo sinal IR para aquele slot.
    3) Aponte o controle remoto e aperte o botão correspondente
       (ex: botão de ligar do ar-condicionado). Só esse código
       será salvo naquele slot.
    4) Repita para o outro slot (ex: botão de desligar).
    5) Use "Reenviar" em cada slot para o ESP32 emitir de volta
       o código salvo daquele slot.

  Acesse pelo navegador: http://<IP_DO_ESP32>/
*/

#include <WiFi.h>
#include <WebServer.h>

#define DECODE_NEC
#define DECODE_SONY
#define DECODE_RC5
#define DECODE_RC6
#define DECODE_SAMSUNG
#define DECODE_PANASONIC
#define DECODE_LG
#define IR_RECEIVE_PIN 14
#define IR_SEND_PIN 15

#include <IRremote.hpp>

// ---------------- CONFIG WIFI ----------------
const char* WIFI_SSID = "OsirMaxThales";
const char* WIFI_PASS = "08051993";

WebServer server(80);

// ---------------- SLOTS (0 = LIGAR, 1 = DESLIGAR) ----------------
#define SLOT_LIGAR 0
#define SLOT_DESLIGAR 1
#define NUM_SLOTS 2

struct IRSlot {
  bool hasCode = false;
  String protocolo = "--";
  String endereco = "--";
  String comando = "--";
  uint32_t raw = 0;
  IRData dados; // copia propria da estrutura, imune a sobrescrita por sinais seguintes
};

IRSlot slots[NUM_SLOTS];

int captureTarget = -1; // -1 = nenhuma captura armada, 0 = Ligar, 1 = Desligar

const char* nomeSlot(int slot) {
  return (slot == SLOT_LIGAR) ? "Ligar" : "Desligar";
}

// ---------------- WEBPAGE ----------------
const char PAGE_HEADER[] PROGMEM = R"HTML(
<!DOCTYPE html><html lang="pt-br"><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Teste Placa - Programa 5 (IR)</title>
<style>
body{font-family:Arial,Helvetica,sans-serif;background:#12181f;color:#eee;margin:0;padding:20px;}
h1{color:#ffb84d;font-size:22px;}
h3{margin-top:0;}
.card{background:#1c2530;border-radius:10px;padding:16px;margin-bottom:14px;box-shadow:0 2px 6px rgba(0,0,0,.4);}
.row{display:flex;justify-content:space-between;align-items:center;margin:6px 0;}
.val{font-weight:bold;color:#7CFC00;}
.status{font-weight:bold;color:#ffb84d;}
.grid{display:flex;gap:14px;flex-wrap:wrap;}
.grid .card{flex:1;min-width:260px;}
button{padding:10px 18px;border:none;border-radius:6px;background:#ffb84d;color:#111;cursor:pointer;font-weight:bold;margin-right:8px;margin-top:6px;}
button:disabled{background:#555;color:#aaa;cursor:not-allowed;}
</style></head><body>
<h1>ESP32-C6 &mdash; Teste Infravermelho (Rx/Tx)</h1>

<div class='grid'>

<div class='card'>
<h3>🟢 Ligar</h3>
<div class='row'>Status <span class='status' id='status0'>Parado</span></div>
<div class='row'>Protocolo <span class='val' id='proto0'>--</span></div>
<div class='row'>Endereço <span class='val' id='addr0'>--</span></div>
<div class='row'>Comando <span class='val' id='cmd0'>--</span></div>
<div class='row'>Raw <span class='val' id='raw0'>--</span></div>
<button onclick='capture(0)'>Capturar</button>
<button onclick='resend(0)'>Reenviar</button>
<p id='msg0'></p>
</div>

<div class='card'>
<h3>🔴 Desligar</h3>
<div class='row'>Status <span class='status' id='status1'>Parado</span></div>
<div class='row'>Protocolo <span class='val' id='proto1'>--</span></div>
<div class='row'>Endereço <span class='val' id='addr1'>--</span></div>
<div class='row'>Comando <span class='val' id='cmd1'>--</span></div>
<div class='row'>Raw <span class='val' id='raw1'>--</span></div>
<button onclick='capture(1)'>Capturar</button>
<button onclick='resend(1)'>Reenviar</button>
<p id='msg1'></p>
</div>

</div>

<script>
function capture(slot){
  fetch('/capture?slot=' + slot).then(r=>r.text()).then(t=>{
    document.getElementById('status' + slot).innerText = 'Aguardando sinal IR...';
  });
}
function resend(slot){
  fetch('/resend?slot=' + slot).then(r=>r.text()).then(t=>{
    document.getElementById('msg' + slot).innerText = t;
  });
}
function refresh(){
  fetch('/data').then(r=>r.json()).then(d=>{
    for (let slot = 0; slot < 2; slot++) {
      const s = d.slots[slot];
      document.getElementById('proto' + slot).innerText = s.protocol;
      document.getElementById('addr' + slot).innerText = s.address;
      document.getElementById('cmd' + slot).innerText = s.command;
      document.getElementById('raw' + slot).innerText = s.raw;
      document.getElementById('status' + slot).innerText =
        (d.armedSlot == slot) ? 'Aguardando sinal IR...' : 'Parado';
    }
  });
}
setInterval(refresh, 700);
window.onload = refresh;
</script>
</body></html>
)HTML";

void handleRoot() {
  server.send(200, "text/html", FPSTR(PAGE_HEADER));
}

void handleData() {
  String json = "{\"armedSlot\":" + String(captureTarget) + ",\"slots\":[";
  for (int i = 0; i < NUM_SLOTS; i++) {
    json += "{";
    json += "\"protocol\":\"" + slots[i].protocolo + "\",";
    json += "\"address\":\"" + slots[i].endereco + "\",";
    json += "\"command\":\"" + slots[i].comando + "\",";
    json += "\"raw\":\"0x" + String(slots[i].raw, HEX) + "\"";
    json += "}";
    if (i < NUM_SLOTS - 1) json += ",";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleCapture() {
  if (!server.hasArg("slot")) {
    server.send(400, "text/plain", "Parametro 'slot' ausente.");
    return;
  }
  int slot = server.arg("slot").toInt();
  if (slot < 0 || slot >= NUM_SLOTS) {
    server.send(400, "text/plain", "Slot invalido.");
    return;
  }
  captureTarget = slot;
  server.send(200, "text/plain", String("Aguardando sinal IR para '") + nomeSlot(slot) + "'...");
}

void handleResend() {
  if (!server.hasArg("slot")) {
    server.send(400, "text/plain", "Parametro 'slot' ausente.");
    return;
  }
  int slot = server.arg("slot").toInt();
  if (slot < 0 || slot >= NUM_SLOTS) {
    server.send(400, "text/plain", "Slot invalido.");
    return;
  }
  if (!slots[slot].hasCode) {
    server.send(200, "text/plain", String("Nenhum codigo salvo em '") + nomeSlot(slot) + "'.");
    return;
  }

  // Para o receptor antes de transmitir (evita conflito de RMT no ESP32-C6)
  IrReceiver.stop();
  IrSender.write(&slots[slot].dados);
  IrReceiver.start();

  server.send(200, "text/plain", String("Codigo '") + nomeSlot(slot) + "' reenviado!");
}

void setup() {
  Serial.begin(115200);
  delay(300);

  IrReceiver.begin(IR_RECEIVE_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin(IR_SEND_PIN);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando ao Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Conectado! IP: ");
  Serial.println(WiFi.localIP());

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/capture", handleCapture);
  server.on("/resend", handleResend);
  server.begin();
  Serial.println("Servidor web iniciado.");
}

void loop() {
  server.handleClient();

  if (IrReceiver.decode()) {
    // So salva o codigo se alguma captura tiver sido armada pelo botao na pagina
    if (captureTarget != -1) {
      int slot = captureTarget;

      slots[slot].dados = IrReceiver.decodedIRData; // copia propria
      slots[slot].protocolo = String(getProtocolString(IrReceiver.decodedIRData.protocol));
      slots[slot].endereco = "0x" + String(IrReceiver.decodedIRData.address, HEX);
      slots[slot].comando = "0x" + String(IrReceiver.decodedIRData.command, HEX);
      slots[slot].raw = IrReceiver.decodedIRData.decodedRawData;
      slots[slot].hasCode = true;

      captureTarget = -1; // desarma, so captura um codigo por clique

      Serial.print("IR capturado para '");
      Serial.print(nomeSlot(slot));
      Serial.print("' -> Protocolo: ");
      Serial.print(slots[slot].protocolo);
      Serial.print(" Endereco: ");
      Serial.print(slots[slot].endereco);
      Serial.print(" Comando: ");
      Serial.println(slots[slot].comando);
    } else {
      Serial.println("IR recebido, mas ignorado (nenhuma captura armada).");
    }

    IrReceiver.resume(); // pronto para o proximo codigo
  }
}
