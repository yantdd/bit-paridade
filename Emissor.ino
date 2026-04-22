#include "Temporizador.h"

#define TX_RTS 8   // Saída: Request to Send
#define TX_CTS 9   // Entrada: Clear to Send
#define TX_CLK 10  // Saída: Clock gerado pelo Timer
#define TX_DATA 13 // 11 Saída: Linha de Dados

#define BAUD_RATE 1 //100 
#define HALF_BAUD 1000/(2*BAUD_RATE)

#define BAUD_SERIAL 9600


// Enum Máquina de Estados
enum EstadoTX {
  TX_OCIOSO,
  TX_ESPERANDO_CTS,
  TX_TRANSMITINDO,
  TX_FINALIZANDO
};

EstadoTX estadoEmissor = TX_OCIOSO; 

char tx_dadoAtual = 0;
bool tx_bitParidade = 0;
volatile int tx_bitsEnviados = 0; 
volatile bool tx_transmitindo = false;
volatile bool tx_estadoClock = LOW;

// Calcula bit de paridade (paridade par)
bool bitParidade(char dado){

  int contagemUns = 0;
  for (int i = 0; i < 8; i++) {
    if (bitRead(dado, i) == 1) {
      contagemUns++;
    }
  }
  return (contagemUns % 2 != 0);
}

// Interrupção do timer para gerar o Clock e enviar os dados
ISR(TIMER1_COMPA_vect){

  if (!tx_transmitindo) return;

  tx_estadoClock = !tx_estadoClock;
  digitalWrite(TX_CLK, tx_estadoClock);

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

void setup(){

  noInterrupts();
  Serial.begin(BAUD_SERIAL);
  
  pinMode(TX_RTS, OUTPUT);
  pinMode(TX_CTS, INPUT);
  pinMode(TX_CLK, OUTPUT);
  pinMode(TX_DATA, OUTPUT);
  
  digitalWrite(TX_RTS, LOW);
  digitalWrite(TX_CLK, LOW);
  digitalWrite(TX_DATA, LOW);

  configuraTemporizador(BAUD_RATE * 2); 
  interrupts();

  Serial.println("Emissor Iniciado. Digite um caractere no Serial Monitor:");
}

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
        
        // Coloca o primeiro bit na linha antes do clock subir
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

void loop() {
  processaEmissor();
}
