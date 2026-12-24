/*
 =====================================================================
  06 - ESTAÇÃO METEOROLÓGICA IoT COM GRÁFICO HISTÓRICO E PREVISÃO
       VIA API (Open-Meteo)                                 (Avançado)
 =====================================================================

  COMPONENTES
    1x ESP32 DevKit
    1x sensor DHT11 (módulo de 3 pinos ou sensor solto de 4 pinos)
    1x módulo sensor de luz (LDR) com saída analógica AO
    1x display OLED 0,96" I2C (SSD1306, 128x64)
    2x botões (push button) para trocar de tela
    1x protoboard + jumpers

  RESISTORES
    0x 220 Ω  -> não usado
    0x 1 kΩ   -> não usado
    1x 10 kΩ  -> SÓ se o seu DHT11 for o sensor solto de 4 pinos: ligue
                 entre DATA e 3V3 (pull-up). No módulo de 3 pinos esse
                 resistor já vem soldado na placa: não coloque outro.
    Os botões usam o pull-up interno do ESP32 (sem resistor externo).

  MAPA DE PINOS
    DHT11 DATA = GPIO4 | LDR AO = GPIO34 (ADC1, funciona com Wi-Fi ligado)
    Botão A (próxima tela) = GPIO14 | Botão B (tela anterior) = GPIO27
    OLED SDA = GPIO21 | OLED SCL = GPIO22

  PASSO A PASSO DE MONTAGEM  (faça tudo com o USB desconectado)
    1) Encaixe o ESP32 na protoboard. Ligue GND ao trilho azul (-) e 3V3
       ao trilho vermelho (+).
    2) OLED: GND -> trilho (-) | VCC -> trilho (+) | SDA -> GPIO21 |
       SCL -> GPIO22.
    3) DHT11 módulo (3 pinos): "-" -> trilho (-) | pino do meio -> trilho
       (+) 3V3 | "S" -> GPIO4.
       DHT11 solto (4 pinos, olhando de frente com a grade para você):
       pino 1 -> 3V3 | pino 2 (DATA) -> GPIO4 | pino 3 sem ligação |
       pino 4 -> GND | e um resistor de 10 kΩ entre o pino 1 e o pino 2.
    4) Módulo LDR: VCC -> trilho (+) 3V3 | GND -> trilho (-) | AO -> GPIO34.
    5) Botão A: um terminal -> GPIO14, terminal oposto (na diagonal) ->
       trilho (-).
    6) Botão B: um terminal -> GPIO27, terminal oposto (na diagonal) ->
       trilho (-).
    7) Arduino IDE: placa "ESP32 Dev Module". Em Gerenciar Bibliotecas
       instale: "Adafruit SSD1306", "Adafruit GFX Library",
       "DHT sensor library" (Adafruit, ela pede também "Adafruit Unified
       Sensor") e "ArduinoJson" (Benoit Blanchon, versão 7.x).
    8) Preencha WIFI_SSID e WIFI_SENHA abaixo e confira LATITUDE,
       LONGITUDE e NOME_CIDADE (a previsão é dessa localização).
    9) Faça o upload. Esperado: o OLED conecta ao Wi-Fi e mostra 5 telas:
         1/5 AGORA (temperatura, umidade e luz do quarto)
         2/5 gráfico histórico de temperatura
         3/5 gráfico histórico de umidade
         4/5 gráfico histórico de luminosidade
         5/5 previsão do tempo da cidade (Open-Meteo)
       Botão A avança, botão B volta.

  DICAS
    - O histórico guarda 24 pontos. Com INTERVALO_HISTORICO_MS em 10 min
      isso dá 4 horas. Para testar rápido, use 5000 (5 s).
    - Se a luz aparecer invertida (escuro = 100%), troque
      LDR_ALTO_E_ESCURO.
    - O OLED usa a fonte padrão sem acentos, por isso os textos da tela
      estão sem acento de propósito.
 =====================================================================
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>

// ---------- Configurações do usuário ----------
const char* WIFI_SSID  = "SEU_WIFI";
const char* WIFI_SENHA = "SUA_SENHA";

const char* NOME_CIDADE = "Fortaleza";
const float LATITUDE    = -3.7319;      // troque pelas coordenadas da sua cidade
const float LONGITUDE   = -38.5267;

const unsigned long INTERVALO_HISTORICO_MS = 10UL * 60UL * 1000UL;  // 10 min
const unsigned long INTERVALO_PREVISAO_MS  = 30UL * 60UL * 1000UL;  // 30 min
const bool LDR_ALTO_E_ESCURO = true;    // true: valor ALTO do módulo = escuro

// ---------- Pinos ----------
#define DHTPIN 4
#define DHTTYPE DHT11
const int PIN_LDR     = 34;
const int PIN_BOTAO_A = 14;
const int PIN_BOTAO_B = 27;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
DHT dht(DHTPIN, DHTTYPE);

// ---------- Leituras atuais ----------
float temp = NAN;
float umid = NAN;
int luzPct = 0;

// ---------- Histórico (os 24 pontos mais recentes) ----------
const int N = 24;
float histT[N], histU[N], histL[N];
int qtd = 0;

// ---------- Previsão ----------
bool temPrevisao = false;
float fAtual = NAN, fMax = NAN, fMin = NAN;
int fChuva = -1, fCodigo = -1;

// ---------- Telas ----------
const int NUM_TELAS = 5;
int tela = 0;

unsigned long tSensores = 0, tHistorico = 0, tPrevisao = 0, tTela = 0;
bool botaoAAntes = HIGH, botaoBAntes = HIGH;

// ====================== Sensores ======================
int lerLuzPct() {
  long soma = 0;
  for (int i = 0; i < 8; i++) soma += analogRead(PIN_LDR);
  int pct = map(soma / 8, 0, 4095, 0, 100);
  return LDR_ALTO_E_ESCURO ? 100 - pct : pct;
}

void leSensores() {
  float t = dht.readTemperature();
  float u = dht.readHumidity();
  if (!isnan(t)) temp = t;      // o DHT11 falha de vez em quando: mantém o último valor
  if (!isnan(u)) umid = u;
  luzPct = lerLuzPct();
}

void guardaPonto() {
  if (isnan(temp) || isnan(umid)) return;
  if (qtd < N) {
    histT[qtd] = temp; histU[qtd] = umid; histL[qtd] = luzPct;
    qtd++;
  } else {
    memmove(histT, histT + 1, (N - 1) * sizeof(float));
    memmove(histU, histU + 1, (N - 1) * sizeof(float));
    memmove(histL, histL + 1, (N - 1) * sizeof(float));
    histT[N - 1] = temp; histU[N - 1] = umid; histL[N - 1] = luzPct;
  }
}

// ====================== Wi-Fi e API ======================
bool conectaWiFi(unsigned long timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(250);
  return WiFi.status() == WL_CONNECTED;
}

const char* descricaoTempo(int c) {
  if (c == 0) return "Ceu limpo";
  if (c <= 2) return "Poucas nuvens";
  if (c == 3) return "Nublado";
  if (c == 45 || c == 48) return "Neblina";
  if (c >= 51 && c <= 57) return "Garoa";
  if (c >= 61 && c <= 67) return "Chuva";
  if (c >= 71 && c <= 77) return "Neve";
  if (c >= 80 && c <= 82) return "Pancadas de chuva";
  if (c >= 95) return "Trovoada";
  return "Indefinido";
}

bool buscaPrevisao() {
  if (!conectaWiFi(8000)) return false;

  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + String(LATITUDE, 4) +
               "&longitude=" + String(LONGITUDE, 4) +
               "&current=temperature_2m,weather_code" +
               "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max" +
               "&timezone=auto&forecast_days=1";

  WiFiClientSecure client;
  client.setInsecure();                 // sem validar certificado (simples p/ projeto de bancada)
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(client, url)) return false;

  int codigo = http.GET();
  if (codigo != 200) { http.end(); return false; }
  String corpo = http.getString();
  http.end();

  JsonDocument doc;                     // ArduinoJson 7
  if (deserializeJson(doc, corpo)) return false;

  fAtual  = doc["current"]["temperature_2m"] | NAN;
  fCodigo = doc["current"]["weather_code"] | -1;
  fMax    = doc["daily"]["temperature_2m_max"][0] | NAN;
  fMin    = doc["daily"]["temperature_2m_min"][0] | NAN;
  fChuva  = doc["daily"]["precipitation_probability_max"][0] | -1;
  temPrevisao = !isnan(fAtual);
  return temPrevisao;
}

// ====================== Desenho ======================
void cabecalho(const char* titulo) {
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(titulo);
  display.setCursor(104, 0);
  display.printf("%d/%d", tela + 1, NUM_TELAS);
  display.drawFastHLine(0, 9, 128, SSD1306_WHITE);
}

void telaAgora() {
  cabecalho("AGORA (quarto)");
  display.setTextSize(2);
  display.setCursor(0, 14);
  if (isnan(temp)) display.print("T: --");
  else display.printf("T: %.1fC", temp);
  display.setCursor(0, 32);
  if (isnan(umid)) display.print("U: --");
  else display.printf("U: %.0f%%", umid);
  display.setTextSize(1);
  display.setCursor(0, 54);
  display.printf("Luz: %d%%", luzPct);
}

void telaGrafico(const char* titulo, const char* unidade, float* v) {
  cabecalho(titulo);
  if (qtd < 2) {
    display.setTextSize(1);
    display.setCursor(0, 28);
    display.print("Coletando dados...");
    display.setCursor(0, 40);
    display.printf("%d/%d pontos", qtd, N);
    return;
  }
  float mn = v[0], mx = v[0];
  for (int i = 1; i < qtd; i++) {
    if (v[i] < mn) mn = v[i];
    if (v[i] > mx) mx = v[i];
  }
  if (mx - mn < 1.0f) { mx += 0.5f; mn -= 0.5f; }   // evita gráfico "achatado"

  const int x0 = 28, y0 = 13, w = 98, h = 44;       // área do gráfico
  display.setCursor(0, y0);
  display.printf("%.0f", mx);
  display.setCursor(0, y0 + h - 8);
  display.printf("%.0f", mn);
  display.drawFastVLine(x0 - 2, y0, h, SSD1306_WHITE);
  display.drawFastHLine(x0 - 2, y0 + h, w + 2, SSD1306_WHITE);

  int xAnt = 0, yAnt = 0;
  for (int i = 0; i < qtd; i++) {
    int x = x0 + (i * (w - 1)) / (qtd - 1);
    int y = y0 + h - 2 - (int)((v[i] - mn) / (mx - mn) * (h - 3));
    if (i > 0) display.drawLine(xAnt, yAnt, x, y, SSD1306_WHITE);
    xAnt = x; yAnt = y;
  }
  display.setCursor(0, 58);
  display.printf("atual %.1f%s", v[qtd - 1], unidade);
}

void telaPrevisao() {
  cabecalho(NOME_CIDADE);
  display.setTextSize(1);
  if (!temPrevisao) {
    display.setCursor(0, 20);
    display.print("Sem dados da API");
    display.setCursor(0, 32);
    display.print("Confira o Wi-Fi");
    return;
  }
  display.setCursor(0, 13);
  display.print(descricaoTempo(fCodigo));
  display.setTextSize(2);
  display.setCursor(0, 26);
  display.printf("%.1fC", fAtual);
  display.setTextSize(1);
  display.setCursor(0, 46);
  display.printf("Max %.0f  Min %.0f", fMax, fMin);
  display.setCursor(0, 56);
  if (fChuva >= 0) display.printf("Chuva: %d%%", fChuva);
}

void desenhaTela() {
  display.clearDisplay();
  switch (tela) {
    case 0: telaAgora(); break;
    case 1: telaGrafico("TEMP (C)", "C", histT); break;
    case 2: telaGrafico("UMIDADE (%)", "%", histU); break;
    case 3: telaGrafico("LUZ (%)", "%", histL); break;
    case 4: telaPrevisao(); break;
  }
  display.display();
}

void mensagem(const char* l1, const char* l2) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 20);
  display.print(l1);
  display.setCursor(0, 34);
  display.print(l2);
  display.display();
}

// ====================== Botões ======================
bool apertou(int pin, bool &antes) {
  bool agora = digitalRead(pin);
  bool evento = (antes == HIGH && agora == LOW);
  antes = agora;
  if (evento) delay(25);                 // debounce simples
  return evento;
}

// ====================== Setup / loop ======================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOTAO_A, INPUT_PULLUP);
  pinMode(PIN_BOTAO_B, INPUT_PULLUP);
  analogReadResolution(12);

  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  dht.begin();

  mensagem("Conectando ao Wi-Fi...", WIFI_SSID);
  bool ok = conectaWiFi(15000);
  mensagem(ok ? "Wi-Fi conectado!" : "Sem Wi-Fi (so sensores)", "Lendo sensores...");

  delay(2000);                           // o DHT11 precisa de ~1-2 s para estabilizar
  leSensores();
  guardaPonto();
  if (ok) buscaPrevisao();

  unsigned long agora = millis();
  tSensores = tHistorico = tPrevisao = tTela = agora;
}

void loop() {
  unsigned long agora = millis();

  if (apertou(PIN_BOTAO_A, botaoAAntes)) tela = (tela + 1) % NUM_TELAS;
  if (apertou(PIN_BOTAO_B, botaoBAntes)) tela = (tela + NUM_TELAS - 1) % NUM_TELAS;

  if (agora - tSensores >= 2000) {       // o DHT11 aceita no máximo 1 leitura/s
    tSensores = agora;
    leSensores();
    Serial.printf("T=%.1f U=%.0f Luz=%d%%\n", temp, umid, luzPct);
  }

  if (agora - tHistorico >= INTERVALO_HISTORICO_MS) {
    tHistorico = agora;
    guardaPonto();
  }

  if (agora - tPrevisao >= INTERVALO_PREVISAO_MS) {
    tPrevisao = agora;
    buscaPrevisao();                     // pode levar ~1-2 s; a tela congela nesse tempo
  }

  if (agora - tTela >= 150) {
    tTela = agora;
    desenhaTela();
  }
}
