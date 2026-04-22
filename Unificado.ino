#include "Temporizador.h"

// Pinos do Emissor (TX)
#define TX_RTS 8   
#define TX_CTS 9   
#define TX_CLK 10  
#define TX_DATA 13 //11 

// Pinos do Receptor (RX)
#define RX_RTS 4   
#define RX_CTS 5   
#define RX_CLK 6   
#define RX_DATA 13 //7  

// Configurações de velocidade
#define BAUD_RATE 1 //100 
#define HALF_BAUD 1000/(2*BAUD_RATE)

#define BAUD_SERIAL 9600


// Enums das Máquinas de Estado
enum EstadoTX {
  TX_OCIOSO,
  TX_ESPERANDO_CTS,
  TX_TRANSMITINDO,
  TX_FINALIZANDO
};

enum EstadoRX {
  RX_OCIOSO,
  RX_RECEBENDO,
  RX_VALIDANDO
};

// Var globais de estado e dados
EstadoTX estadoEmissor = TX_OCIOSO; 
EstadoRX estadoReceptor = RX_OCIOSO;

// Variáveis do Emissor
char tx_dadoAtual = 0;
bool tx_bitParidade = 0;
volatile int tx_bitsEnviados = 0; 
volatile bool tx_transmitindo = false;
volatile bool tx_estadoClock = LOW;

// Variáveis do Receptor
char rx_dadoRecebido = 0;
bool rx_bitParidade = 0;
int rx_bitsLidos = 0;
bool rx_ultimoEstadoClock = LOW;



// Calcula bit de paridade - Retorna 1 se a qtd de bits 1 for ímpar (Paridade Par)
bool bitParidade(char dado){
  int contagemUns = 0;
  for (int i = 0; i < 8; i++) {
    if (bitRead(dado, i) == 1) {
      contagemUns++;
    }
  }
  return (contagemUns % 2 != 0);
}

// Rotina de interrupcao do timer1
ISR(TIMER1_COMPA_vect){
  if (!tx_transmitindo) return;

  tx_estadoClock = !tx_estadoClock;
  digitalWrite(TX_CLK, tx_estadoClock);

  // Na borda de descida, preparamos o bit para leitura na próxima subida
  if (tx_estadoClock == LOW) {
    if (tx_bitsEnviados < 8) {
      bool bitParaEnviar = bitRead(tx_dadoAtual, tx_bitsEnviados);
      digitalWrite(TX_DATA, bitParaEnviar);
    } else if (tx_bitsEnviados == 8) {
      digitalWrite(TX_DATA, tx_bitParidade);
    } else {
      tx_transmitindo = false; 
    }
    tx_bitsEnviados++;
  }
}

// SETUP INICIAL
void setup(){
  noInterrupts();
  Serial.begin(BAUD_SERIAL);
  
  // Inicializa TX
  pinMode(TX_RTS, OUTPUT);
  pinMode(TX_CTS, INPUT);
  pinMode(TX_CLK, OUTPUT);
  pinMode(TX_DATA, OUTPUT);
  
  // Inicializa RX
  pinMode(RX_RTS, INPUT);
  pinMode(RX_CTS, OUTPUT);
  pinMode(RX_CLK, INPUT);
  pinMode(RX_DATA, INPUT);
  
  // Estados Iniciais Fisicos
  digitalWrite(TX_RTS, LOW);
  digitalWrite(TX_CLK, LOW);
  digitalWrite(TX_DATA, LOW);
  digitalWrite(RX_CTS, LOW);

  // Configura timer (multiplicado por 2 para subir e descer o clock no ciclo)
  configuraTemporizador(BAUD_RATE * 2); 
  
  interrupts();

  Serial.println("Sistema iniciado. Digite um caractere:");
}

// Lógica das Máquinas de Estado
void processaEmissor() {
  switch (estadoEmissor) {

    case TX_OCIOSO:
      if (Serial.available() > 0) {
        tx_dadoAtual = Serial.read();
        tx_bitParidade = bitParidade(tx_dadoAtual);
        tx_bitsEnviados = 0;
        digitalWrite(TX_RTS, HIGH); 
        estadoEmissor = TX_ESPERANDO_CTS;
      }
      break;

    case TX_ESPERANDO_CTS:
      if (digitalRead(TX_CTS) == HIGH) { 
        tx_transmitindo = true;
        
        // Evita desalinhamento preparando o primeiro bit antecipadamente
        bool bitParaEnviar = bitRead(tx_dadoAtual, 0);
        digitalWrite(TX_DATA, bitParaEnviar);
        tx_bitsEnviados = 1;
        
        iniciaTemporizador(); 
        estadoEmissor = TX_TRANSMITINDO;
      }
      break;

    case TX_TRANSMITINDO:
      if (!tx_transmitindo) {
        paraTemporizador(); 
        digitalWrite(TX_CLK, LOW);
        digitalWrite(TX_RTS, LOW);  
        estadoEmissor = TX_FINALIZANDO;
      }
      break;

    case TX_FINALIZANDO:
      if (digitalRead(TX_CTS) == LOW) { 
        estadoEmissor = TX_OCIOSO; 
      }
      break;
  }
}

void processaReceptor() {
  switch (estadoReceptor) {
    case RX_OCIOSO:
      if (digitalRead(RX_RTS) == HIGH) { 
        digitalWrite(RX_CTS, HIGH); 
        rx_bitsLidos = 0;
        rx_dadoRecebido = 0;
        rx_ultimoEstadoClock = LOW;
        estadoReceptor = RX_RECEBENDO;
      }
      break;

    case RX_RECEBENDO:
      {
        bool estadoClockAtual = digitalRead(RX_CLK);
        
        // Gatilho na borda de subida
        if (estadoClockAtual == HIGH && rx_ultimoEstadoClock == LOW) {
          bool bitLido = digitalRead(RX_DATA);
          
          if (rx_bitsLidos < 8) {
            bitWrite(rx_dadoRecebido, rx_bitsLidos, bitLido);
          } else if (rx_bitsLidos == 8) {
            rx_bitParidade = bitLido;
          }
          rx_bitsLidos++;
        }
        rx_ultimoEstadoClock = estadoClockAtual;

        // Fim da transmissão
        if (digitalRead(RX_RTS) == LOW) {
          estadoReceptor = RX_VALIDANDO;
        }
      }
      break;

    case RX_VALIDANDO:
      bool paridadeEsperada = bitParidade(rx_dadoRecebido);
      
      if (paridadeEsperada == rx_bitParidade) {
        Serial.print("Recebido com sucesso: ");
        Serial.println((char)rx_dadoRecebido);
      } else {
        Serial.println("Erro de Paridade!");
      }
      
      digitalWrite(RX_CTS, LOW); 
      estadoReceptor = RX_OCIOSO;
      break;
  }
}

//Loop principal
void loop() {
  processaEmissor();
  processaReceptor();
}
