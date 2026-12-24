/*
 =====================================================================
  01 - SEMÁFORO INTELIGENTE COM TRAVESSIA DE PEDESTRES   (Iniciante)
 =====================================================================

  COMPONENTES
    1x ESP32 DevKit
    1x display OLED 0,96" I2C (SSD1306, 128x64)
    3x LED (vermelho, amarelo, verde)
    1x botão (push button)
    1x buzzer ativo
    1x protoboard + jumpers

  RESISTORES
    4x 220 Ω  -> 1 para cada LED (3) + 1 para o buzzer
    0x 1 kΩ   -> não usado
    0x 10 kΩ  -> não usado (o botão usa o pull-up interno do ESP32)

  MAPA DE PINOS
    OLED SDA = GPIO21 | OLED SCL = GPIO22
    LED vermelho = GPIO25 | LED amarelo = GPIO26 | LED verde = GPIO27
    Botão = GPIO14 | Buzzer ativo = GPIO33

  PASSO A PASSO DE MONTAGEM  (faça tudo com o USB desconectado)
    1) Encaixe o ESP32 no meio da protoboard, deixando os dois lados dos
       pinos livres. Ligue um pino GND do ESP32 ao trilho azul (-) e o pino
       3V3 ao trilho vermelho (+).
    2) OLED: GND -> trilho (-) | VCC -> trilho (+) | SDA -> GPIO21 |
       SCL -> GPIO22.
    3) LED vermelho: perna longa (+) -> resistor de 220 Ω -> GPIO25.
       Perna curta (-) -> trilho (-).
    4) LED amarelo: perna longa (+) -> resistor de 220 Ω -> GPIO26.
       Perna curta (-) -> trilho (-).
    5) LED verde: perna longa (+) -> resistor de 220 Ω -> GPIO27.
       Perna curta (-) -> trilho (-).
    6) Botão: um terminal -> GPIO14 e o terminal do lado oposto (na
       diagonal) -> trilho (-). Sem resistor externo.
    7) Buzzer ativo: perna longa (+, marcada) -> resistor de 220 Ω ->
       GPIO33. Outra perna -> trilho (-).
    8) Arduino IDE: placa "ESP32 Dev Module". Em Ferramentas > Gerenciar
       Bibliotecas instale "Adafruit SSD1306" e "Adafruit GFX Library".
    9) Faça o upload. Esperado: semáforo de carros no VERDE. Ao apertar o
       botão ele espera o tempo mínimo de fluxo, passa pelo AMARELO, fecha
       para os carros e o OLED faz a contagem regressiva com bipes
       (mais rápidos nos últimos 3 s). Depois volta ao verde.
 =====================================================================
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);

// ---------- Pinos ----------
const int PIN_VERMELHO = 25;
const int PIN_AMARELO  = 26;
const int PIN_VERDE    = 27;
const int PIN_BOTAO    = 14;
const int PIN_BUZZER   = 33;

// ---------- Tempos (ms) ----------
const unsigned long TEMPO_MIN_VERDE   = 8000;   // fluxo mínimo dos carros
const unsigned long TEMPO_AMARELO     = 3000;
const unsigned long TEMPO_TRAVESSIA   = 10000;  // carros parados / pedestre atravessa

enum Estado { CARROS_VERDE, CARROS_AMARELO, CARROS_VERMELHO };
Estado estado = CARROS_VERDE;

unsigned long inicioEstado = 0;
bool pedestrePediu = false;
unsigned long ultimoClique = 0;
unsigned long ultimaTela = 0;

void setLeds(bool r, bool a, bool v) {
  digitalWrite(PIN_VERMELHO, r);
  digitalWrite(PIN_AMARELO, a);
  digitalWrite(PIN_VERDE, v);
}

void mudaEstado(Estado novo) {
  estado = novo;
  inicioEstado = millis();
  digitalWrite(PIN_BUZZER, LOW);
  switch (novo) {
    case CARROS_VERDE:    setLeds(0, 0, 1); break;
    case CARROS_AMARELO:  setLeds(0, 1, 0); break;
    case CARROS_VERMELHO: setLeds(1, 0, 0); break;
  }
}

// Só vale pedir a travessia enquanto está no verde
void verificaBotao() {
  if (digitalRead(PIN_BOTAO) == LOW && millis() - ultimoClique > 250) {
    ultimoClique = millis();
    if (estado == CARROS_VERDE) pedestrePediu = true;
  }
}

// Bipes intermitentes: 1 por segundo, e 4 por segundo nos últimos 3 s
void atualizaBuzzer(unsigned long agora) {
  long decorrido = (long)(agora - inicioEstado);
  long restante = (long)TEMPO_TRAVESSIA - decorrido;
  if (restante < 0) restante = 0;
  long periodo = (restante <= 3000) ? 250 : 1000;
  digitalWrite(PIN_BUZZER, (decorrido % periodo) < 100 ? HIGH : LOW);
}

void desenhaTela() {
  unsigned long agora = millis();
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("SEMAFORO INTELIGENTE");
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE);

  if (estado == CARROS_VERDE) {
    display.setTextSize(2);
    display.setCursor(0, 16);
    display.print("CARROS:");
    display.setCursor(0, 34);
    display.print("VERDE");
    display.setTextSize(1);
    display.setCursor(0, 56);
    if (pedestrePediu) {
      long falta = (long)TEMPO_MIN_VERDE - (long)(agora - inicioEstado);
      if (falta > 0) display.printf("Pedestre: fecha em %lds", (falta + 999) / 1000);
      else display.print("Pedestre: fechando...");
    } else {
      display.print("Aperte p/ atravessar");
    }
  } else if (estado == CARROS_AMARELO) {
    display.setTextSize(2);
    display.setCursor(0, 16);
    display.print("ATENCAO!");
    display.setCursor(0, 34);
    display.print("AMARELO");
  } else {  // CARROS_VERMELHO
    long restante = ((long)TEMPO_TRAVESSIA - (long)(agora - inicioEstado) + 999) / 1000;
    if (restante < 0) restante = 0;
    display.setTextSize(1);
    display.setCursor(0, 13);
    display.print("CARROS: VERMELHO");
    display.setCursor(0, 21);
    display.print("PODE ATRAVESSAR");
    int largura = (restante >= 10) ? 48 : 24;   // tamanho 4 = 24 px por dígito
    display.setTextSize(4);
    display.setCursor((128 - largura) / 2, 30);
    display.print(restante);
  }
  display.display();
}

void setup() {
  pinMode(PIN_VERMELHO, OUTPUT);
  pinMode(PIN_AMARELO, OUTPUT);
  pinMode(PIN_VERDE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BOTAO, INPUT_PULLUP);

  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    // OLED não encontrado: o semáforo continua funcionando sem a tela
  }
  mudaEstado(CARROS_VERDE);
}

void loop() {
  unsigned long agora = millis();
  verificaBotao();

  switch (estado) {
    case CARROS_VERDE:
      if (pedestrePediu && agora - inicioEstado >= TEMPO_MIN_VERDE) mudaEstado(CARROS_AMARELO);
      break;
    case CARROS_AMARELO:
      if (agora - inicioEstado >= TEMPO_AMARELO) mudaEstado(CARROS_VERMELHO);
      break;
    case CARROS_VERMELHO:
      atualizaBuzzer(agora);
      if (agora - inicioEstado >= TEMPO_TRAVESSIA) {
        pedestrePediu = false;
        mudaEstado(CARROS_VERDE);
      }
      break;
  }

  if (agora - ultimaTela >= 100) {
    ultimaTela = agora;
    desenhaTela();
  }
}
