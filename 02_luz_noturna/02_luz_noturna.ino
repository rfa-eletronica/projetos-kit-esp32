/*
 =====================================================================
  02 - LUZ NOTURNA AUTOMÁTICA INTELIGENTE (Presença + Escuridão)
                                                         (Iniciante)
 =====================================================================

  COMPONENTES
    1x ESP32 DevKit
    1x sensor de presença PIR HC-SR501
    1x módulo sensor de luz (LDR) com saída analógica AO
    2x LED RGB de CATODO comum (4 pernas)
    1x módulo relé de 1 canal (OPCIONAL)
    1x protoboard + jumpers

  RESISTORES
    6x 220 Ω  -> 3 por LED RGB (um para cada cor: R, G e B)
    0x 1 kΩ   -> não usado
    0x 10 kΩ  -> não usado

  MAPA DE PINOS
    PIR OUT = GPIO27 | LDR AO = GPIO34 (só entrada)
    RGB vermelho = GPIO25 | RGB verde = GPIO26 | RGB azul = GPIO33
    Relé IN = GPIO32

  PASSO A PASSO DE MONTAGEM  (faça tudo com o USB desconectado)
    1) Encaixe o ESP32 na protoboard. Ligue GND ao trilho azul (-), 3V3 ao
       trilho vermelho (+) e o pino VIN (5 V do USB) a outro trilho
       separado, que chamaremos de "trilho 5V".
    2) PIR HC-SR501: VCC -> trilho 5V | GND -> trilho (-) | OUT -> GPIO27.
       Dica: gire o potenciômetro de TEMPO do PIR todo para o mínimo (o
       tempo de desligar é controlado pelo código) e deixe o jumper em
       "H" (repetitivo).
    3) Módulo LDR: VCC -> trilho (+) 3V3 | GND -> trilho (-) | AO -> GPIO34.
       Não use 5 V nesse módulo, para a saída AO não passar de 3,3 V.
    4) LEDs RGB (catodo comum: a perna MAIS LONGA é o GND). Ligue a perna
       longa dos dois LEDs ao trilho (-).
    5) Cada cor é compartilhada entre os dois LEDs, cada LED com o seu
       resistor. Faça uma linha da protoboard para cada cor:
         - Jumper GPIO25 -> linha "R". Dessa linha saem 2 resistores de
           220 Ω: um para a perna vermelha do LED 1 e outro para a perna
           vermelha do LED 2.
         - Jumper GPIO26 -> linha "G", com 2 resistores de 220 Ω para as
           pernas verdes dos dois LEDs.
         - Jumper GPIO33 -> linha "B", com 2 resistores de 220 Ω para as
           pernas azuis dos dois LEDs.
       (Se o seu LED for de ANODO comum, ligue a perna longa no 3V3 e
       troque RGB_ANODO_COMUM para true no código.)
    6) Relé (opcional): VCC -> trilho 5V | GND -> trilho (-) | IN -> GPIO32.
       Ligue na saída COM/NO apenas uma carga de baixa tensão (ex.: fita
       LED 5 V/12 V). Não ligue 110/220 V sem experiência.
    7) Arduino IDE: placa "ESP32 Dev Module". Não precisa de bibliotecas.
    8) Faça o upload e abra o Serial Monitor em 115200. O PIR leva ~30 s
       para estabilizar. Depois: no escuro + movimento, a luz acende e
       apaga sozinha TEMPO_ACESO ms depois do último movimento.

  CALIBRAÇÃO: olhe o valor "LDR" no Serial Monitor com a sala clara e
  escura. Ajuste LIMITE_ESCURO para um valor entre os dois. Se o seu
  módulo tiver o comportamento contrário (valor SOBE com luz), troque
  LDR_ALTO_E_ESCURO para false.
 =====================================================================
*/

// ---------- Pinos ----------
const int PIN_PIR  = 27;
const int PIN_LDR  = 34;
const int PIN_R    = 25;
const int PIN_G    = 26;
const int PIN_B    = 33;
const int PIN_RELE = 32;

