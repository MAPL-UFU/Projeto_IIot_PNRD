# Projeto_IIot_PNRD
Projeto de IIoT usando Rede de Petri (PNRD), TAGs RFID, comunicação via MQTT, distribuição do sistema em 4 CLPs baseados em ESP32 e comunicação com um aplicativo Android para controle e monitoramento.
# Objetivo
O sistema tem a finalidade de controlar e supervisionar uma bancada eletropneumática de separação de peças, utilizando 3 atuadores pneumáticos controlados por válvulas simples-solenoide e os seguintes sensores:
* F1, F2 e F3: Sensores óticos que determinam o tamanho da peça;
* Sensor Indutivo: Determina se é metálica ou não-metálica;
* Sensor Capacitivo: Usado para identificar a passagem por todos os sensores e concluir a etapa de "sensoriamento";
* Chaves de Fim de Curso: Permite identificar a passagem da peça pela rampa até o seu magazine.
# Uso da Rede de Petri e TAGs RFID
O sistema usa um gêmeo digital da bancada modelado por rede de Petri para permitir o funcionamento automático do sistema em lógica distribuída (descentralizada) e usa TAGs RFID acopladas às peças para registrar o vetor de estado dentro da rede.
Em outras palavras, cada peça carrega consigo o registro de onde está no processo descrito pela matriz de incidência da rede de Petri, e o sistema processa as etapas com base no estado de cada peça.
Uma das principais vantagens dessa abordagem é o registro de erros na própria TAG da peça por meio de seu vetor de estados, permitindo investigar as causas com maior facilidade quando uma exceção é detectada pelo sistema.
# Comunicação Via Protocolo MQTT
Por se tratar de um sistema distribuído, um protocolo que utiliza o método publish-subscribe permite a transferência de informações por todos os integrantes (CLPs) já organizada em tópicos, fornecendo organização de dados de forma intrínseca e atualizações somente quando há envio de informação nova.
Além de facilitar o projeto e implementação do sistema, há economia de processamento, trafego de dados e também a melhora da robustez, já que não há dependência de sincronismos e manutenção de comunicação constante entre os 4 CLPs.
# Distribuição de Responsabilidades
O CLP 1 é responsável pela inicialização das TAGs quando há inclusão de uma peça nova na esteira, sensoriamento e identificação das peças, e controle da rampa de rejeição.
Já os CLPs 2, 3 e 4, são responsáveis por processar os pedidos de cada um dos magazines/rampas de sua responsabilidade, acionando o atuador assim que há uma peça equivalente ao seu último pedido.
O aplicativo é responsável por monitorar o sistema e, principalmente, enviar os pedidos para cada magazine.
# Estratégia de Programação
Em ambos os códigos (primário e secundário), foram utilizadas máquinas de estados finitos para implementar regimes de funcionamento bem definidos.
Nos CLPs secundários, responsáveis por receber e processar os pedidos, foi utilizada uma estratégia de fila com alocação dinâmica de memória, com ordenação FIFO (first in first out), para armazenar os pedidos do magazine.
# Dashboard Supervisório
Para auxiliar no desenvolvimento, simulação e depuração do sistema, foi desenvolvido um dashboard com o Node-RED para monitorar e injetar dados nos tópicos.
O broker Mosquitto também roda no mesmo servidor.
# Observações
* O funcionamento detalhado do sistema pode ser compreendido pelos comentários inclusos no próprio código.
* A versão contida neste repositório contém alterações realizadas no último teste em bancada que diferem da concepção inicial do projeto, mas foram necessárias devido ás ligações do hardware à bancada experimental. A principal delas é a inutilização do sensor F1 (identifica peças pequenas) porque é acionado para todas as peças.
