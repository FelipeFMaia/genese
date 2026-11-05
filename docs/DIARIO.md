# Diário de bordo do Gênese

Registro cronológico das **decisões, testes e resultados** do projeto: o que tentamos, o que deu errado, o que os dados mostraram e o que decidimos por causa disso. Serve de base para o relatório final, para a apresentação e para mostrar a evolução do trabalho ao grupo.

Cada entrada tem: **contexto → teste → resultado (com números) → decisão**.

## Glossário de nomes (para o grupo)

| Nome | O que é |
|---|---|
| `proto1` | Primeiro protótipo do **AG** (100 indivíduos, 40 gerações, 6 s por avaliação). Os replays mostram a linhagem: gerações 0, 10, 20, 30 e 39 |
| `zoo1` | Primeiro **zoológico** MAP-Elites (20 mil avaliações, 6 s, músculo ±20%) |
| `zooA20` / `zooA10` | **Rodada A**: zoológicos idênticos (6 mil avaliações, 20 s, mesma semente), com músculo **±20%** e **±10%** |
| "espécie XX,YY" | Casa do mapa MAP-Elites (20×20). **XX = tamanho** (cada coluna = 5% da grade ocupada) e **YY = % de músculo** (cada linha = 5%). Ex.: 09,16 = ocupa 45–50% da grade e tem 80–85% de músculo |

**Indivíduo inicial:** não é uma bola. É um genoma CPPN aleatório (as 5 entradas ligadas às 5 saídas com pesos sorteados, mais 0 a 3 nós ocultos). Ele gera formas variadas (blocos, cunhas, cascas, pedaços com buracos). No MAP-Elites, as primeiras 500 avaliações são aleatórias; daí em diante, cada nova criatura é mutação ou cruzamento de uma elite do mapa.

---

## 2026-11-04 — Escolha do tema e da arquitetura

- **Tema:** coevolução de corpo e controle de robôs moles de voxels 3D (estilo Xenobots), com um zoológico MAP-Elites e um site interativo. Também avaliamos sensores LoRa em São Carlos, ataques evolutivos a visão computacional, Lenia e circuitos quânticos. Esta opção venceu por combinar impacto visual, rigor científico e ligação direta com robótica.
- **Linguagem:** C++ com um só núcleo, compilado nativo (treino) e para WebAssembly (site). Python + site em JS foi descartado: a física teria de existir duas vezes, e criaturas treinadas num simulador andam diferente no outro.
- **Genoma:** CPPN-NEAT em vez de um gene por voxel. A codificação direta gera corpos ruidosos em 3D, como mostraram Cheney et al. (2013).
- **2D × 3D:** fomos direto ao 3D. A mesma CPPN serve para os dois, e o 2D fica como experimento de comparação.

## 2026-11-04 — Fase 1: motor de física (testes que mudaram o projeto)

| Problema encontrado | Como apareceu | Decisão |
|---|---|---|
| O XPBD com Gauss-Seidel cria uma "direção preferida" | Lagarta simétrica escorregava 86 cm para o lado; um trote de simetria 180° "andava" 0,76 m | Trocamos para **Jacobi** (independente de ordem) |
| A divisão do cubo em tetraedros é assimétrica | Sem a restrição de volume, a deriva era 0; com ela, 7 cm | Volume por **integração reduzida no centro**, que é simétrica |
| O Jacobi com média por contagem amolece demais | Ponte mole desabava (20 cm, contra 4 cm no GS) | Diagonal do passo implícito de Euler |
| O Jacobi ingênuo diverge com o volume | Explosão numérica | **Limite de Gershgorin** (convergência garantida) |
| Molas e volume em blocos separados "brigam" | Picos de 30 m/s com músculo encostado em osso | **Bloco único** |
| O quadrúpede de trote não andava | 0,000 m | Estava *certo*: um corpo com simetria de 180° não tem para onde ir. A marcha foi redesenhada (galope) |