// ---------- Ajustes ----------
const bool RGB_ANODO_COMUM   = false;  // true se o LED RGB for de anodo comum
const bool RELE_ATIVO_BAIXO  = true;   // a maioria dos módulos relé liga com LOW
const bool LDR_ALTO_E_ESCURO = true;   // true: valor ALTO = ambiente escuro
const int  LIMITE_ESCURO     = 2500;   // 0..4095 (ajuste com o Serial Monitor)
const unsigned long TEMPO_ACESO       = 15000;  // ms sem presença até apagar
const unsigned long TEMPO_AQUECIMENTO = 30000;  // o PIR precisa estabilizar

// Sequência de alerta dos LEDs: GPIO25 -> GPIO26 -> GPIO33 -> GPIO25...
const unsigned long TEMPO_COR = 300;  // ms em cada cor (ajuste para mais rápido/devagar)

bool luzLigada = false;
int etapaCor = 0;  // 0 = GPIO25 (R), 1 = GPIO26 (G), 2 = GPIO33 (B)
unsigned long ultimaTrocaCor = 0;
unsigned long ultimaPresenca = 0;
unsigned long ultimoPrint = 0;

void escreveSaida(int pin, bool ligado, bool invertido) {
  digitalWrite(pin, (ligado ^ invertido) ? HIGH : LOW);
}

void aplicaCor(int etapa) {
  escreveSaida(PIN_R, etapa == 0, RGB_ANODO_COMUM);
  escreveSaida(PIN_G, etapa == 1, RGB_ANODO_COMUM);
  escreveSaida(PIN_B, etapa == 2, RGB_ANODO_COMUM);
}

void setLuz(bool ligar) {
  luzLigada = ligar;
  if (ligar) {
    etapaCor = 0;
    ultimaTrocaCor = millis();
    aplicaCor(etapaCor);  // começa sempre no GPIO25
  } else {
    aplicaCor(-1);        // desliga os três (25, 26 e 33)
  }
  escreveSaida(PIN_RELE, ligar, RELE_ATIVO_BAIXO);
}

int lerLDR() {
  long soma = 0;
  for (int i = 0; i < 8; i++) soma += analogRead(PIN_LDR);
  return soma / 8;
}

bool ambienteEscuro(int valor) {
  return LDR_ALTO_E_ESCURO ? (valor >= LIMITE_ESCURO) : (valor < LIMITE_ESCURO);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_R, OUTPUT);
  pinMode(PIN_G, OUTPUT);
  pinMode(PIN_B, OUTPUT);
  pinMode(PIN_RELE, OUTPUT);
  analogReadResolution(12);
  setLuz(false);
  Serial.println("Aquecendo o PIR (30 s)...");
}

void loop() {
  unsigned long agora = millis();

  if (agora < TEMPO_AQUECIMENTO) {  // ignora o PIR enquanto estabiliza
    delay(100);
    return;
  }

  bool presenca = (digitalRead(PIN_PIR) == HIGH);
  int ldr = lerLDR();

  if (presenca) {
    ultimaPresenca = agora;
    // A escuridão só é checada na hora de acender: a própria luz não
    // pode "enganar" o LDR e se apagar sozinha.
    if (!luzLigada && ambienteEscuro(ldr)) {
      setLuz(true);
      Serial.println(">> Luz LIGADA");
    }
  }

  if (luzLigada && (millis() - ultimaTrocaCor >= TEMPO_COR)) {
    ultimaTrocaCor = millis();
    etapaCor = (etapaCor + 1) % 3;
    aplicaCor(etapaCor);
  }

  if (luzLigada && agora - ultimaPresenca >= TEMPO_ACESO) {
    setLuz(false);
    Serial.println(">> Luz DESLIGADA (sem presença)");
  }

  if (agora - ultimoPrint >= 500) {
    ultimoPrint = agora;
    Serial.printf("LDR: %4d | escuro: %s | presenca: %s | luz: %s\n",
                  ldr, ambienteEscuro(ldr) ? "sim" : "nao",
                  presenca ? "sim" : "nao", luzLigada ? "ON" : "off");
  }
  delay(20);
}

