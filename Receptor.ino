#define RX_RTS 4   // Entrada: Lê o RTS do emissor
#define RX_CTS 5   // Saída: Clear to Send
#define RX_CLK 6   // Entrada: Lê o Clock do emissor
#define RX_DATA 13  // 7 Entrada: Lê os Dados

#define BAUD_SERIAL 9600

// Enum Máquina de Estados
enum EstadoRX {
  RX_OCIOSO,
  RX_RECEBENDO,
  RX_VALIDANDO
};

EstadoRX estadoReceptor = RX_OCIOSO; 

char rx_dadoRecebido = 0;
bool rx_bitParidade = 0;
int rx_bitsLidos = 0;
bool rx_ultimoEstadoClock = LOW;

// Calcula bit de paridade, igual no RX
bool bitParidade(char dado){

  int contagemUns = 0;
  for (int i = 0; i < 8; i++) {
    if (bitRead(dado, i) == 1) {
      contagemUns++;
    }
  }
  return (contagemUns % 2 != 0);
}

void setup(){

  Serial.begin(BAUD_SERIAL);
  
  pinMode(RX_RTS, INPUT);
  pinMode(RX_CTS, OUTPUT);
  pinMode(RX_CLK, INPUT);
  pinMode(RX_DATA, INPUT);
  
  digitalWrite(RX_CTS, LOW);

  Serial.println("Receptor Iniciado. Aguardando dados...");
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
        
        // Lê os dados na borda de subida do clock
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

        // Fim da transmissão detetado pela queda do RTS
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

void loop() {
  processaReceptor();
}