- **Resultado:** 21 testes passando, com determinismo bit a bit entre níveis de otimização. Lagarta: 3,17 m; quadrúpede: 1,78 m; bloco de controle: 0,000 m (em 10 s).
- **Custo medido:** 5 a 10 vezes acima da estimativa inicial (10³ ≈ 5 mil avaliações/hora). Decisão: experimentos em 6³ e 8³, com a GPU como plano turbo.
- **Visual:** pele por subdivisão de Catmull-Clark, material de gelatina, bloom só nos músculos e grade procedural no chão.

## 2026-11-04 — Fase 2: primeira evolução

- **Artigo do professor lido** (Crocomo & Simões, *Predação artificial*): predação randômica (o pior é reiniciado) e predação por síntese (o pior recebe o valor mais comum de cada gene). No artigo, as duas juntas reduziram as gerações necessárias de 700 para 488. A adaptação para NEAT: entram os genes presentes na maioria da população, com o peso dado pela mediana.
- **Protótipo do AG** (100 indivíduos, 40 gerações, grade 6³): o melhor foi de 2,4 m para **6,3 m em 6 s**, cerca de 3,4 vezes mais rápido que a lagarta feita à mão.
- **Observação:** sem custo energético, os melhores corpos são 100% músculo. No modelo, o músculo é "de graça".
- **Primeiro zoológico (zoo1)**: 20 mil avaliações, 22 min, 395 de 400 casas ocupadas.

## 2026-11-04 — Crítica do zoológico (observação do Felipe)

> "Algumas andaram 30 m e ficaram a 7 m do ponto inicial: ficaram doidonas, pulando, andando em círculo."

- **Teste:** criamos métricas de comportamento: caminho percorrido, **retidão** (deslocamento ÷ caminho), **% do tempo no ar**, **rotação líquida** (em janelas de 0,5 s) e **% do tempo capotado**, além do **trabalho muscular** e do **custo de transporte**.
  - A primeira versão da rotação somava as oscilações da marcha, e a lagarta "girava" 260°. Corrigida com janelas de 0,5 s, a lagarta dá 4°.
- **Resultado:** 80% do zoológico é rolador ou capotador. Só 58 elites são terrestres. 143 elites têm retidão abaixo de 0,5.
- **Diagnóstico:** o critério de seleção recompensava capotar; os músculos estão fortes demais (custo de transporte de 6 a 80, contra 0,1 a 1 em animais reais); a grade 6³ é grossa demais (CPPNs com 1,9 nós ocultos em média).

## 2026-11-04 — Quanto tempo simular cada criatura?

- **Teste:** reavaliamos as 395 elites em 6, 10, 15, 20, 30 e 40 s.
- **Resultado:** o ranking **não estabiliza**. Dos 20 melhores em 6 s, só 1 continua no top 20 em 40 s (Spearman de 0,23). Até as terrestres perdem 80% da velocidade em 40 s, e a retidão delas cai de 0,78 para 0,17: **andam em círculos**, porque o corpo levemente assimétrico vai virando aos poucos. Só os 4 saltadores mantêm o rumo, e o melhor em 40 s é um deles (18,1 m, retidão 0,83).
- **Decisões:**
  1. Avaliar por **20 s** na evolução, para que quem anda em círculos pare de ganhar. O custo sobe cerca de 3 vezes.
  2. **Simetria bilateral:** *medir* um índice de simetria em todas as criaturas (para ver se ela surge sozinha) e testar a simetria *imposta* (entrada |z| na CPPN) só como braço de comparação. Por decisão do Felipe, não queremos "hardcodar".
  3. Eixos de **comportamento** no MAP-Elites, para garantir casas próprias a terrestres, saltadores e roladores.
  4. Mais adiante: estudo de **resolução**, para saber se a grade permite formas realistas (como uma lagarta de verdade).

## 2026-11-04 — Rodada A: força do músculo (±20% × ±10%)

- **Teste:** dois zoológicos idênticos (6³, 6 mil avaliações, **20 s** por avaliação, semente 1), variando só a amplitude do músculo. Cada um levou cerca de 31 min.
- **Resultado:**

