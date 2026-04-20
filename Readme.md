# Projeto de Comunicação Serial Síncrona

## Visão Geral
Este repositório contém a implementação de um protocolo de comunicação serial síncrona simplex entre dois microcontroladores Arduino Uno. O projeto foi desenvolvido para atender aos requisitos operacionais de estabelecimento de enlace, sincronização de clock, handshake e controle de erros na transmissão de caracteres ASCII.

## Interface Físico-Lógica
A interface de hardware foi projetada com quatro vias de sinalização dedicadas, além da referência comum de terra, caracterizando uma arquitetura de barramento Mestre-Escravo:

* **GND (Referência):** Conexão obrigatória entre os dois Arduinos para equalização de potencial e mitigação de ruído.
* **RTS (Request to Send):** Sinal de controle de fluxo originado no Emissor.
* **CTS (Clear to Send):** Sinal de confirmação originado no Receptor.
* **CLK (Clock):** Sinal de sincronização de tempo gerado exclusivamente pelo Emissor.
* **DATA (Dados):** Linha de transmissão do payload e do bit de controle.

## Decisões de Design de Software
A arquitetura de firmware foi estruturada para ser reativa a eventos de hardware e pinos, garantindo processamento previsível dos sinais.

### 1. Máquinas de Estado Finito (FSM)
Ambos os nós operam sob Máquinas de Estado Finito. A transição de estados é engatilhada pelas variações lógicas dos pinos de controle e timers, eliminando o uso de funções de atraso bloqueante e permitindo o livre processamento do microcontrolador entre os ciclos de clock.

```mermaid
stateDiagram-v2
    direction TB
    [*] --> TX_OCIOSO
    
    TX_OCIOSO --> TX_ESPERANDO_CTS : Serial.available() > 0<br/>(RTS = HIGH)
    
    TX_ESPERANDO_CTS --> TX_TRANSMITINDO : CTS == HIGH<br/>(Inicia Timer e Clock)
    
    TX_TRANSMITINDO --> TX_FINALIZANDO : Bits Enviados == 9<br/>(Para Timer, RTS = LOW)
    
    TX_FINALIZANDO --> TX_OCIOSO : CTS == LOW<br/>(Fim da Transação)
```

```mermaid
stateDiagram-v2
    direction TB
    [*] --> RX_OCIOSO
    
    RX_OCIOSO --> RX_RECEBENDO : RTS == HIGH<br/>(CTS = HIGH)
    
    RX_RECEBENDO --> RX_VALIDANDO : RTS == LOW<br/>(Fim da Sequência de Clock)
    
    RX_VALIDANDO --> RX_OCIOSO : Verifica Paridade<br/>Imprime no Serial<br/>(CTS = LOW)
```

### 2. Sincronização e Prevenção de Clock Drift
Para anular o risco de clock drift inerente a sistemas com múltiplos osciladores independentes, adotamos uma abordagem centralizada:
* **O Emissor (Mestre):** Utiliza interrupções de hardware via `Temporizador.h` (Timer1) para ditar a taxa de transmissão. A comutação da linha de dados ocorre sistematicamente na borda de descida do sinal de clock para garantir a estabilização elétrica.
* **O Receptor (Escravo):** Opera de forma passiva em relação ao tempo, sem alocação de timers. O processamento utiliza a técnica de Detecção de Borda (Edge Detection). O microcontrolador realiza a amostragem do pino de dados estritamente no momento em que detecta a transição do pino de clock para o nível lógico alto (borda de subida).

### 3. Tratamento de Desalinhamento (Bit Shift)
Um problema comum em transmissões síncronas de baixo nível é a perda de integridade do primeiro bit por atrasos de inicialização. O protocolo foi desenhado para expor o primeiro bit na linha de dados ao final do handshake, antecipando o acionamento do sinal de clock.

## Protocolo de Comunicação e Handshake
O controle de fluxo segue uma rotina determinística de 7 etapas:
1.  O Emissor, ao obter um dado no buffer, eleva o sinal RTS indicando intenção de envio.
2.  O Receptor reconhece o RTS e eleva o CTS, sinalizando buffer livre e prontidão de amostragem.
3.  O Emissor reconhece o CTS, estabiliza o primeiro bit e inicia o sinal de clock.
4.  A transmissão física ocorre de forma síncrona.
5.  Após o envio de 9 bits (8 bits de dados e 1 bit de paridade), o Emissor desativa o clock e baixa o sinal RTS, indicando o fim do quadro.
6.  O Receptor detecta a queda do RTS, realiza a verificação de integridade, repassa o dado ao monitor serial em caso de sucesso e baixa o CTS.
7.  O Emissor finaliza a transação com a queda do CTS, retornando ao estado ocioso.

## Controle de Erros
A integridade dos dados é aferida através de **Paridade Par**.
O Emissor processa o dado base e quantifica os bits de valor '1'. Um nono bit é anexado para assegurar que a soma final de bits '1' no pacote seja sempre um número par. O Receptor recalcula essa paridade no ato do recebimento. Divergências resultam no descarte do pacote e na emissão de um alerta de erro.

## Limitações Conhecidas
**Limitação da Paridade Simples:** O controle de erros atual é eficaz para corrupção de bits isolados (erros de números ímpares). Caso distúrbios elétricos severos ou interrupções físicas de cabo revertam um número par de bits simultaneamente, a validação de paridade matemática atestará falsamente a integridade do pacote.
