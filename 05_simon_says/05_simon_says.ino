/*
 =====================================================================
  05 - MINIJOGO SIMON SAYS (GENIUS) COM RECORDE SALVO   (Intermediário)
 =====================================================================

  COMPONENTES
    1x ESP32 DevKit
    4x botões (push button)
    3x LED comuns (vermelho, verde, amarelo)
    1x LED RGB de CATODO comum, usado só no canal AZUL (4ª cor)
       (alternativa: um LED azul comum)
    1x buzzer PASSIVO
    1x display OLED 0,96" I2C (SSD1306, 128x64)
    1x protoboard + jumpers

  RESISTORES
    5x 220 Ω  -> 1 para cada LED (4) + 1 para o buzzer passivo
    0x 1 kΩ   -> não usado
    0x 10 kΩ  -> não usado (os botões usam o pull-up interno do ESP32)
    Obs.: o LED azul tem queda de tensão maior (~3 V) e brilha menos
    com 220 Ω em 3,3 V. É normal.

  MAPA DE PINOS
    Botões: vermelho=GPIO32 | verde=GPIO33 | amarelo=GPIO25 | azul=GPIO26
    LEDs:   vermelho=GPIO16 | verde=GPIO17 | amarelo=GPIO18 | azul=GPIO19
    Buzzer passivo = GPIO23
    OLED SDA = GPIO21 | OLED SCL = GPIO22

  PASSO A PASSO DE MONTAGEM  (faça tudo com o USB desconectado)
    1) Encaixe o ESP32 na protoboard. Ligue GND ao trilho azul (-) e 3V3
       ao trilho vermelho (+).
    2) OLED: GND -> trilho (-) | VCC -> trilho (+) | SDA -> GPIO21 |
       SCL -> GPIO22.
    3) LED vermelho: perna longa (+) -> resistor 220 Ω -> GPIO16.
       Perna curta (-) -> trilho (-).
    4) LED verde: perna longa (+) -> resistor 220 Ω -> GPIO17.
       Perna curta (-) -> trilho (-).
    5) LED amarelo: perna longa (+) -> resistor 220 Ω -> GPIO18.
       Perna curta (-) -> trilho (-).
    6) LED azul (RGB): a perna MAIS LONGA (catodo comum) -> trilho (-).
       A perna do canal AZUL (B) -> resistor 220 Ω -> GPIO19. Deixe as
       pernas R e G soltas.
    7) Botões: em cada um, um terminal vai ao GPIO e o terminal oposto
       (na diagonal) ao trilho (-). Coloque cada botão perto do LED da
       mesma cor:
         botão vermelho -> GPIO32 | botão verde -> GPIO33
         botão amarelo  -> GPIO25 | botão azul  -> GPIO26
    8) Buzzer passivo: perna (+) -> resistor 220 Ω -> GPIO23.
       Outra perna -> trilho (-).
    9) Arduino IDE: placa "ESP32 Dev Module" (core ESP32 3.x). Instale
       "Adafruit SSD1306" e "Adafruit GFX Library". A biblioteca
       Preferences já vem com o core do ESP32.
   10) Faça o upload. Esperado: aperte qualquer botão para começar. O
       jogo mostra a sequência (LED + nota), você repete, e a cada
       rodada ela cresce e acelera. O recorde fica salvo na memória
       NVS e continua depois de desligar.
       Para ZERAR o recorde: ligue o ESP32 segurando os botões vermelho
       e azul ao mesmo tempo por 2 segundos.
 =====================================================================
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);
Preferences prefs;

// Ordem das cores: 0 = vermelho, 1 = verde, 2 = amarelo, 3 = azul
const int PIN_BTN[4] = {32, 33, 25, 26};
const int PIN_LED[4] = {16, 17, 18, 19};
const int NOTAS[4]   = {262, 330, 392, 523};   // Dó, Mi, Sol, Dó (agudo)
const int PIN_BUZZER = 23;

const int MAX_SEQ = 60;
int seq[MAX_SEQ];
int tamanho = 0;
unsigned int recorde = 0;

// ---------- Telas ----------
void telaInicio() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(10, 4);
  display.print("SIMON SAYS");
  display.setTextSize(1);
  display.setCursor(0, 30);
  display.printf("Recorde: %u", recorde);
  display.setCursor(0, 48);
  display.print("Aperte um botao...");
  display.display();
}

void telaRodada(int rodada, const char* msg) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.printf("Rodada  Recorde: %u", recorde);
  display.setTextSize(3);
  display.setCursor(0, 14);
  display.print(rodada);
  display.setTextSize(2);
  display.setCursor(0, 46);
  display.print(msg);
  display.display();
}

void telaFim(unsigned int pontos, bool novoRecorde) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.print("GAME OVER");
  display.setTextSize(1);
  display.setCursor(0, 24);
  display.printf("Rodadas certas: %u", pontos);
  display.setCursor(0, 36);
  display.printf("Recorde: %u", recorde);
  if (novoRecorde) {
    display.setCursor(0, 52);
    display.print("** NOVO RECORDE! **");
  }
  display.display();
}

// ---------- Som e luz ----------
void tocaCor(int c, unsigned int ms) {
  digitalWrite(PIN_LED[c], HIGH);
  tone(PIN_BUZZER, NOTAS[c]);
  delay(ms);
  digitalWrite(PIN_LED[c], LOW);
  noTone(PIN_BUZZER);
}

void mostraSequencia() {
  int vel = max(150, 450 - tamanho * 15);       // acelera a cada rodada
  for (int i = 0; i < tamanho; i++) {
    tocaCor(seq[i], vel);
    delay(vel / 3);
  }
}

// Espera um botão (com debounce). Enquanto segura, LED e som ficam ligados.
// Retorna o número do botão (0..3) ou -1 se estourar o tempo.
int esperaBotao(unsigned long timeoutMs) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeoutMs) {
    for (int i = 0; i < 4; i++) {
      if (digitalRead(PIN_BTN[i]) == LOW) {
        delay(20);
        if (digitalRead(PIN_BTN[i]) == LOW) {
          digitalWrite(PIN_LED[i], HIGH);
          tone(PIN_BUZZER, NOTAS[i]);
          while (digitalRead(PIN_BTN[i]) == LOW) delay(5);
          digitalWrite(PIN_LED[i], LOW);
          noTone(PIN_BUZZER);
          delay(20);
          return i;
        }
      }
    }
    delay(1);
  }
  return -1;
}

void fimDeJogo(unsigned int pontos) {
  // Som descendente com todos os LEDs acesos
  for (int i = 0; i < 4; i++) digitalWrite(PIN_LED[i], HIGH);
  for (int f = 400; f >= 100; f -= 40) {
    tone(PIN_BUZZER, f);
    delay(80);
  }
  noTone(PIN_BUZZER);
  for (int i = 0; i < 4; i++) digitalWrite(PIN_LED[i], LOW);

  bool novo = false;
  if (pontos > recorde) {
    recorde = pontos;
    prefs.putUInt("recorde", recorde);          // grava na NVS
    novo = true;
  }
  telaFim(pontos, novo);
  delay(3500);
}

void jogar() {
  tamanho = 0;
  while (true) {
    seq[tamanho++] = esp_random() % 4;
    telaRodada(tamanho, "Observe");
    delay(700);
    mostraSequencia();
    telaRodada(tamanho, "Sua vez!");

    for (int i = 0; i < tamanho; i++) {
      int b = esperaBotao(5000);                // 5 s para cada jogada
      if (b != seq[i]) {
        fimDeJogo(tamanho - 1);
        return;
      }
    }
    if (tamanho >= MAX_SEQ) {                   // zerou o jogo!
      fimDeJogo(tamanho);
      return;
    }
    delay(600);
  }
}

void setup() {
  for (int i = 0; i < 4; i++) {
    pinMode(PIN_BTN[i], INPUT_PULLUP);
    pinMode(PIN_LED[i], OUTPUT);
  }
  pinMode(PIN_BUZZER, OUTPUT);

  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  prefs.begin("simon", false);                  // namespace "simon", leitura/escrita

  // Segurar vermelho + azul ao ligar por 2 s zera o recorde
  if (digitalRead(PIN_BTN[0]) == LOW && digitalRead(PIN_BTN[3]) == LOW) {
    delay(2000);
    if (digitalRead(PIN_BTN[0]) == LOW && digitalRead(PIN_BTN[3]) == LOW) {
      prefs.putUInt("recorde", 0);
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(2);
      display.setCursor(0, 20);
      display.print("Recorde 0!");
      display.display();
      delay(1500);
    }
  }
  recorde = prefs.getUInt("recorde", 0);
}

void loop() {
  telaInicio();
  while (esperaBotao(1000) < 0) { }             // espera qualquer botão
  jogar();
}