| | zooA20 (±20%) | zooA10 (±10%) |
|---|---|---|
| Terrestres / roladores | 39% / 60% | **70% / 28%** |
| Tempo no ar (mediana) | 11% | 0% |
| Melhor criatura (20 s) | **12,1 m** | 6,6 m |
| QD-score | **1204** | 658 |
| Custo de transporte (mediana) | 27,9 | **18,6** |
| Retidão (mediana) | 0,39 | 0,40 |
| Simetria bilateral (mediana) | 0,68 | 0,69 |
| **Robustez:** elites com o mesmo resultado após arredondar os pesos em 10⁻⁶ | 36% | **65%** |
| Elites que mudaram mais de 25% com esse arredondamento | 96 | **23** |

- **Leituras:**
  1. A **duração** sozinha já ajudou: com ±20%, os terrestres subiram de 15% (zoo1, 6 s) para 39% (zooA20, 20 s). O orçamento também mudou (20 mil → 6 mil avaliações), então o efeito não está isolado.
  2. Com o músculo **fraco**, a maioria vira terrestre, a física fica **muito mais previsível** (correlação de 0,96 contra 0,73) e o gasto cai, mas as criaturas ficam cerca de 2× mais lentas.
  3. A **retidão continua baixa** (0,4) nos dois: andar em círculos não depende da força do músculo, e sim da assimetria do corpo e da falta de pressão para manter o rumo.
  4. A simetria mediana (0,69) é muito maior que a de voxels aleatórios (0,23). Mas uma CPPN simples já tende a gerar corpos simétricos, então afirmar que "a simetria surgiu" exige comparar com corpos de CPPNs aleatórias. Fica como controle pendente.
- **Bug encontrado:** o genoma era salvo com 6 casas decimais. Em dinâmica caótica, a reavaliação dava outro resultado. Agora usamos 17 dígitos (ida e volta exata), com um teste novo.

## 2026-11-04 — O que os artigos fizeram (decisão sobre "não enviesar")

Pergunta do Felipe: como medir a marcha sem enviesar demais o ecossistema? E se a força do músculo variar entre espécies, com umas fortes e outras fracas, "como uma lagarta"?

