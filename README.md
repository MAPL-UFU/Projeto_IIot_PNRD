# Projeto_IIot_PNRD — Sistema Distribuído de Separação IIoT com Redes de Petri e RFID

![Plataforma](https://img.shields.io/badge/Plataforma-ESP32%20(4x%20CLPIoT)-blue.svg)
![Framework](https://img.shields.io/badge/Framework-Arduino%20%7C%20PlatformIO-orange.svg)
![Protocolo](https://img.shields.io/badge/Protocolo-MQTT%20(Mosquitto)-brightgreen.svg)
![Modelagem](https://img.shields.io/badge/Modelagem-Rede%20de%20Petri%20(PNRD)%20%7C%20FSM-purple.svg)
![Supervisório](https://img.shields.io/badge/Supervis%C3%B3rio-Node--RED%20%7C%20App%20Android-red.svg)

Arquitetura descentralizada de controle e supervisão para Internet Industrial das Coisas (**IIoT**) desenvolvida sobre **4 CLPs didáticos baseados em ESP32 (`CLPIoT`)**. O sistema automatiza uma bancada eletropneumática de separação de peças integrando **Rede de Petri em RFID (`PNRD`)**, **Máquinas de Estados Finitos (`FSM`)**, mensageria *publish-subscribe* via **MQTT**, dashboard supervisório no **Node-RED** e aplicativo móvel **Android**.

---

## Sumário
* [Objetivo e Hardware da Bancada](#objetivo-e-hardware-da-bancada)
* [Gêmeo Digital em Rede de Petri e Rastreamento RFID (PNRD)](#gêmeo-digital-em-rede-de-petri-e-rastreamento-rfid-pnrd)
* [Arquitetura Distribuída e Tópicos MQTT](#arquitetura-distribuída-e-tópicos-mqtt)
* [Estratégias de Firmware e Controle](#estratégias-de-firmware-e-controle)
* [Matriz de Classificação das Peças](#matriz-de-classificação-das-peças)
* [Dashboard Supervisório e Aplicativo Android](#dashboard-supervisório-e-aplicativo-android)
* [Estrutura do Repositório](#estrutura-do-repositório)
* [Observações da Bancada Experimental](#observações-da-bancada-experimental)

---

## Objetivo e Hardware da Bancada

O sistema controla e supervisiona uma bancada eletropneumática de triagem composta por **3 atuadores pneumáticos** acionados por válvulas simples-solenoide (Cilindros A, B e C), uma rampa de rejeição e os seguintes dispositivos de campo:

* **Sensores Óticos (`F1`, `F2`, `F3`):** Detectam o porte físico da peça para classificar seu tamanho (Pequena, Média ou Grande).
* **Sensor Indutivo:** Identifica se o material da peça é metálico ou não-metálico.
* **Sensor Capacitivo:** Detecta a passagem da peça pelo final do conjunto de medição, concluindo a etapa de sensoriamento.
* **Chaves de Fim de Curso (`FC`):** Confirmam a queda da peça pela rampa até o respectivo magazine (ou rampa de rejeito), disparando a transição de estado da Rede de Petri.
* **Leitores/Gravadores NFC PN532 (HSU / UART2):** Realizam leitura e escrita de vetores de estado em registros MIME (`application/x-pnrid`) nas TAGs acopladas às peças.

---

## Gêmeo Digital em Rede de Petri e Rastreamento RFID (PNRD)

Em vez de depender de controle centralizado com *polling* contínuo, a planta é modelada como um **Gêmeo Digital em Rede de Petri** distribuído nas próprias peças por meio de **TAGs RFID (PNRD)**:

* **Armazenamento Descentralizado de Estado:** Cada peça carrega consigo um vetor de marcação de 5 posições $M \in \mathbb{Z}^5$ gravado diretamente na memória da sua TAG NFC.
* **Marcação Inicial ($P_0$):** Ao inserir uma nova peça na esteira, o `CLPIoT 1` inicializa sua TAG com o vetor:

```math
P_0 = \begin{bmatrix} 1 & 0 & 0 & 0 & 0 \end{bmatrix}
```

* **Matriz de Incidência ($A$):** As transições $T_1 \dots T_4$ representam o encaminhamento da peça para o Cilindro A, Cilindro B, Cilindro C ou Rampa de Rejeição:

```math
A = \begin{bmatrix}
-1 & 1 & 0 & 0 & 0 \\
-1 & 0 & 1 & 0 & 0 \\
-1 & 0 & 0 & 1 & 0 \\
-1 & 0 & 0 & 0 & 1
\end{bmatrix}
\begin{array}{l}
\leftarrow T_1\text{ (Cilindro A / CLPIoT 2)} \\
\leftarrow T_2\text{ (Cilindro B / CLPIoT 3)} \\
\leftarrow T_3\text{ (Cilindro C / CLPIoT 4)} \\
\leftarrow T_4\text{ (Rejeição / CLPIoT 1)}
\end{array}
```

* **Transição de Estados e Diagnóstico de Falhas:** Quando a chave fim de curso (`FC`) confirma a entrada da peça na rampa, o CLP responsável calcula $M_{k+1} = M_k + A_{T_i}$ e grava o novo vetor na TAG. Caso uma TAG chegue ao leitor com marcação divergente de $P_0$, o CLP bloqueia a operação, publica um alerta de `EXCEPTION` via MQTT e preserva o vetor incorreto na própria TAG para facilitar a investigação da causa raiz.

---

## Arquitetura Distribuída e Tópicos MQTT

O uso do protocolo **MQTT** (broker Eclipse Mosquitto) desacopla a comunicação entre os 4 controladores, reduzindo tráfego de rede, economizando processamento e eliminando a necessidade de sincronismo rígido entre os CLPs:

| Nó da Rede | Papel | Responsabilidades Principais |
| :--- | :--- | :--- |
| **`CLPIoT 1`** (Primário) | Sensoriamento e Rejeição | Formata e inicializa as TAGs NFC ($P_0$), aplica *debounce* nos sensores óticos/indutivo/capacitivo, classifica a peça e executa a transição de rejeição ($T_4 \rightarrow P_4$). |
| **`CLPIoT 2, 3 e 4`** (Secundários) | Atuação nos Magazines | Assinam os tópicos de pedidos (`Ped1`..`Ped3`), enfileiram requisições em memória FIFO, acionam os cilindros pneumáticos ($A, B, C$) e atualizam as TAGs ($P_1 \dots P_3$). |
| **Aplicativo Android** | IHM Móvel do Operador | Envia pedidos de peças para cada magazine e recebe notificações em tempo real de conclusão ou exceção. |
| **Node-RED + Mosquitto** | Broker e Supervisório | Hospeda o servidor MQTT e fornece interface gráfica para monitoramento de tópicos e injeção de testes. |

### Mapa de Tópicos MQTT

| Tópico | Fluxo | Formato do Payload | Descrição |
| :--- | :---: | :--- | :--- |
| `RFID1` | Pub (`CLPIoT 1`) / Sub (`CLPIoT 2..4`) | Bytes `int8_t[5]` e String `[1,0,0,0,0]` | Marcação inicial $P_0$, marcação de rejeito $P_4$ ou alerta `EXCEPTION`. |
| `RFID2..4` | Pub (`CLPIoT 2..4`) | Bytes `int8_t[5]` e String | Marcação atualizada $P_1 \dots P_3$ após triagem no cilindro, ou `EXCEPTION`. |
| `PTYPE` | Pub (`CLPIoT 1`) / Sub (`CLPIoT 2..4`) | String ASCII (`PM`, `MM`, `GM`, `PN`, `MN`, `GN`, `UK`) | Sigla da peça classificada ao final da etapa de sensoriamento. |
| `Ped1..3` | Pub (App / Node-RED) / Sub (`CLPIoT 2..4`) | String ASCII (`PM`, `MM`, etc.) | Pedidos de peças enviados para cada magazine. |
| `xc243/eventos` | Pub (`CLPIoT 1..4`) / Sub (App Android) | `SEPARATING`, `NO_ERROR`, `EXCEPTION` | Eventos de status operacional exibidos no aplicativo móvel. |

---

## Estratégias de Firmware e Controle

* **Abstração de Hardware (`Biblioteca CLP_IoT`):** Encapsula o controle do display LCD 16x2, acionamento dos 14 LEDs diagnósticos via registrador de deslocamento `SN74HC595` (`LED1`–`LED14`), mapeamento de entradas/saídas e operações NDEF/MIME no leitor NFC `PN532_HSU`.
* **Máquinas de Estados Finitos (`FSM`):**
  * *CLP Primário (`CLPIoT 1`):* Opera entre os estados `FSM_initialize` (gravação inicial da TAG via comando serial), `FSM_sensoring` (leitura com selo lógico e histerese de liberação após saída da peça) e `FSM_rejection` (atualização de estado $T_4$).
  * *CLPs Secundários (`CLPIoT 2..4`):* Alternam entre `FSM_waiting` (aguardando pedidos na fila) e `FSM_processing` (acionamento do cilindro pneumático correspondente e gravação na TAG após confirmação da chave `FC`).
* **Fila Dinâmica FIFO:** Os CLPs secundários implementam uma fila dinâmica alocada na *heap* (`RequestPush` e `RequestPop` utilizando `realloc` e `memmove`) para armazenar os pedidos recebidos em ordem **FIFO** (*First-In, First-Out*), evitando perda de requisições simultâneas.

---

## Matriz de Classificação das Peças

A classificação compara o vetor de 5 sensores selados `[F1, F2, F3, Indutivo, Capacitivo]` com a matriz `PartState[6][5]`:

| Sigla | Descrição da Peça | `F1` | `F2` | `F3` | Indutivo | Capacitivo |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: |
| **`PM`** | Pequena Metálica | `0` | `0` | `0` | `1` | `1` |
| **`MM`** | Média Metálica | `0` | `1` | `0` | `1` | `1` |
| **`GM`** | Grande Metálica | `0` | `1` | `1` | `1` | `1` |
| **`PN`** | Pequena Não-Metálica | `0` | `0` | `0` | `0` | `1` |
| **`MN`** | Média Não-Metálica | `0` | `1` | `0` | `0` | `1` |
| **`GN`** | Grande Não-Metálica | `0` | `1` | `1` | `0` | `1` |
| **`UK`** | Desconhecida / Não Reconhecida (Encaminhada para Rejeição) | — | — | — | — | — |

---

## Dashboard Supervisório e Aplicativo Android

* **Dashboard Node-RED:** Desenvolvido para auxiliar o comissionamento, simulação e depuração em bancada, permitindo visualizar em tempo real as marcações da Rede de Petri, o tipo de peça detectado e injetar comandos diretamente nos tópicos MQTT (rodando no mesmo servidor do broker Mosquitto).
* **Aplicativo Android:** Interface móvel utilizada para enviar pedidos de peças aos magazines (`Ped1`..`Ped3`) e acompanhar o status do processo (`SEPARATING`, `NO_ERROR` ou `EXCEPTION`).

---

## Estrutura do Repositório

```text
Projeto_IIot_PNRD/
├── CLP_Primario/              # Firmware do CLP 1 (Sensoriamento, Inicialização de TAG e Rejeição)
│   ├── include/
│   │   └── CLP_IoT.h          # Cabeçalho da biblioteca de hardware e driver NFC PN532
│   ├── src/
│   │   ├── CLP_IoT.cpp        # Implementação do registrador SN74HC595, LCD e NFC MIME
│   │   └── main.cpp           # FSM primária, debounce de sensores e lógica MQTT (P0/P4)
│   └── platformio.ini         # Configurações de compilação PlatformIO
├── CLP_Secundario/            # Firmware dos CLPs 2, 3 e 4 (Triagem por Cilindro e Fila FIFO)
│   ├── include/
│   │   └── CLP_IoT.h
│   ├── src/
│   │   ├── CLP_IoT.cpp
│   │   └── main.cpp           # FSM secundária, fila dinâmica FIFO e disparo das transições Ti
│   └── platformio.ini
├── LICENSE
└── README.md
```

---

## Observações da Bancada Experimental

* **Documentação Inline:** O funcionamento detalhado das rotinas de *debounce*, gerenciamento de memória dinâmica e máquinas de estados encontra-se comentado diretamente nos arquivos `src/main.cpp` e `src/CLP_IoT.cpp`.
* **Ajuste do Sensor Ótico `F1`:** Esta versão reflete as adaptações realizadas durante o último teste experimental em bancada. Como o sensor ótico `F1` permanecia acionado para peças de qualquer tamanho devido ao posicionamento físico na estrutura, seu sinal foi mascarado (`0`) na matriz `PartState[6][5]`, garantindo classificação confiável por meio de `F2`, `F3`, sensor indutivo e sensor capacitivo.
* **Configuração Antes da Gravação:** Antes de compilar e enviar o firmware para cada placa, configure o endereço `mqtt_server` e as credenciais de rede (`ewifi.setWiFi(...)`) em `src/main.cpp` para cada CLP, além de ajustar o índice `Transition_i` (`0`, `1` ou `2`) correspondente a cada controlador secundário.

---

## Aviso (Disclaimer)
Este `README.md` foi estruturado e revisado por Gemini a partir da documentação original e dos códigos-fonte do projeto.
