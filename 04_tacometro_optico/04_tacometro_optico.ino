/*
 =====================================================================
  04 - TACÔMETRO ÓPTICO / CONTADOR DE RPM E OBJETOS     (Intermediário)
 =====================================================================

  COMPONENTES
    1x ESP32 DevKit
    1x módulo sensor de obstáculo IR (tipo FC-51, saída OUT)
    1x display OLED 0,96" I2C (SSD1306, 128x64)
    1x botão (push button)
    1x LED verde
    1x protoboard + jumpers

  RESISTORES
    1x 220 Ω  -> em série com o LED verde
    0x 1 kΩ   -> não usado
    0x 10 kΩ  -> não usado (o botão usa o pull-up interno do ESP32)

  MAPA DE PINOS
    Sensor IR OUT = GPIO27 (interrupção externa)
    Botão = GPIO14 | LED verde = GPIO26
    OLED SDA = GPIO21 | OLED SCL = GPIO22

  PASSO A PASSO DE MONTAGEM  (faça tudo com o USB desconectado)
    1) Encaixe o ESP32 na protoboard. Ligue GND ao trilho azul (-) e 3V3
       ao trilho vermelho (+).
    2) OLED: GND -> trilho (-) | VCC -> trilho (+) | SDA -> GPIO21 |
       SCL -> GPIO22.
    3) Sensor IR: VCC -> trilho (+) 3V3 (NÃO use 5 V: a saída chegaria a
       5 V e o GPIO do ESP32 aceita no máximo 3,3 V) | GND -> trilho (-) |
       OUT -> GPIO27.
    4) Botão: um terminal -> GPIO14 e o terminal oposto (na diagonal) ->
       trilho (-). Sem resistor externo.
    5) LED verde: perna longa (+) -> resistor de 220 Ω -> GPIO26.
       Perna curta (-) -> trilho (-).
    6) Fixe o sensor de modo que o feixe IR aponte para a hélice/roda
       (com uma "pá" ou marca refletora) ou para a esteira. Gire o
       parafuso do módulo até o LED do módulo acender só quando houver
       objeto na frente.
    7) Arduino IDE: placa "ESP32 Dev Module". Instale "Adafruit SSD1306"
       e "Adafruit GFX Library".
    8) Faça o upload. Esperado: a cada passagem o LED verde pisca e o
       OLED mostra o RPM. Botão: clique CURTO alterna entre os modos RPM e
       CONTADOR; clique LONGO (1 s) zera a contagem.

  AJUSTE IMPORTANTE: defina PULSOS_POR_VOLTA com o número de interrupções
  do feixe por volta (hélice de 2 pás = 2, de 3 pás = 3, 1 marca = 1).
 =====================================================================
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);

// ---------- Pinos ----------
const int PIN_IR    = 27;
const int PIN_BOTAO = 14;
const int PIN_LED   = 26;

// ---------- Ajustes ----------
const int PULSOS_POR_VOLTA = 1;
const unsigned long DEBOUNCE_US = 2000;       // ignora pulsos < 2 ms
const unsigned long TIMEOUT_US  = 1500000;    // sem pulso por 1,5 s => 0 RPM

// ---------- Dados atualizados dentro da interrupção ----------
volatile unsigned long ultimoPulsoUs = 0;
volatile unsigned long periodoUs = 0;         // tempo entre dois pulsos
volatile unsigned long contagem = 0;
volatile bool pulsoNovo = false;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR isrPulso() {
  unsigned long agora = micros();
  unsigned long dt = agora - ultimoPulsoUs;
  if (dt < DEBOUNCE_US) return;
  portENTER_CRITICAL_ISR(&mux);
  periodoUs = (dt > TIMEOUT_US) ? 0 : dt;     // 0 = ainda sem período válido
  ultimoPulsoUs = agora;
  contagem++;
  pulsoNovo = true;
  portEXIT_CRITICAL_ISR(&mux);
}

// ---------- Estado do programa ----------
enum Modo { MODO_RPM, MODO_CONTADOR };
Modo modo = MODO_RPM;
float rpmSuave = 0;
unsigned long ledAte = 0;
unsigned long ultimaTela = 0;
bool botaoAntes = HIGH;
unsigned long tPress = 0;

void zerarContagem() {
  portENTER_CRITICAL(&mux);
  contagem = 0;
  periodoUs = 0;
  portEXIT_CRITICAL(&mux);
  rpmSuave = 0;
}

// Clique curto alterna o modo, clique longo (>= 1 s) zera
void tratarBotao() {
  bool b = digitalRead(PIN_BOTAO);
  if (botaoAntes == HIGH && b == LOW) {
    tPress = millis();
  } else if (botaoAntes == LOW && b == HIGH) {
    unsigned long d = millis() - tPress;
    if (d >= 1000) zerarContagem();
    else if (d >= 30) modo = (modo == MODO_RPM) ? MODO_CONTADOR : MODO_RPM;
  }
  botaoAntes = b;
}

void desenhaTela(float rpm, unsigned long cont) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("TACOMETRO");
  display.setCursor(74, 0);
  display.print(modo == MODO_RPM ? "[modo RPM]" : "[contador]");
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE);

  display.setTextSize(3);
  display.setCursor(0, 18);
  if (modo == MODO_RPM) display.print((int)(rpm + 0.5f));
  else display.print(cont);

  display.setTextSize(2);
  display.setCursor(0, 44);
  display.print(modo == MODO_RPM ? "RPM" : "itens");

  display.setTextSize(1);
  display.setCursor(70, 54);
  if (modo == MODO_RPM) display.printf("n: %lu", cont);
  else display.printf("%d RPM", (int)(rpm + 0.5f));
  display.display();
}

void setup() {
  pinMode(PIN_IR, INPUT);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);

  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  // O módulo IR fica em LOW quando o feixe é interrompido/refletido
  attachInterrupt(digitalPinToInterrupt(PIN_IR), isrPulso, FALLING);
}

void loop() {
  tratarBotao();

  // Copia os dados da interrupção de forma segura
  unsigned long ultimo, periodo, cont;
  bool novo;
  portENTER_CRITICAL(&mux);
  ultimo = ultimoPulsoUs;
  periodo = periodoUs;
  cont = contagem;
  novo = pulsoNovo;
  pulsoNovo = false;
  portEXIT_CRITICAL(&mux);

  if (novo) {
    digitalWrite(PIN_LED, HIGH);
    ledAte = millis() + 40;
  }
  if (millis() > ledAte) digitalWrite(PIN_LED, LOW);

  // RPM = 60 s / (tempo entre pulsos * pulsos por volta)
  float rpm = 0;
  if (periodo > 0 && (micros() - ultimo) < TIMEOUT_US) {
    rpm = 60000000.0f / ((float)periodo * PULSOS_POR_VOLTA);
  }
  if (rpm == 0) rpmSuave = 0;
  else if (rpmSuave == 0) rpmSuave = rpm;
  else rpmSuave = 0.7f * rpmSuave + 0.3f * rpm;   // suaviza a leitura

  if (millis() - ultimaTela >= 150) {
    ultimaTela = millis();
    desenhaTela(rpmSuave, cont);
  }
}