- **[Mouret & Clune 2015](https://arxiv.org/pdf/1504.04909v1.pdf)** (MAP-Elites, experimento com robôs moles de voxels 10³ e CPPN-NEAT): nota = **só a distância em 10 s**; eixos = % de osso × % da grade ocupada; mapa de 128×128. Eles citam "energia por metro" como exemplo de eixo.
- **[Cully et al. 2015, *Nature*](https://arxiv.org/pdf/1407.3501)** (robôs que se adaptam como animais): eixo = **duty factor** (fração do tempo em que cada pata toca o chão); nota = **só a distância**. Com outros eixos, os resultados foram "qualitativamente inalterados".
- **Lição adotada:** a nota continua pura (distância). As características de comportamento vão para os **eixos do mapa**, que criam prateleiras separadas sem dizer qual tipo é melhor. Métrica na nota enviesa; métrica no eixo só organiza.
- **Ideia do Felipe incorporada:** a força do músculo vira **gene** (de 5% a 25%). Como "força grátis sempre ganha", ela entra como **eixo do mapa**, garantindo prateleiras para espécies fracas e estáveis (tipo lagarta) e para espécies fortes e explosivas.
- **Métrica nova, "pés no chão":** a média de regiões separadas do corpo tocando o chão. É a adaptação do duty factor para corpos sem patas definidas. Validação: bloco = 1,00; lagarta = 1,96 (apoia frente e traseira, como uma lagarta-mede-palmo); quadrúpede = 2,48.
- **Observação do Felipe que mudou a recomendação:** a criatura mais rápida da rodada A (±20%) era a que mais parecia um animal (com "um pé da frente que finca"). Nenhuma métrica media isso. A robustez (nota com várias tentativas) fica como próximo passo, em vez de enfraquecer todos os músculos.

## 2026-11-04 — Rodada B (configuração)

- Zoológico `zooB`: 6³, 6 mil avaliações, 20 s, semente 1 (igual à rodada A). Força do músculo **evoluída**; eixos = **força × pés no chão** (20×20).
- A comparar com zooA20/zooA10: diversidade de estratégias, retidão, robustez e as criaturas no visualizador.

## 2026-11-04 — Rodada B (resultado)

| | zooA20 (±20% fixo) | zooA10 (±10% fixo) | **zooB (força evoluída, eixos de marcha)** |
|---|---|---|---|
| Casas ocupadas | 394 | 394 | 369 |
| QD-score | 1204 | 658 | **1255** |
| Distância mediana (20 s) | 2,74 m | 1,55 m | **3,16 m** |
| Melhor | 12,1 m | 6,6 m | 11,4 m |
| Retidão mediana | 0,39 | 0,40 | **0,48** |
| Simetria mediana | 0,68 | 0,69 | **0,79** |
| Terrestres / saltadores / roladores | 39 / 2 / 60% | 70 / 2 / 28% | 43 / 4 / 52% |

- **Leituras:**
  1. Os eixos de marcha **funcionaram**: o eixo "pés" ficou ocupado de 0 a 4 pés, e o eixo "força", de 5% a 25%. Saltadores (16), rastejadores de 1 pé (80), bípedes (100) e multípedes (158) convivem no mesmo mapa.
  2. **A previsão do Felipe se confirmou:** com força fraca (5–10%), só 3% capotam, e as espécies são quase todas terrestres e estáveis. Com força alta, mais da metade rola.
  3. O zoológico ficou **melhor no geral** (maior distância mediana e maior QD-score), além de mais reto e mais simétrico. Só com 1 semente, então isso ainda não é estatística.
  4. O wall-clock subiu 30% (41 min) por causa da métrica de pés.
- **Destaques (replays):** `zooB_c02_17`, força 8%, 3,5 pés, **retidão 0,91**, 9,1 m: um multípede fraco e muito reto. `zooB_c17_04`, força 22%, 0,9 pé, retidão 0,84, sem capotar, 10,8 m: um corredor forte. `zooB_c12_09`, força 17%, cerca de 2 pés, retidão 0,83, 7,9 m: um bípede. `zooB_c10_01`, força 16%, 68% no ar, 11,4 m: o mais rápido, saltador e capotador.
- **Reprodução exata confirmada:** reavaliações deram o mesmo resultado do arquivo (pesos salvos com 17 dígitos).
- **Limitação conhecida:** o "capotado" confunde "tombou uma vez e andou de lado" com "rola sem parar" (43% dos multípedes aparecem como capotados).

## 2026-11-04/05 — "Os formatos estão horríveis" (crítica do Felipe)

> "Esses formatos estão horríveis... Não tem nenhum se diferenciando muito ou criando estruturas diferentes."

- **Erro assumido:** toda a Fase 2 foi rodada em 6³ sem consulta, contrariando o pedido inicial de não simplificar o tamanho dos bichos. A regra daqui em diante: nenhuma redução de fidelidade sem aprovação.
- **Galeria de corpos** (`/gallery/`, CPPNs aleatórias, sem física): mesmo em 10³ e 14³ e com redes de 6 a 10 nós, saem cunhas, caixas e escadas. Três defeitos foram corrigidos: (1) |x| e x² só positivas geravam cubos maciços; (2) ligações diretas fortes faziam a CPPN agir como um plano; (3) as paredes da grade fatiam o corpo (opção `centerFalloff`). Com as correções, as formas ficam arredondadas, mas ainda sem membros.
- **Teste do gerador:** a esfera feita à mão saiu perfeita, e as "contas" (seno de z) saíram corretas. O gerador **não tem bug**.
- **Comparação com o evosoro** (código do laboratório dos Xenobots): 5 diferenças de receita, entre elas **minimizar o número de voxels como segundo objetivo** ("promover morfologias não triviais") e **mutar até o corpo mudar**. Detalhes em `docs/PASSAGEM_DE_BASTAO.md` §5.4.
- **Proposta pendente de aprovação:** "modo laboratório" (reproduzir a receita do evosoro) em 10³, numa rodada noturna. Expectativa honesta: blobs com protuberâncias tipo perna. Para bichos com membros, o caminho é o híbrido estilo Karl Sims.

## Planos futuros registrados

- **Fase 3:** sentidos (cérebro de nível 2), **corridas** em pistas com rampas, curvas e obstáculos, e a **Arena** (sumô entre criaturas, coevolução com placar Elo e torneio do zoológico). Ideia do Felipe.
- Experimento "custo energético × distância pura" (rodada D).
