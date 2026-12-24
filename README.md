# Projetos ESP32 — Do Iniciante ao Avançado

Coleção de **6 projetos práticos com ESP32** desenvolvidos na Arduino IDE, organizados em ordem crescente de complexidade. Cada código inclui lista de componentes, resistores necessários, mapa de pinos e passo a passo detalhado de montagem na protoboard.

---

## Projetos Incluídos

| # | Projeto | Nível | Principais Componentes | Bibliotecas |
| :--- | :--- | :--- | :--- | :--- |
| **01** | **Semáforo Inteligente com Travessia de Pedestres** | Iniciante | 3x LEDs, botão, buzzer ativo, OLED SSD1306 | `Adafruit SSD1306`, `Adafruit GFX` |
| **02** | **Luz Noturna Automática Inteligente** | Iniciante | PIR HC-SR501, LDR, 2x LED RGB, relé (opcional) | *Nenhuma* |
| **03** | **Sintetizador / Piano de 6 Teclas** | Intermediário | 6x botões, potenciômetro 10 kΩ, buzzer passivo, OLED | `Adafruit SSD1306`, `Adafruit GFX` |
| **04** | **Tacômetro Óptico / Contador de RPM e Objetos** | Intermediário | Sensor IR (FC-51), botão, LED verde, OLED | `Adafruit SSD1306`, `Adafruit GFX` |
| **05** | **Minijogo Simon Says (Genius) com Recorde Salvo** | Intermediário | 4x botões, 4x LEDs, buzzer passivo, OLED | `Adafruit SSD1306`, `Adafruit GFX`, `Preferences` |
| **06** | **Estação Meteorológica IoT com Previsão (Open-Meteo)** | Avançado | DHT11, LDR, 2x botões, OLED SSD1306 | `Adafruit SSD1306`, `Adafruit GFX`, `DHT sensor library`, `ArduinoJson` |

---

## Destaques de Cada Projeto

### 01 — Semáforo Inteligente com Travessia de Pedestres
* Lógica não-bloqueante com `millis()`.
* Respeita o tempo mínimo de fluxo dos carros antes de abrir para o pedestre.
* Contagem regressiva no display OLED e bipes intermitentes (mais rápidos nos últimos 3 segundos).

### 02 — Luz Noturna Automática Inteligente
* Combina sensor de presença (PIR) e luminosidade (LDR) para acionar a iluminação apenas no escuro.
* Evita que a própria luz acionada engane o sensor LDR.
* Suporta LEDs RGB (catodo ou anodo comum) com ciclo de cores e módulo relé opcional para cargas de baixa tensão.

### 03 — Sintetizador / Piano de 6 Teclas
* Notas de **DÓ a LÁ** com seleção de 4 oitavas (3 a 6) em tempo real via potenciômetro.
* Implementação de **histerese** na leitura analógica para evitar oscilações entre oitavas.
* Exibe a nota, frequência em Hz e indicador gráfico de oitava no OLED.

### 04 — Tacômetro Óptico / Contador de RPM e Objetos
* Leitura de alta precisão usando **interrupção externa (`IRAM_ATTR`)** e seção crítica (`portMUX_TYPE`).
* Suavização exponencial da leitura de RPM.
* Botão com dupla função: clique curto alterna entre **RPM** e **Contador**; clique longo (1 s) zera a contagem.

### 05 — Minijogo Simon Says (Genius)
* Sequência aleatória via hardware (`esp_random()`) que acelera progressivamente a cada rodada.
* **Recorde persistente** salvo na memória não-volátil (NVS) usando `Preferences`.
* Atalho para zerar o recorde: segure os botões vermelho e azul por 2 segundos ao ligar.

### 06 — Estação Meteorológica IoT com Previsão do Tempo
* 5 telas navegáveis por botões: leituras atuais, 3 gráficos históricos (Temperatura, Umidade e Luz) e previsão do tempo da cidade via API **Open-Meteo**.
* Histórico de até 24 pontos configurável.
* Uso do pino `ADC1` (`GPIO34`) para leitura do LDR sem conflito com o Wi-Fi.

---

## Pré-requisitos e Instalação

1. **Arduino IDE** (versão 2.x recomendada).
2. **Suporte ao ESP32:** Adicione a URL da Espressif em *Arquivo > Preferências* e instale o pacote `esp32` (core 3.x) no *Gerenciador de Placas*.
3. **Placa selecionada:** `ESP32 Dev Module`.
4. **Bibliotecas (Gerenciador de Bibliotecas):**
   * `Adafruit SSD1306`
   * `Adafruit GFX Library`
   * `DHT sensor library` *(e `Adafruit Unified Sensor`, instalada junto)* — Projeto 06
   * `ArduinoJson` (v7.x) — Projeto 06

> **Dica de Segurança:** Os GPIOs do ESP32 operam em **3,3 V**. Nunca alimente módulos com saída digital/analógica (como LDR ou sensor IR) em 5 V caso o pino de sinal seja ligado diretamente ao ESP32.

---

## Estrutura Sugerida de Pastas

```text
esp32-projetos-praticos/
├── 01_semaforo_inteligente/
│   └── 01_semaforo_inteligente.ino
├── 02_luz_noturna_automatica/
│   └── 02_luz_noturna_automatica.ino
├── 03_piano_6_teclas/
│   └── 03_piano_6_teclas.ino
├── 04_tacometro_optico/
│   └── 04_tacometro_optico.ino
├── 05_simon_says_genius/
│   └── 05_simon_says_genius.ino
├── 06_estacao_meteorologica_iot/
│   └── 06_estacao_meteorologica_iot.ino
└── README.md
```

---

## Licença

Este projeto está sob a licença MIT. Sinta-se à vontade para estudar, modificar e compartilhar!