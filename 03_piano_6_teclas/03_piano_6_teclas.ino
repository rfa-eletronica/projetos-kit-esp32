/*
 =====================================================================
  03 - SINTETIZADOR / PIANO DE 6 TECLAS COM SELETOR DE OITAVA
                                                      (Intermediário)
 =====================================================================

  COMPONENTES
    1x ESP32 DevKit
    6x botões (push button)
    1x potenciômetro de 10 kΩ
    1x buzzer PASSIVO
    1x display OLED 0,96" I2C (SSD1306, 128x64)
    1x protoboard + jumpers

  RESISTORES
    1x 220 Ω  -> em série com o buzzer passivo (protege o pino)
    0x 1 kΩ   -> não usado
    0x 10 kΩ  -> não usado (os botões usam o pull-up interno do ESP32;
                 o potenciômetro de 10 kΩ é o componente, não um resistor
                 de montagem)

  MAPA DE PINOS
    Teclas: DÓ=GPIO13 | RÉ=GPIO14 | MI=GPIO16 | FÁ=GPIO17 | SOL=GPIO18 |
            LÁ=GPIO19
    Potenciômetro (pino central) = GPIO34
    Buzzer passivo = GPIO25
    OLED SDA = GPIO21 | OLED SCL = GPIO22

  PASSO A PASSO DE MONTAGEM  (faça tudo com o USB desconectado)
    1) Encaixe o ESP32 na protoboard. Ligue GND ao trilho azul (-) e 3V3
       ao trilho vermelho (+).
    2) OLED: GND -> trilho (-) | VCC -> trilho (+) | SDA -> GPIO21 |
       SCL -> GPIO22.
    3) Teclas: monte os 6 botões em fila na protoboard. Em cada botão,
       um terminal vai ao GPIO da lista acima e o terminal oposto (na
       diagonal) vai ao trilho (-):
         botão 1 -> GPIO13 (DÓ)    botão 4 -> GPIO17 (FÁ)
         botão 2 -> GPIO14 (RÉ)    botão 5 -> GPIO18 (SOL)
         botão 3 -> GPIO16 (MI)    botão 6 -> GPIO19 (LÁ)
    4) Potenciômetro de 10 kΩ: perna esquerda -> trilho (-) | perna
       direita -> trilho (+) 3V3 | perna do MEIO -> GPIO34.
    5) Buzzer passivo: perna (+) -> resistor de 220 Ω -> GPIO25.
       Outra perna -> trilho (-).
    6) Arduino IDE: placa "ESP32 Dev Module" (core ESP32 3.x). Instale
       "Adafruit SSD1306" e "Adafruit GFX Library".
    7) Faça o upload. Esperado: segure um botão e a nota toca enquanto o
       OLED mostra o nome, a frequência em Hz e a oitava. Girando o
       potenciômetro a oitava muda de 3 (grave) a 6 (agudo) em tempo real.
       Se apertar vários botões juntos, toca a tecla mais à esquerda.
 =====================================================================
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);

// ---------- Pinos ----------
const int PIN_TECLAS[6] = {13, 14, 16, 17, 18, 19};
const int PIN_POT    = 34;
const int PIN_BUZZER = 25;

// ---------- Notas (oitava 4) ----------
const char* NOMES[6] = {"DO", "RE", "MI", "FA", "SOL", "LA"};
const float BASE[6]  = {261.63, 293.66, 329.63, 349.23, 392.00, 440.00};

// ---------- Oitavas ----------
const int OITAVA_MIN  = 3;
const int NUM_OITAVAS = 4;                  // oitavas 3, 4, 5 e 6
const int LARGURA_FAIXA = 4096 / NUM_OITAVAS;
int idxOitava = 1;

// Estado para só redesenhar/tocar quando algo mudar
int notaTocando = -1;
int oitavaMostrada = -1;
bool precisaAtualizar = true;

int lerPot() {
  long soma = 0;
  for (int i = 0; i < 16; i++) soma += analogRead(PIN_POT);
  return soma / 16;
}

// Histerese: só troca de oitava se o pot passar da faixa por uma folga,
// evitando "tremer" entre duas oitavas.
void atualizaOitava() {
  int v = lerPot();
  int baixo = idxOitava * LARGURA_FAIXA - 100;
  int alto  = (idxOitava + 1) * LARGURA_FAIXA + 100;
  if (v < baixo || v > alto) {
    idxOitava = constrain(v / LARGURA_FAIXA, 0, NUM_OITAVAS - 1);
  }
}

float frequencia(int nota, int oitava) {
  return BASE[nota] * powf(2.0f, (float)(oitava - 4));
}

int teclaPressionada() {
  for (int i = 0; i < 6; i++) {
    if (digitalRead(PIN_TECLAS[i]) == LOW) return i;
  }
  return -1;
}

void desenhaTela(int nota, int oitava) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("PIANO 6 TECLAS");
  display.setCursor(96, 0);
  display.printf("Oit %d", oitava);
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE);

  if (nota >= 0) {
    display.setTextSize(3);
    display.setCursor(0, 16);
    display.print(NOMES[nota]);
    display.setTextSize(2);
    display.setCursor(0, 44);
    display.printf("%d Hz", (int)(frequencia(nota, oitava) + 0.5f));
  } else {
    display.setTextSize(2);
    display.setCursor(0, 20);
    display.print("Toque uma");
    display.setCursor(0, 38);
    display.print("tecla...");
  }

  // Barra lateral mostrando a oitava (4 níveis)
  for (int i = 0; i < NUM_OITAVAS; i++) {
    int y = 52 - i * 10;
    if (i <= idxOitava) display.fillRect(112, y, 14, 8, SSD1306_WHITE);
    else display.drawRect(112, y, 14, 8, SSD1306_WHITE);
  }
  display.display();
}

void setup() {
  for (int i = 0; i < 6; i++) pinMode(PIN_TECLAS[i], INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  analogReadResolution(12);

  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  idxOitava = constrain(lerPot() / LARGURA_FAIXA, 0, NUM_OITAVAS - 1);
  desenhaTela(-1, OITAVA_MIN + idxOitava);
}

void loop() {
  int idxAntes = idxOitava;
  atualizaOitava();
  int oitava = OITAVA_MIN + idxOitava;
  int nota = teclaPressionada();

  if (nota != notaTocando || idxOitava != idxAntes) {
    notaTocando = nota;
    if (nota >= 0) tone(PIN_BUZZER, (unsigned int)frequencia(nota, oitava));
    else noTone(PIN_BUZZER);
    precisaAtualizar = true;
  }

  if (precisaAtualizar || oitava != oitavaMostrada) {
    precisaAtualizar = false;
    oitavaMostrada = oitava;
    desenhaTela(notaTocando, oitava);
  }
  delay(5);
}
