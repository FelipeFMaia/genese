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

## 2026-11-05 — Estudo do evosoro e dos artigos de Cheney (antes de implementar)

- **Contexto:** antes de gastar dias no "modo laboratório", o Felipe pediu um estudo cuidadoso. Li por inteiro o código do evosoro e o dos Xenobots (PNAS 2020), além de Cheney 2013 e Cheney 2018. Detalhes em [`docs/ESTUDO_EVOSORO.md`](ESTUDO_EVOSORO.md).
- **Erros corrigidos na passagem de bastão:** as entradas do evosoro estão em [−1, 1] (iguais às nossas); a mutação pesada só acontece no nascimento (na evolução, é 1 mutação por filho, repetida até o corpo mudar); faltava o piso de tamanho (≥ 30% da grade).
- **Achados principais:**
  1. **Orçamento:** Cheney 2013 obteve as formas "animais" em 10³ com ~30 mil avaliações por rodada (35 rodadas); Cheney 2018 e os Xenobots usam de 100 a 125 mil. O `zooB` teve 6 mil, em 6³.
  2. **Cheney 2018 descreve o nosso problema:** mudar o corpo quase sempre piora no curto prazo, porque o ritmo foi ajustado ao corpo antigo. Sem proteção, as mudanças grandes de corpo somem depois da geração 50. Com corpo e controle em CPPNs separadas e a idade zerada a cada mudança de corpo, a distância quase dobra em 10³ (60,7 contra 32,6 voxels, p = 1,2·10⁻⁴).
  3. **Custos mudam o tipo de bicho** (Cheney 2013): com custo de voxels, músculo ou ligações, surgem categorias (Jitter, Jumper, Wings) que não aparecem sem custo, com desempenho parecido.
  4. **Física:** a nossa está na mesma ordem de grandeza do Voxelyze, mas o músculo é mais forte (±20% linear contra no máximo ±14% na literatura) e o osso é muito mais mole (3× contra 100×). O galope "de cavalo" do Cheney usa osso nas pernas.
  5. **O conjunto de ativações da CPPN provavelmente não é decisivo** (Cheney 2013 usou outro e funcionou).
- **Proposta (aguardando aprovação):** (1) medir quantas mutações não mudam o corpo; (2) mutação até o corpo mudar + piso de tamanho; (3) corpo e ritmo separados + proteção da inovação morfológica, com um teste curto em 10³; (4) rodada noturna em 10³ com ~30 mil avaliações.

## 2026-11-05 — Passo 1: o que uma mutação faz com o corpo?

- **Teste:** nova ferramenta `genese-mutstats` (só a CPPN, sem física, 13 s). Para 200 pais aleatórios e 368 elites do `zooB`, gera 20 filhos por pai e compara o corpo do filho com o do pai em 10³. "Quanto mudou" = células que mudaram de material ÷ células ocupadas no pai ou no filho.
- **Resultado (10³, elites do zooB como pais):**

| Mutação | Inválido | Clone exato | Só o ritmo mudou | Corpo mudou | Mudança típica do corpo | Filhos com > 20% do corpo mudado |
|---|---|---|---|---|---|---|
| **Atual** (todas as chances juntas) | 3% | **11%** | 7% | 78% | **38%** | **78%** |
| Só "perturbar todos os pesos" | 4% | 0% | 1% | 96% | 39% | 80% |
| Só ligação nova / nó novo / ativação | ~0,5% | 38–47% | 11–19% | 40–43% | 5–8% | 24–32% |
| **UM peso só** (como o evosoro) | 0,1% | **32%** | 19% | 48% | **2,8%** | **9%** |

  Com pais aleatórios e em 6³, os números são parecidos.
- **Leituras:**
  1. Os **clones** existem (11% das avaliações hoje são desperdício puro), mas **não são o maior problema**.
  2. **A nossa mutação é uma marreta.** Em 80% dos filhos, todos os pesos da rede são perturbados ao mesmo tempo, e o filho fica com cerca de 40% do corpo diferente do pai. Quase 4 de cada 5 filhos mudam mais de 20% do corpo, o limite que Cheney 2018 usa para "mudança grande de morfologia". **O filho mal se parece com o pai**: a herança é fraca e a evolução do corpo fica perto de um sorteio. Isso combina com as formas que não se refinam.
  3. A mutação do evosoro (um peso por vez) faz **mudanças pequenas** (mediana de 3%) e preserva a herança. Em compensação, gera **muitos clones** (32% com pais evoluídos). Por isso o evosoro precisa do "repetir até o corpo mudar": **as duas peças andam juntas**.
  4. **Tamanho:** 9 a 14% dos corpos têm menos de 25% da grade. Por outro lado, 10% dos corpos aleatórios ocupam quase a grade inteira (um cubo).
- **Proposta (aguardando aprovação):** trocar a mutação atual pela do evosoro (uma mutação pequena por filho, repetida até o corpo ou o ritmo mudar), com piso de tamanho.

## 2026-11-05 — Passo 2: mutação estilo evosoro + piso de tamanho (aprovado e implementado)

- **O que mudou** (`core/genome/cppn.*`, `neat.cpp`, `map_elites.cpp`):
  1. **Estilo `small` (novo padrão):** cada filho recebe **uma** mutação, com o tipo sorteado com chances iguais: mudar **um** peso (σ = 0,5), ligação nova, nó novo, trocar a função de um nó oculto, ligar ou desligar uma ligação, frequência ou força. Se o filho sair **clone** (mesmo corpo, mesmas fases, mesmos genes globais) ou **inviável**, desfaz e tenta de novo, até 1.500 vezes. Só a CPPN é recalculada (microssegundos); a simulação roda uma vez só.
  2. **Piso de tamanho:** `BodySpec::minFill = 0,25` (corpo com menos de 25% da grade é inválido). Opção `--min-fill`.
  3. **Genomas aleatórios nascem sempre viáveis:** sorteio repetido, como o `add_random_individual` do evosoro.
  4. Filhos de **cruzamento** também recebem uma mutação pequena garantida.
  5. **Mutação variável** (operador da disciplina): no estilo novo, o fator vira o **número de mutações seguidas** por filho (1 a 4), como o `num_consecutive_mutations` do evosoro.
  6. O estilo antigo continua disponível: `--mutation classic` (o que as rodadas A e B usaram).
  7. `inspect` e `gallery` rodam **sem piso**, para não apagar elites de arquivos antigos.
- **Medição** (`genese-mutstats`, 10³, elites do zooB como pais):

| | Antiga (classic) | **Nova (small)** |
|---|---|---|
| Clones (simulação desperdiçada) | 11% | **0%** |
| Inválidos | 3,5% | **0%** |
| Só o ritmo mudou | 8% | 53% |
| Corpo mudou | 78% | 47% |
| Mudança típica do corpo (quando muda) | 38% | **9%** |
| Filhos com mais de 20% do corpo mudado (de todos os filhos) | **61%** | **17%** |
| Tentativas por filho | 1 | mediana 1, p90 4, máximo 610 |

- **Leituras:**
  1. Acabou o desperdício (zero clones e zero inválidos) e a herança voltou: a maioria das mudanças de corpo é pequena, mas ainda há ~17% de "saltos" grandes, o que é bom para explorar.
  2. **Metade dos filhos muda só o ritmo** (frequência, força ou fase dos músculos). É parecido com Cheney 2018, que reparte meio a meio entre corpo e controle e não viu efeito dessa proporção sem proteção. Fica em observação. Se o corpo evoluir devagar demais, dá para dar mais peso às mutações de corpo.
  3. Os saltos grandes vêm sobretudo das mutações estruturais (nó novo, trocar função, ligar/desligar), que mudam 20% do corpo ou mais em 25–32% dos casos.
- **Verificação:** teste novo `[12]` (300 filhos em linhagem, 8³: 0 clones, 0 inviáveis, reproduzível pela semente). **34 verificações, 0 falhas.** Teste de fumaça do `zoo` e do `evolve` (6³, orçamento mínimo, só para ver se nada quebra): OK.

## 2026-11-05 — Passo 3: teste do osso (rigidez × custo)

- **Hipótese (antes de medir):** com 1 iteração de Jacobi por sub-passo, cada ponto corrige só uma fração do erro, e a rigidez efetiva de qualquer material fica limitada a ~massa/h². O osso "bate num teto". Previsão: dobrar os sub-passos sobe o teto até ~4×, com custo 2×.
- **Teste:** `genese-bonetest`. Ponte de 12 voxels de vão sobre 2 pilares, toda mole ou toda de osso. Flecha = quanto o meio do vão desce (média entre 5 e 6 s). Referência ("verdade") = 400 sub-passos × 20 iterações. Custo = 20 s simulados de um corpo aleatório 10³, 1 thread. Também implementado: `SimParams::jacobiIterations` (várias iterações por sub-passo, com o termo inercial; com 1 iteração, o código é idêntico ao antigo, e os 34 testes passam).
- **Resultado:**

| Solver | Flecha mole | Flecha osso | Osso é X× mais duro | Custo |
|---|---|---|---|---|
| **Verdade** (400 × 20) | 4,64 cm | 0,11 cm | **43×** | — |
| **Atual** (20 sub × 1 it, ω = 1,5) | 4,86 cm | 0,96 cm | **5×** | 1× (6,7 s) |
| 40 × 1, ω = 1,5 | 3,43 cm (duro demais) | 0,29 cm | 12× | 2× |
| 40 × 1, ω = 1,0 | 5,45 cm | 0,43 cm | 12× | 2× |
| **40 × 2, ω = 1,0** | **4,70 cm** | 0,25 cm | **19×** | ~3,2× |
| **80 × 1, ω = 1,0** | **4,82 cm** | 0,19 cm | **25×** | 4× |
| 20 × 4, ω = 1,5 | 4,64 cm | 0,28 cm | 17× | 2,8× |
| 40 × 4, ω = 1,5 | 4,68 cm | 0,13 cm | 37× | 5,7× |
| 160 × 1, ω = 1,5 | 2,97 cm (duro demais) | 0,09 cm | 35× | 8× |

- **Leituras:**
  1. **A hipótese se confirmou.** Hoje o osso cede **9× mais** do que deveria (0,96 contra 0,11 cm). Dobrar os sub-passos endureceu o osso 3,3× (de 20 para 40) e 2,2× (de 40 para 80), aproximando-se da verdade.
  2. **O mole de hoje está "certo" por coincidência.** O teto amolece e a sobre-relaxação ω = 1,5 endurece (com 1 iteração, multiplica a força por 1,5). Os dois erros se cancelam em 20 sub-passos. Prova: com 80 ou 160 sub-passos e ω = 1,5, o mole fica 1,5× duro demais (3,0 contra 4,6 cm); com ω = 1,0, volta ao certo (4,8 cm).
  3. **Sub-passos endurecem o osso mais por unidade de custo; iterações corrigem o mole.** As combinações mais fiéis por custo são 40 × 2 com ω = 1,0 (osso 19×, mole certo, ~3×) e 80 × 1 com ω = 1,0 (osso 25×, mole certo, 4×).
  4. **Custo na prática** (10³, 20 s, 4 threads, 10 h de noite): atual ≈ 21 mil avaliações; 40 × 2 ≈ 6,7 mil; 80 × 1 ≈ 5,4 mil. O orçamento de Cheney 2013 é 30 mil por rodada.
- **Decisão pendente (Felipe):** qual configuração adotar, e se a GPU (fase 2,5) entra agora.

## 2026-11-05 — Nova física adotada: 40 sub-passos × 2 iterações, ω = 1,0

- **Decisão (Felipe aprovou a opção A):** o padrão de `SimParams` passa a ser `substeps = 40`, `jacobiIterations = 2`, `jacobiOmega = 1,0`. Osso 19× mais duro que o mole (antes, 5×; verdade, 43×) e mole na rigidez certa.
- **Revalidação (testes):**
  - simetria preservada: lagarta e quadrúpede com deriva lateral de ~10⁻¹³ m; bloco simétrico parado (0,0000 m);
  - estabilidade: 20 corpos aleatórios 8³ sem nenhuma desclassificação, pior velocidade 8,6 m/s (antes, 6,8);
  - determinismo bit a bit continua (o hash mudou, como esperado, porque a física mudou);
  - lagarta: 3,17 → 3,53 m em 10 s.
- **O quadrúpede feito à mão quase parou** (1,78 → 0,04 m no teste). Diagnóstico (programa descartável, 10 s, distância em x por defasagem do galope):

| Solver | Tronco com borda de osso (defasagem original) | Tronco todo mole (defasagem original / melhor) |
|---|---|---|
| Antigo (20 × 1, ω = 1,5) | 2,04 m | 1,08 / 1,08 m |
| **Novo (40 × 2, ω = 1,0)** | 0,44 m | 0,98 / **2,12 m** |
| 80 × 1, ω = 1,0 | −0,23 m | 1,70 / 1,70 m |

  A marcha, ajustada à mão, dependia do "osso" de borracha do tronco: com osso de verdade, a tábua não flexiona e trava a face de cima das pernas de músculo. Com o tronco mole, o mesmo bicho anda de 1 a 2 m. **É física mais correta, não bug.** O teste [8] passou a exigir "andar mais de 1 m" só da lagarta (a simetria continua sendo exigida dos dois). **35 verificações, 0 falhas.**
- **Custo medido** (`genese-bench`, 10³): 12,0 s por avaliação de 10 s em 1 thread, ou ~24 s por avaliação de 20 s. Com 4 threads, ~420 a 600 avaliações de 20 s por hora, ou ~4 a 6 mil numa noite de 10 h. Uma rodada no orçamento de Cheney 2013 (30 mil) levaria 5 a 7 noites na CPU. **A GPU passa a ser prioridade** (GTX 1050 e CUDA 12.6 confirmados no WSL).
- **Rodadas antigas** (`proto1`, `zoo1`, `zooA*`, `zooB`): não são mais reproduzíveis com a física nova (já não eram, por causa das ativações). Servem só como histórico.
- **Passo 4 (aprovado):** o gene de força do músculo passa a ir de 5% a **20%** (antes, 25%). Os limites ficam em `kMinAmplitude`/`kMaxAmplitude` (`cppn.hpp`), usados também pelo eixo "força" do MAP-Elites (antes, a faixa de 5–25% estava escrita no código do eixo).

## 2026-11-05/06 — Passo 3b: a física na GPU (CUDA, GTX 1050)

- **Contexto:** com o osso de verdade, a CPU faz ~5 mil avaliações por noite em 10³; a literatura usa ~30 mil por rodada. Prazo de 1 dia; critério: ≥ 5× sobre os 4 núcleos e comportamento compatível.
- **Etapas e medições** (detalhes hora a hora em `docs/NOITE_2026-11-05.md`):
  1. **Port fiel** (`stepFrameKernel`, um bloco CUDA por criatura, uma chamada por quadro). Em double com `--fmad=false`, **as posições finais batem bit a bit com a CPU** (4/4 criaturas). Rápido demais para ser verdade? Não: é a mesma conta, na mesma ordem.
  2. **Velocidade:** em float, o port fiel deu 9× sobre 1 núcleo (2,3× sobre 4). O gargalo era a memória (buffer global de forças por mola). Posições na memória compartilhada: +12%. **Formulação por voxel** (cada voxel calcula as suas 28 molas e o volume; molas em paralelo somam, então é a mesma física): 14×, mas com 165 registradores por thread (1 bloco por multiprocessador). **"Cada ponto calcula a sua força"** (sem buffer, 82 registradores): **22× sobre 1 núcleo em corpos aleatórios; ~29× em corpos de CPPN** (≈ 0,8 s por avaliação de 20 s em 10³, contra ~24 s), ou **~7× sobre os 4 núcleos**. Critério atingido.
  3. **Bug de precisão do float:** criaturas evoluídas andavam **2 a 14% mais longe** na GPU, sempre para mais. A régua do caos (CPU com frequência × (1 + 10⁻⁷)) mostra só 0,0–0,4%, então era viés, não caos. A versão por voxel em double batia com a CPU (≤ 0,4%), então o problema era só o float. Causa: a 8 m da origem, o float tem resolução de ~1 µm, da ordem dos micro-deslocamentos do atrito. **Correção: coordenadas locais** (a cada quadro, a criatura volta para perto da origem por um múltiplo exato de 1/64 m, e o deslocamento acumulado fica em double). Depois: **−0,5% a +0,2%** em 5 de 6 criaturas, +3,7% na mais sensível.
  4. **Avaliador para a evolução** (`gpu/gpu_eval.*`): mesmos detectores de trapaça da CPU (NaN, velocidade > 25 m/s, voxel invertido a cada 6 quadros); se a GPU falhar, o lote cai para a CPU. Gancho `EvoConfig::batchEvaluator` (vazio = CPU, como sempre). Executáveis `genese-evolve-gpu` e `genese-zoo-gpu` (opção `--gpu`, build com `-DGENESE_CUDA=ON`). Ainda **sem** as métricas de comportamento: o zoológico com eixos de marcha (pés) recusa `--gpu`.
  5. **Ponta a ponta:** evolução 10³ na GPU, ~35 a 50 s por geração de 50 a 64 avaliações. Campeões evoluídos na GPU, reavaliados na CPU: +0,1%, +0,9%, +3,9% (pequena "maldição do vencedor").
- **Limitações:** a espera pela GPU ocupa 1 núcleo de CPU no WSL; float na GPU ≠ double na CPU/WASM (os replays e o site saem sempre da CPU, então criaturas evoluídas na GPU andam ~1% diferente no site).
- **Rodada `noite2gpu`** (iniciada às 23:29): a mesma receita da `noite1`, com 500 gerações (~25 mil avaliações).

## 2026-11-05/06 — A madrugada: três rodadas em 10³ (resumo; detalhes em `docs/NOITE_2026-11-05.md`)

| Rodada | Avaliações | Melhor | Forma |
|---|---|---|---|
| `noite1` (AG, CPU, 80 gerações) | 3.658 | 24,4 m | rolador em cunha (gerações 9–48) → **cubo maciço de músculo**, 999 voxels (depois do 2º genocídio) |
| `noite2gpu` (AG, GPU, encerrada na geração 147) | 6.873 | 18,4 m na GPU / 17,6 m na CPU | "trenó" com osso, preso desde a geração 38 (6 genocídios) |
| `zooGPU1` (MAP-Elites, GPU) | 16.000 | 17,4 m / 17,1 m na CPU | 300 espécies; blocos, cunhas e solas dentadas; retidão mediana 0,86 |

- **Achados:** (1) o AG trava numa forma só, e mais orçamento e os operadores do professor não destravam (Cheney 2018); (2) sem custo de tamanho, vence o cubo maciço de músculo; (3) o zoológico não trava e mantém variedade de marchas; (4) as formas ainda são caixas, com no máximo "pezinhos".
- **GPU:** busca a ~0,8 s por avaliação; números finais exigem reavaliação na CPU (erro mediano de 0,5%, mas ~10% das elites divergem mais de 10%; viés de +6% nas elites).
- **Próximo:** passo 5 (`docs/PROPOSTA_PASSO5.md`), com o custo de voxels.

## 2026-11-06 — Custo de tamanho (Cheney 2013) contra o "cubo de músculo"

- **Contexto:** o Felipe observou que o AG "converge para cubo" (a `noite1` terminou num cubo de 999 voxels). Sem custo, mais corpo é mais força de graça. Opção escolhida: o custo de voxels de Cheney 2013, `nota = distância × (1 − C·voxels/grade)`, com C = 1 (`--size-cost`, `EvoConfig::sizeCost`, padrão 0; teste [13]; 38/38 testes).
- **Teste:** `custo1` = exatamente a receita da `noite2gpu` (AG, GPU, 10³, 20 s, semente 1, população 50), mais o custo; 150 gerações (~1,5 h).
- **Resultado** (melhor de cada geração):

| Geração | `custo1`: distância bruta | voxels | músculo | nós ocultos | `noite2gpu` (sem custo): distância | voxels | músculo | nós |
|---|---|---|---|---|---|---|---|---|
| 10 | 16,5 m | 300 | 100% | 4 | 15,3 m | 504 | 92% | 4 |
| 50 | 29,0 m | 393 | 100% | 4 | 18,4 m | 519 | 63% | 3 |
| 100 | 30,8 m | 395 | 100% | 6 | 18,4 m | 519 | 63% | 3 |
| 149 | 28,1 m | 276 | 100% | **16** | (18,4 m, parada desde a 38) | | | |

- **Leituras:**
  1. **Acabou o cubo.** Os corpos ficaram com 28 a 40% da grade (perto do piso de 25%), e **andam muito mais** (28 a 31 m contra 18,4 m): corpos menores, mas melhores.
  2. **A evolução não travou.** A nota subiu até o fim (17,6 → 20,3), com 2 genocídios no caminho, contra 110 gerações paradas sem custo.
  3. **As CPPNs ficaram muito mais complexas** (14 a 16 nós ocultos no fim, contra 3). A pressão por corpo pequeno e eficiente exige formas mais elaboradas.
  4. **Formas:** geração 50 = montinho em degraus (pirâmide); **geração 149 = placa com um ARCO embaixo**, ou seja, duas "patas" largas (frente e trás) com vão no meio, que anda reto (13,3 m em 10 s no replay). É a primeira forma com "pernas" claras, do tipo "Incher"/mesa de Cheney 2013.
  5. **Efeito colateral previsto:** todos os campeões têm **100% de músculo**. O custo pune o tamanho, mas não o músculo, então a evolução troca "cubo grande" por "bloco menor só de músculo". Cheney 2013 tinha um custo separado para músculo ("actuated voxels"), com o qual a evolução passou a usar tecido de suporte.
- Uma semente só: exploração, não estatística.

## 2026-11-06 — Custos por material (músculo caro, osso barato)

- **Ideia do Felipe:** "na natureza, manter osso gasta muito menos energia que manter músculo". Custos por voxel: **músculo 1,0; mole 0,35; osso 0,2**. A razão músculo:mole ≈ 3 vem de Elia (1992): músculo esquelético ~13 kcal/kg/dia, adiposo ~4,5. O valor do osso é escolha nossa, com base no metabolismo baixo do tecido. `--material-cost 1,0.35,0.2`; teste [13] ampliado; 39/39 testes.
- **Teste:** `custo2` = a mesma receita e semente da `noite2gpu` e da `custo1`, com custos por material no lugar do custo único; 150 gerações na GPU.
- **Resultado:**

| | `noite2gpu` (sem custo) | `custo1` (custo único) | `custo2` (por material) |
|---|---|---|---|
| Distância do melhor (20 s) | 18,4 m | 28,1 m | 19,3 m |
| Voxels | 519 | 276 | 297 |
| Músculo / mole / osso | 63% / ? / ? | 100% / 0 / 0 | **60% / 40% / 0%** |
| Nós ocultos | 3 | 16 | 5 |
| A forma mudou ao longo da rodada? | não (desde a 38) | sim (300 → 393 → 276) | **não: idêntica da geração 0 à 149** |

- **Leituras:**
  1. **O custo por material funciona para o músculo:** a evolução trocou músculo por **tecido mole** (de 100% para 60% de músculo), como prevê a ideia.
  2. **O osso não apareceu**, apesar de ser o mais barato. Hipóteses, ainda não testadas: (a) num corpo achatado e pequeno, osso duro atrapalha a deformação que gera o movimento; (b) para a CPPN "escolher" osso, uma das três saídas de material precisa dominar, e numa linhagem com a forma travada isso depende de ajustes finos de peso.
  3. **A forma ficou CONGELADA**: a mesma placa de 297 voxels com um recorte da geração 0 à 149 (retratos de g000 e g149 comparados). A evolução só ajustou materiais e ritmo. É o exemplo mais limpo até agora da estagnação morfológica de Cheney 2018: qualquer mudança de forma piora a nota no curto prazo, porque o ritmo foi afinado para a forma antiga, e é descartada. → **passo 5.**
- Uma semente só por braço.

## 2026-11-06 — Passo 5 implementado: corpo e ritmo separados + AFPO com proteção do estreante

- **Aprovado pelo Felipe**, com uma prioridade explícita: **variabilidade** (bichos com osso, musculosos, moles, puro músculo, todos valem).
- **Implementação:**
  1. **Genoma separado** (`Genome::separated`, `NodeGene::part`): uma rede, duas partes isoladas. O corpo (saídas de presença e material) e o ritmo (saída de fase) não compartilham nós nem ligações, só as entradas. Equivale a duas CPPNs (Cheney 2018) e reaproveita todo o código. JSON com o campo da parte (genomas antigos continuam legíveis).
  2. **Mutação separada** (`varyGenomeSeparated`): 50% corpo, 50% ritmo, nunca os dois. Repete até a parte escolhida mudar (corpo: algum material muda; ritmo: alguma fase, a frequência ou a força).
  3. **AFPO** (`--selection afpo`, `Evolution::runAfpo`): μ pais → 1 filho por pai + 1 imigrante aleatório → Pareto (frentes, como no NSGA) entre **distância ↑, idade ↓, energia de manutenção ↓** (os custos por material como **objetivo**, não desconto: assim convivem o bicho rápido e caro e o lento e barato, o que preserva variabilidade). Com a **proteção**, a idade do filho zera quando a mutação foi de corpo; sem ela (`--no-protection`), a idade é herdada.
  4. **Operadores do professor no AFPO:** predação randômica = o imigrante de cada geração; predação por síntese = o pior vira o consenso; genocídio = estagnação longa → só os 5 melhores ficam; mutação variável = mais mutações seguidas por filho.
  5. **Bug antigo corrigido:** a síntese esquecia o gene da força do músculo (o consenso ficava com a força fixa padrão).
- **Testes:** [14] separação (300 mutações: 0 vazamentos entre as partes, 0 ligações cruzadas, ~50/50, JSON preserva as partes); [15] AFPO reproduzível com 1 e 4 threads, idades e energias coerentes. **54/54.**
- **Experimento em andamento** (`experiments/passo5.sh`, desde 13:31): A (sem proteção) × B (com proteção), sementes 1 a 3, 10³, 20 s, μ = 25, 250 gerações (~6.500 avaliações por rodada), na GPU. Previsão: ~02:00 de 7/11.

## 2026-11-06 — Passo 5: resultados (A sem proteção × B com proteção, 3 sementes)

- **Rodadas:** 6 × 250 gerações (~6.800 avaliações cada), 13:31–23:18 na GPU.
- **Distância final do campeão (20 s), reavaliada na CPU:**

| | Semente 1 | Semente 2 | Semente 3 |
|---|---|---|---|
| A (sem proteção) | 20,3 m | **inválido na CPU** (24,3 na GPU) | 19,3 m |
| B (com proteção) | 20,2 m | 23,3 m | 23,9 m |

- **A forma do campeão ao longo da rodada** (a partir dos campeões de cada geração):

| | Formas diferentes | Trocas de forma | Última troca | Composição final (músculo/mole/osso) |
|---|---|---|---|---|
| A s1 | 10 | 11 | geração 247 | 82 / 18 / 0% |
| B s1 | 10 | 9 | 115 | 63 / 37 / 0% |
| A s2 | 10 | 10 | 122 | 50 / 50 / 0% |
| B s2 | 10 | 12 | 231 | 59 / 29 / **11%** |
| A s3 | 6 | 5 | 76 | 90 / 4 / 7% |
| B s3 | 7 | 6 | 241 | 59 / 30 / **10%** |

  Para comparar: no AG de espécies com custo por material (`custo2`), **1 forma só** em 150 gerações; na `noite2gpu`, a forma parou na geração 38.
- **Leituras:**
  1. **O corpo voltou a evoluir.** Com corpo e ritmo separados + AFPO, o campeão troca de forma de 5 a 12 vezes por rodada, às vezes até o fim. Esse é o ganho grande, e ele vem do conjunto, nos dois braços.
  2. **A proteção do estreante (B × A) não mostrou efeito claro** com 3 sementes e 250 gerações. Em B, a última troca de forma tende a ser mais tardia (115, 231, 241 contra 247, 122, 76) e a nota final é um pouco maior (mediana 23,3 contra ~20 m), mas com sobreposição e n = 3 isso não é conclusão. Cheney 2018 viu o efeito com 5.000 gerações e 30 sementes.
  3. **O osso apareceu:** dois campeões finais de B têm 10 a 11% de osso; no início das rodadas houve campeões com **até 64% de osso** (mais lentos, 8,6 m). A composição dos campeões variou de 9% a 100% de músculo.
  4. **Formas:** mais orgânicas que antes, como um bolo arredondado de três materiais com pezinhos (B s2) e uma "tenda" com faixas de músculo e osso e a borda irregular (B s3). Ainda sem pernas longas.
  5. **Problema achado:** o campeão de A s2 "chicoteia" (picos de 13 a 26 m/s o tempo todo); na CPU, passou do limite de 25 m/s aos 10 s; na GPU, ficou logo abaixo e venceu a rodada. **Correção:** na GPU, o limite de velocidade agora é **85%** do da CPU (21,25 m/s); quem passa na GPU passa com folga na CPU. Rechecado: o campeão de A s2 agora é barrado na GPU, e os outros 5 continuam válidos.
- **Novo:** o `genese-evolve` grava a **população final inteira** (`runs/<nome>/population.jsonl`), para ver a variabilidade (no AFPO, convivem bichos rápidos e caros com lentos e baratos). As rodadas do passo 5 foram antes disso, então só têm os campeões.

## 2026-11-10 — Volta ao trabalho: rodada longa, confirmação na CPU e primeiro build WASM

- **Contexto:** 4 dias parados. As datas do roadmap eram metas internas, não prazos (o único prazo é a apresentação em dezembro); a ideia é adiantar para sobrar folga para imprevistos.
- **Commits:** tudo desde 5/11 em 4 commits por tema (física, GPU, evolução, docs).
- **Rodada longa** (`experiments/longo500.sh`, desde 09:41): braço B do passo 5 (AFPO com proteção), **500 gerações** (o dobro), sementes novas 4, 5 e 6, as três juntas na GPU (~70 s por geração cada; GPU a 99%; fim previsto ~19:30). Pergunta: as pernas aparecem com mais tempo? (Cheney 2013 viu as formas "animais" com ~1.000 gerações.) Acompanhamento em `docs/NOITE_2026-11-10.md`.
- **Passada de confirmação na CPU** (`experiments/confirmar_cpu.py`): tira os campeões repetidos de `best.jsonl`, junta a população final e reavalia tudo na CPU e na GPU (`genese-gpu-check --csv`, agora com fila de threads limitada aos núcleos). Validada no `p5B_s1`: 38 campeões distintos em 250 gerações; o campeão final dá **20,23 m na CPU** (o mesmo do DIARIO) contra 20,92 na GPU; nenhum inválido na CPU. Erro GPU × CPU: **4,1% em média**, 4 de 37 acima de 10%, o pior com 28% (um campeão que dava 17,9 m na GPU e 14,0 m na CPU). A reavaliação na GPU reproduz exatamente a nota gravada (a GPU é determinística consigo mesma). Custo: ~16 s de CPU por genoma; ~3 min por rodada com 4 threads.
- **Primeiro build WASM** (Emscripten 7.0.0, em `~/emsdk`): `emcmake cmake -B build-wasm && cmake --build build-wasm`. Por enquanto só o `genese-detcheck` (impressão digital da simulação). **Teste de determinismo nativo × WASM** (`tests/determinism_wasm.sh`): hashes das posições da lagarta, do quadrúpede e do bloco, mais nota e métricas com 17 dígitos de 2 genomas evoluídos em 20 s: **idênticos bit a bit**. A decisão D7 está comprovada na prática, inclusive na dinâmica caótica.

## 2026-11-10 — A criatura ao vivo no navegador (WASM + visualizador)

- **Objetivo:** fechar o caminho treino → site. O site não deve tocar vídeos: deve receber o genoma e simular no navegador com o mesmo C++.
- **Refatoração sem mudar resultado:** o laço de `evaluate()` virou a classe `Evaluation` (um quadro por `step()`, mesma ordem de operações). Conferido: hashes das criaturas feitas à mão e nota/métricas com 17 dígitos **idênticos** aos de antes.
- **`wasm/live.cpp` (embind):** `LiveCreature(genoma ou preset, grade, duração)` com `header()` (o mesmo formato dos replays), `step(n)`, `positions()` e `result()`. Módulo de **94 KB** (`web/viewer/wasm/`). No node, o campeão do `p5B_s1` dá **20,23148218066861 m**, o mesmo número do nativo, simulando 20 s em 13 s (mais rápido que o tempo real, com a máquina ocupada).
- **Visualizador:** chave "ao vivo (WASM)" (ou `?live=1`). Um Web Worker (`live_worker.js`) simula e manda lotes de quadros; a tela os anexa a um "replay que cresce", então pele, cores, rastro e câmera funcionam sem mudança. No fim, a nota do navegador é comparada com a gravada. **Teste no Chrome:** `p5B_s1_g249` deu 10,13 m "✓ igual ao gravado"; o modo normal continua funcionando.
- **Teste automático do visualizador:** `tests/viewer_snap.mjs` (Chrome sem janela controlado pelo DevTools; espera a simulação ao vivo terminar e fotografa).
- **Notado:** os replays das criaturas feitas à mão são da física antiga (a lagarta gravada faz 3,17 m; ao vivo, com a física atual, 3,53 m). Regerar com `genese-replay --world all`.

## 2026-11-10 — Rodada longa: resultado (B, 500 gerações, sementes 4 a 6)

- **Distância final do campeão (20 s), na CPU:** s4 **18,25 m**, s5 **22,13 m**, s6 **26,32 m** (o melhor de todas as rodadas até hoje). Campeões distintos ao longo da rodada: 75, 31 e 40. Nenhum campeão final inválido; a s6 teve 1 campeão intermediário barrado pela CPU, e a s5 um caso caótico (13,8 m na GPU contra 2,75 m na CPU).
- **A melhora continua depois da geração 250**, mas desacelera: a s6 foi de ~24,8 m (gen 160) a 26,3 m (gen 499); a s4 ficou parada em 14,7 m por ~3 h e saltou para 18 m nas últimas gerações.
- **Formas (retratos na gen 499):** s4 = um bloco quase todo de **osso** com um "pé" de músculo embaixo; s5 = uma "asa"/tenda inclinada com um pezinho; s6 = uma "casinha" de músculo e osso com um pé. **Ainda sem pernas longas.** O dobro de gerações melhorou a distância e manteve a variedade de composição (de quase só osso a muito músculo), mas não criou membros.

## 2026-11-10 — Discussão: varredura da força do músculo e o que a fase 3 reaproveita

- **Pergunta do Felipe:** faz sentido comparar músculo de 20%, 14%, 10% e 6%, mesmo levando vários dias de GPU?
- **Resposta:** sim, e é o desenho certo. Os artigos não isolam essa variável: Cheney 2013 (~±6% linear, com membros) e os Xenobots (±14%) diferem também em grade (10³ × 8×8×7), restrições de construção, física e orçamento. Por isso, "14% não dá membros" **não é uma conclusão da literatura**: os Xenobots tinham restrições próprias, e Cheney 2018 (±14%) não descreve as formas. Uma curva dose-resposta com tudo o mais fixo (mesmas sementes 4 a 6, AFPO com proteção, 500 gerações) é uma comparação que os artigos **não** fazem, e vale como resultado próprio do trabalho.
- **Custo:** cada nível ≈ 1 noite de GPU (3 sementes × 500 gerações, ~11 a 13 h). O nível de 20% já está feito (L500). Faltam 3 noites.
- **Ordem proposta:** primeiro o extremo (**6%**). Se nem com 6% aparecerem membros, a força não é a causa e economizamos duas noites; se aparecerem, 14% e 10% localizam o limiar.
- **Medir a forma com número, não só no olho:** "pés" (regiões de contato, já existe) e uma medida de protuberância (ex.: voxels ÷ casco convexo; membros deixam o corpo "não convexo"). A implementar antes da comparação.
- **Tensão importante para a fase 3:** músculo fraco favorece pernas, mas pode não ter força para pular cercas ou subir degraus. Saída possível: a força como gene, com custo de energia proporcional (a evolução escolhe). Decidir depois da varredura.
- **Reaproveitamento na fase 3 (trilhas com cercas e buracos, corrida, Arena):**
  - **Reaproveitado inteiro:** física, CPPN e genoma separado, AFPO e operadores do professor, GPU, WASM ao vivo, visualizador, confirmação na CPU.
  - **Novo, risco moderado:** terreno como **mapa de altura** (degraus, cercas baixas, buracos). Muda só o contato com o chão, em três lugares (CPU, GPU e WASM, que é a CPU). Atrito em parede vertical precisa de cuidado.
  - **Novo, risco alto:** **Arena** (sumô). Exige colisão entre dois corpos moles, que hoje não existe; pode ser simplificada (pontos de um contra as caixas dos voxels do outro).
  - **As criaturas da planície não vão, necessariamente, saber passar obstáculos:** é preciso evoluir **nas trilhas** (e talvez com sentidos, o controle de nível 2). A forma (pernas) ajuda; por isso a varredura vem antes.
- **Plano:** GPU de noite com a varredura (não consome tempo de desenvolvimento); de dia, a física do terreno (mapa de altura) e o editor de trilha no visualizador.

## 2026-11-10 — Revisão da literatura antes da varredura (estamos com alguma arquitetura limitada?)

- **Motivo:** o medo do Felipe de estarmos fazendo algo grosseiramente diferente dos melhores grupos (por exemplo, a força como gene). Releitura de Cheney 2013, Cheney 2018 e Kriegman 2020 (texto completo e código) e leitura de trabalhos recentes: Evolution Gym (Bhatia 2021), Matthews/Kriegman et al. (PNAS 2023, arXiv 2306.03263), Strgar/Kriegman et al. (RSS 2024, arXiv 2405.14712), CuCo (ICLR 2023).
- **Força do músculo nos artigos:** Cheney 2013: 20% de volume, fixa, **2 fases discretas** (dois músculos em contrafase). Cheney 2018: **±14% de comprimento (±48% de volume)**, fixa, fase contínua (como a nossa). Xenobots: 50% de volume, 2 Hz, fixa. Recentes: a força é uma **faixa fixa** e quem decide dentro dela é o **controlador** (EvoGym: comprimento-alvo de 0,6 a 1,6×; Strgar: ±10%). **Nenhum trabalho encontrado evolui a força como gene.** A nossa (+73% / −49% de volume) é a mais forte de todas. Conclusão: a varredura 20/14/10/6% é legítima; 14% é exatamente o Cheney 2018, e 6% ≈ o Cheney 2013.
- **Proteção do estreante:** conferido no texto do Cheney 2018 (§IV-D): o resultado principal em 10³ (60,7 voxels com proteção contra 32,6 sem) é da proteção **sem limiar**, igual à nossa. O limiar de 20% dos voxels só fez diferença com controlador **neural** (31,3 contra 17,2). Nada a mudar.
- **Diferença grosseira real: o orçamento.** Cheney 2018: 5.000 gerações e 30 rodadas por braço; o corpo "com pernas na frente e atrás" só aparece "depois de centenas a milhares de gerações", e sem proteção ficam "cubos sem apêndices". Nós: 500 gerações, 3 sementes. **É a principal ressalva de qualquer conclusão nossa.**
- **Sanidade da física:** por ciclo de músculo, a s6 anda ~4,7 voxels (Cheney 2018: ~3); frequências dos campeões de 2,2 a 3,6 Hz (longe do teto de 4); tempo no ar de 2 a 20%. Mais vigorosa, mas na mesma ordem de grandeza; não há sinal de trapaça da física.
- **De onde vêm as pernas nos trabalhos recentes:** otimizar o controle de cada corpo num laço interno (Strgar 2024: 10 mil indivíduos × 1.000 gerações em 4 GPUs H100; surgem bípedes e quadrúpedes) ou gradiente sobre a forma num simulador diferenciável (PNAS 2023: 2 a 4 pernas em 100 de 100 execuções). Fora do nosso alcance de computação; a proteção do estreante é a versão barata da mesma ideia (dar tempo ao ritmo de se adaptar ao corpo novo).
- **Para a fase 3 (obstáculos):** os trabalhos com terreno usam controle em **malha fechada** (EvoGym, Strgar). Reforça o controle de nível 2 (sentidos) planejado.
- **Mudança de código feita antes da varredura:** com força fixa, o genoma agora **grava** a força e a marca como não mutável (`amplitudeFixed`). Antes, um genoma de uma rodada de 6% seria reavaliado com 20% na confirmação, nos replays e no site, sem aviso. Opção nova `--muscle-amp`. A física das rodadas antigas não muda (o mesmo 0,20); 54/54 testes.

## 2026-11-10 — Por que os bichos são "cubos cortados"? (olho do Felipe + medição)

- **Observação do Felipe:** muitos bichos ainda são cubos ou pedaços de cubo; o melhor é "um cubo cortado na diagonal com pezinhos na face cortada".
- **Medição nos campeões (gen 499 e passo 5):** 34 a 50% dos voxels estão na **casca externa da grade** (a camada encostada nas paredes); o campeão da s4 preenche duas paredes inteiras (100 de 100 células). 2 a 5 faces planas por corpo.
- **Conta geométrica:** uma esfera de 422 voxels (o campeão da s6) tem raio ~4,7 voxels; a grade tem raio 5. Com o piso de 25% (≥ 250 voxels), o corpo mal cabe sem encostar nas paredes; não sobra espaço para "tronco + pernas".
- **Achado:** a correção contra o fatiamento pelas paredes (`centerFalloff`, galeria de 4/11) **nunca foi ligada na evolução**. Agora existe `--falloff k` no `evolve` e no `zoo`.
- **Calibração (3.000 CPPNs aleatórias, sem física):** um corpo aleatório viável ocupa em média **66% da grade**. O falloff só reduz a casca de forma relevante quando é forte, e aí também inviabiliza a maioria dos corpos:

| k | viáveis (≥ 25%) | preenchimento médio | na casca | faces planas |
|---|---|---|---|---|
| 0 | 58% | 0,66 | 48% | 4,7 |
| 4 | 36% | 0,55 | 38% | 3,5 |
| 8 | 19% | 0,46 | 27% | 2,2 |
| 12 | 8% | 0,38 | 18% | 1,1 |

  Leitura: o falloff forte não cria estrutura, só arredonda o envelope (troca o cubo por uma bola). O cubo vem da combinação CPPN de baixa frequência + caixa pequena + piso de 25%.
- **O Literato (revisão):** Lehman & Stanley 2011: com competição global, as criaturas convergem para uma morfologia; a diversidade veio de competição local / novidade morfológica. Medvet 2021: em VSRs, a representação pesa mais que o algoritmo. Nenhum trabalho mostra que mais gerações, sozinhas, tiram uma linhagem de uma forma travada. Métrica proposta: "branching index" = 1 − volume ÷ volume do casco convexo (Corucci et al. 2017).

## 2026-11-11 — Triagem (força × piso de tamanho): resultado e leitura

- **Distâncias (CPU, semente 6, 500 gerações):** T1 (6%, piso 25%) 21,17 m · T2 (20%, piso 10%) **29,19 m** (recorde, 139 voxels) · T3 (6%, piso 10%) 18,08 m · referência L500_s6 (20%, piso 25%) 26,32 m.
- **Formas:** os quatro campeões têm **o mesmo motivo**: uma **cunha** (a caixa cortada por um plano) com a **sola serrilhada** ("pezinhos"). Medidas: ramificação (1 − volume ÷ casco convexo) de 0,14 a 0,28; 34 a 49% dos voxels na casca da grade. Com 6%, a evolução compensou fazendo o corpo quase todo de músculo (489 de 496 em T1).
- **Ressalva do desenho:** com a mesma semente, os braços partem de populações iniciais quase iguais (o sorteio é o mesmo; só o piso filtra diferente). Parte da semelhança pode ser herança. Mas o mesmo motivo (cunha/tenda com sola) já apareceu em outras sementes (L500_s5, p5B_s3): é um **atrator** geral.
- **Leitura:** nem a força do músculo nem o piso de tamanho tiraram a evolução do atrator. A cunha é a função mais simples da CPPN (um plano) recortada pela caixa, e a sola serrilhada funciona como uma **catraca** (dentes que agarram num sentido) — um jeito eficiente de andar **no plano**. Bate com Medvet 2021 (a representação pesa mais que o algoritmo) e com Lehman & Stanley 2011 (sem pressão por diversidade, converge para uma forma).
- **Implicação:** no plano liso, a catraca é uma solução boa demais. Na literatura recente, pernas surgem quando o **terreno** as exige (Strgar 2024: terreno acidentado gera bípedes; EvoGym: estruturas de perna no Climber e no Carrier).

## 2026-11-11 — A simetria surgiu sozinha? (medição; questão aberta desde a fase 2)

- **Pergunta:** os campeões são mais simétricos (esquerda × direita) do que a CPPN já desenha por acaso? Só nesse caso dá para dizer que a seleção "escolheu" a simetria.
- **Medida:** `bilateralSymmetry` (espelha o corpo pelo meio, no melhor de dois planos verticais, e conta os voxels que encontram o mesmo material do outro lado; 1 = espelho perfeito).
- **Resultado:** 9 campeões (L500, passo 5, triagem): de 0,27 a 0,97, **mediana 0,68**. 3.000 CPPNs aleatórias viáveis: **mediana 0,69** (10% a 90%: 0,45 a 0,90), iguais com piso de 25% ou 10%. O recorde (T2, 29,2 m) tem simetria **0,37**.
- **Conclusão:** **a simetria não surgiu pela seleção**: os campeões são tão simétricos quanto o sorteio. A regularidade que aparece vem da CPPN, não da evolução. Isso justifica a simetria como "empurrão" explícito (o corpo recebe |x|; o ritmo continua com x, para não forçar as duas metades a pulsar juntas), sempre com um braço de controle sem ela.

## 2026-11-11 — Simetria bilateral como empurrão (`--bilateral`), implementada e testada

- **Como:** o genoma ganha a marca `bilateral`. As saídas do **corpo** vêm da CPPN avaliada em |x| (corpo espelhado pelo plano x = 0); a **fase** vem da avaliação com x de verdade (as metades podem pulsar em tempos diferentes: trote, passada alternada). A marca é gravada no genoma, como a força fixa (replays, confirmação na CPU e site desenham o mesmo corpo).
- **Teste [16]:** 166 corpos aleatórios: 161 espelhados exatamente (os 5 restantes: duas metades soltas, das quais só a maior fica); 107 com fases diferentes entre as metades; a marca sobrevive ao JSON. O caminho sem simetria não mudou (AFPO do teste [15] idêntico). **58/58.**
- **Ainda não rodada.** Plano: braço com simetria × controle sem, mesma semente e mesmo mundo, depois dos três mundos.

## 2026-11-11 — Três mundos: o ambiente muda o bicho (planície × gelo × Lua)

- **Configuração:** T2 (músculo 20%, piso 10%), AFPO com proteção, 500 gerações, **mesma semente 7** nos três (mesma população inicial).
- **Resultado (CPU):**

| Mundo | Distância do campeão | Corpo | Pés no chão | Tempo no ar | Forma |
|---|---|---|---|---|---|
| planície (μ = 1) | **31,53 m** (recorde) | 277 voxels, quase só músculo | **7,1** | 3% | "cúpula"/chapéu com a borda serrilhada: muitos pés |
| gelo (μ = 0,05) | 7,20 m | 100 voxels (o mínimo do piso) | 2,0 | 0% | placa pequena e chata, deslizando |
| Lua (g = 1,62) | 9,79 m (melhor campeão na CPU: 12,37) | 118 voxels | 0,5 | **55%** | placa que **pula** mais da metade do tempo |

- **Leitura:**
  1. **Na Lua, a evolução descobriu o pulo:** 55% do tempo no ar, contra 3% na planície. É o que os astronautas da Apollo descobriram (na Lua, pular rende mais que andar).
  2. **No gelo, sem atrito, a catraca não funciona:** o corpo encolhe até o mínimo permitido e desliza (0% no ar, 2 regiões de contato), com 1/4 da distância da planície.
  3. **Na planície, a catraca evoluiu para "muitos pés"** (7 regiões de contato, uma borda serrilhada), como um molusco ou uma lesma.
- **Discordância GPU × CPU na Lua:** o campeão final dá 13,48 m na GPU e 9,79 m na CPU (−27%). O pulo é caótico (cada aterrissagem amplifica diferenças de arredondamento). Os números da Lua precisam de cautela; candidata a nota robusta (média de várias variações).
- **Ressalva:** n = 1 por mundo.

## 2026-11-11 — Pesquisa (O Literato): terreno com obstáculos e sentidos, antes de implementar

Fontes lidas em texto completo: EvoGym (Bhatia 2021), Pigozzi et al. 2022 (GECCO, arXiv 2204.06481), Nadizar et al. 2023 (Appl. Soft Comput. 145), Sims 1994; Strgar 2024 (HTML). Talamini 2019 e Medvet 2020 só por resumo.
- **Sensores usados:** EvoGym dá ao robô posições dos cantos relativas ao centro de massa, velocidade, orientação e, nas tarefas com terreno, **a altura do chão em 11 colunas ao redor do centro de massa**. Pigozzi 2022: 4 sensores por voxel (área = deformação, toque, velocidade x e y), com ruído. Nadizar 2023: configurações "toque", "visão" (sensores de proximidade) e "rica". Sims 1994: ângulo de junta, contato e fotossensores. **Nenhum trabalho lido tem ablação sensor a sensor.**
- **Controlador (o achado mais importante para o nosso "nível 2"):** em Pigozzi 2022, uma MLP **idêntica em todos os voxels e sem comunicação falha** em terreno ondulado (41 a 45 parâmetros); com **comunicação entre vizinhos** (~400 parâmetros) ou atenção local (~75) funciona. Nosso nível 2 já previa a média das ativações vizinhas como entrada: a literatura confirma que essa parte é essencial. **Correção (mesmo dia, releitura do §3.2 e §4.1.1):** a "atenção" de Pigozzi é sobre os sensores do PRÓPRIO voxel, sem vizinhos, e foi tão boa quanto ou melhor que a comunicação. Logo, o que falha é a MLP pequena e simples; comunicação **ou** um processamento local mais expressivo resolvem. Na comunicação (MLP-Comm, o modelo de Medvet 2020), cada voxel recebe **1 valor separado de cada um dos 4 vizinhos** (não a média), que é uma SAÍDA aprendida da rede do vizinho no passo anterior; vizinho ausente = 0. "Média × por vizinho" não foi comparado em nenhum trabalho lido.
- **Treino:** terreno sorteado **a cada avaliação**, e indivíduos que sobrevivem são **reavaliados** (senão a evolução favorece quem pegou terreno fácil); teste final em 10 a 16 terrenos nunca vistos (Pigozzi; Nadizar). Generalização = desempenho nos terrenos novos ÷ no treino.
- **Métricas:** velocidade média em x (descartando o começo), média nos terrenos inéditos, razão de generalização; EvoGym soma o avanço em x, dá bônus ao chegar ao fim e penaliza tombar.
- **Malha aberta basta?** EvoGym afirma que controle periódico em malha aberta impede tarefas não periódicas em terreno irregular, mas **sem experimento**. Nenhum artigo lido compara diretamente corpo cego × com sentidos contra obstáculos, nem mostra o terreno causando pernas. **Nosso E5 (cego × com reflexos) cobre uma lacuna.**
- **Decisões propostas:** (1) sentidos = toque + deformação do voxel + média dos vizinhos + 2 ou 3 alturas do chão à frente (+x do mundo, como o EvoGym); (2) a MLP só **corrige** o seno (força e fase), começando com pesos zero = comportamento idêntico ao atual; (3) pista sorteada por avaliação, reavaliação dos pais, dificuldade crescente, teste em ≥ 10 pistas inéditas. **Custo:** reavaliar os pais dobra as simulações por geração.

## 2026-11-11/12 — Terreno com obstáculos, parte 1: física na CPU, gerador de pistas e visualizador

- **Especificação:** `docs/ESPEC_TERRENO.md` (escrita antes do código, com rótulos verificado/inferência/aberto, para o Auditor).
- **Implementado:** `core/physics/terrain.*`: perfil de altura H(x) em células de 5 cm, igual em toda a largura (versão 1); gerador de pistas por semente (degraus 2–15 cm, cercas 3–20 cm, buracos 10–40 cm com fundo a −1 m, lombadas 2–8 cm; dificuldade crescente ao longo de 40 m). Contato: "de cima" (igual ao chão antigo) ou "de lado" (parede vertical, com atrito no plano da parede); cada ponto sozinho (independente de ordem). Mundo `track` e `trackWorld(semente)`. Nota na pista = avanço em +x; novas métricas: maior x alcançado e obstáculos vencidos. Pés no chão medidos em relação ao terreno.
- **Trava de segurança:** a GPU ainda não conhece o terreno; com terreno, ela recusa e a evolução cai para a CPU, com aviso (em vez de simular em silêncio no chão plano).
- **Testes [17]** (64/64): terreno todo plano = chão antigo **bit a bit**; pista determinística (semente 5: 29 obstáculos); parede de 40 cm: nenhum ponto atravessa (o mais à frente para em x = 0,700, a face da parede); bloco sobre um buraco cai e fica no fundo (y = −1,000); lagarta na pista 5: 5,62 m, 4 obstáculos vencidos. As criaturas feitas à mão no chão plano mantêm os hashes de antes.
- **Visualizador:** desenha a pista a partir do perfil gravado no replay (`genese-replay --world track`).
- **Falta:** o contato com terreno na GPU (com as coordenadas locais da lição 3), no WASM (o modo ao vivo usa só a planície), o sorteio de pista por avaliação com reavaliação dos sobreviventes, a calibração dos tamanhos dos obstáculos e a revisão do Auditor.

## 2026-11-12 (madrugada) — Terreno na GPU (O Coder) e auditoria (Auditores 1 e 2)

- **Terreno na GPU** (O Coder; revisado pelo orquestrador): o contato com o perfil de altura está nos 3 kernels, espelhando `solveTerrain`; pode haver **um terreno por criatura** (`evaluateIndividualsOnTracks`), pronto para a pista sorteada por avaliação. Em float, o x global é calculado em double e a folga da parede é 1e-5 m (com 1e-7, 413 de 200 mil cenários caíam na célula errada). **Validação:** em double, 4 de 4 criaturas idênticas à CPU bit a bit numa pista; a planície ficou idêntica à de antes; um lote misto de pistas diferentes deu o mesmo resultado das avaliações isoladas (0 diferenças em 20); 64/64 testes. A trava foi removida.
- **Decisão pendente:** a margem de 85% do limite de velocidade na GPU invalida ~20% das criaturas que a CPU aceita na pista (choques contra parede dão picos de 17 a 24 m/s mesmo na CPU). Com margem 1,0, as discordâncias ficam simétricas (5 × 4, compatíveis com caos).
- **Achado do Coder:** os campeões da planície andam no eixo z e nem tocam a pista (o perfil é igual em toda a largura). Para semear a pista com eles, é preciso girá-los para +x.
- **Auditoria:** `docs/AUDITORIA_ESTRATEGIA_2026-11-12.md` (Auditor 1), `docs/AUDITORIA_ESTRATEGIA_REPLICA_2026-11-12.md` (Auditor 2), `docs/AUDITORIA_CONSENSO_2026-11-12.md` (consenso e plano), `docs/AUDITORIA_COMPLETA_2026-11-12.md` e `docs/MAPA_PARA_AGENTES.md`. Principais pontos: síntese e genocídio agem depois do Pareto e apagam primeiro a novidade (ALTO); a proteção sem limiar rejuvenesce quase-clones; a nota é caótica (até 29,0 m na GPU contra 2,27 m na CPU); a conclusão "a Lua descobriu o pulo" estava errada (a geração 0 já ficava 86,5% no ar); o amortecimento global de 0,8 s⁻¹ não estava documentado e afeta o gelo e a Lua; erros de citação (Nadizar: 24 a 3.521 parâmetros, não "até 625"). Plano de consenso: controles da simetria → E2-AFPO (4 braços × 5 sementes) → radiação a partir de um ancestral comum (com a pista cega) → E5 sobre corpo fixo; site a partir de 24/11.

## 2026-11-12 — Simetria bilateral imposta: resultado

- **Configuração:** planície, T2 (músculo 20%, piso 10%), AFPO com proteção, 500 gerações, corpo espelhado (`--bilateral`), sementes 7, 8 e 9.
- **Distância do campeão (CPU):** 33,09 · 30,99 · 30,16 m (mediana 30,99). **Controles sem simetria** com a mesma configuração (n = 2, ver auditoria): 31,53 (semente 7) e 29,19 m (semente 6).
- **Leitura:** a simetria **não piorou** a locomoção e deu o recorde (33,09 m), mas com n = 3 contra n = 2 **não há diferença demonstrada**. Pela auditoria, faltam os controles das sementes 8 e 9 sem simetria (plano de consenso, item 1). Formas e medidas de forma: a analisar com o Felipe.

## 2026-11-12 — Simetria: 4 pares completos (sementes 6 a 9)

| Semente | Sem simetria | Com simetria | Diferença |
|---|---|---|---|
| 6 | 29,19 m (139 voxels) | 22,63 m (828) | −6,56 |
| 7 | 31,53 m (277) | 33,09 m (194) | +1,56 |
| 8 | 32,85 m (462) | 30,99 m (110) | −1,85 |
| 9 | 20,21 m (228) | 30,16 m (500) | +9,94 |

- **Distância:** média das diferenças +0,77 m, sinais divididos (2 a 2): **nenhum efeito demonstrado**, com n = 4 pares (um teste de Wilcoxon com 4 pares não chega a p < 0,05 em caso algum).
- **Forma (medidas na geração 499; simetria só da forma, sem material):** os simétricos têm simetria 1,00 (como esperado); dois dos quatro controles também têm 1,00 de forma (os das sementes 8 e 9) — a forma pode sair simétrica sozinha, mesmo sem a imposição (a medida de 11/11, com material, dava mediana 0,68). Ramificação de 0,04 a 0,32 nos dois grupos; 38 a 61% na casca da grade.
- **Retratos:** sem simetria: cunhas e cúpula. Com simetria: dois "zigurates" (pirâmides em degraus, sementes 7 e 8) e dois blocos/cunhas de osso (6 e 9). **Nenhum com pernas.**
- **Leitura:** a simetria muda o estilo das formas (degraus simétricos), mas não tira a evolução do atrator "bloco/cunha" nem muda a distância. Isso reforça o diagnóstico da auditoria: o gargalo mais provável é o algoritmo (síntese e genocídio depois do Pareto; proteção sem limiar), a testar no E2-AFPO.

## 2026-11-12 — Braços alternativos para o E2 (Auditor) e correção de citação

- **Pergunta do Felipe:** existe um braço bem diferente, fora do professor e do AFPO, que outros trabalhos usam para diversidade de forma? Relatório: `docs/AUDITORIA_BRACOS_ALTERNATIVOS_2026-11-12.md`.
- **Recomendação:** acrescentar **1 braço, "ME-forma"**: MAP-Elites (o `genese-zoo`) com eixos de FORMA (ramificação e "vão debaixo do corpo"), com o mesmo orçamento (~13,7 mil avaliações) e o mesmo genoma; grade de 12 × 12 (~95 avaliações por casa, como em Mouret & Clune 2015). Custo: 0,5 a 1 dia de código (em `map_elites.cpp`) e ~0,7 dia de GPU. Funciona também como diagnóstico: se as casas "com pernas" ficarem vazias, o gargalo é a CPPN.
- **Descartados:** novidade com competição local (Lehman & Stanley 2011; fica para o artigo: exige mexer no `neat.cpp` e não funciona com população de 25); ALPS (redundante com o AFPO); diversidade como objetivo extra (perdeu para o MAP-Elites); especiação por forma (sem ganho em Medvet); novidade de comportamento (explorou menos formas, Gravina 2018).
- **Ressalvas:** ninguém mostra pernas do zero com o nosso orçamento (Mouret: ~1,44 milhão de avaliações). A régua do E2 tem de ser definida ANTES e incluir medidas que não sejam eixo do mapa.
- **Correção de citação:** a frase "a representação pesa mais que o algoritmo" (Medvet 2021, usada nas entradas de 11/11) vem só do resumo do artigo; a conclusão e a tabela do artigo, e a versão de 2023, dizem que **o algoritmo pesa mais** [segundo o Auditor, conferido no texto]. As leituras de 11/11 que se apoiaram nisso ficam com ressalva.

## 2026-11-12 — Opções do AFPO para o E2 (recorde robusto, síntese no Pareto, limiar, linhagem)

Implementadas no `genese-evolve` (`core/evo/neat.cpp`, `runAfpo`); **sem nenhuma opção nova, a saída é idêntica à do executável anterior** (provado abaixo). Cada opção vai gravada no `config.txt`.

- **`--robust-record K`:** o candidato a recorde (nota do avaliador da população > recorde robusto vigente, ainda não auditado) é reavaliado NA CPU K vezes: a avaliação exata e K−1 com o corpo deslocado em x/z por ~1 mm (módulo em [0,5; 1] mm, sinais e valores de um PCG32 de semente fixa por k). O recorde é a MÉDIA; ele alimenta o "melhor de todos", a mutação variável e o gatilho do genocídio. Rejeitados nunca são auditados de novo. As K simulações NÃO entram na coluna `evaluations` (orçamento igual entre os braços). `runs/<nome>/audit.csv` guarda cada auditoria com as K notas. `--robust-threads` (padrão: as de `--threads`).
- **Exemplo real (recordes falsos da T2, K = 3, `robust_demo`):** geração 346: GPU 28,999; CPU exata 2,2733, deslocadas 14,9156 e 6,5260, média 7,9050. Geração 405: GPU 30,235; CPU 14,7458 / 15,4918 / 10,2121, média 13,4832. **Um deslocamento de ~1 mm muda a nota da MESMA criatura de 2,3 para 14,9 m**: a nota é caótica também na CPU, e a média de K é uma estimativa menos enviesada, mas ainda ruidosa.
- **`--synth-mode post|pareto`, `--synth-age median|oldest`:** em `pareto` o consenso da população é mais um candidato do conjunto que vai ao Pareto (idade mediana da população, ou a do mais velho), em vez de trocar o pior depois (idade 0). Em `pareto` ele é gerado todo ciclo, mesmo no ciclo do genocídio.
- **`--genocide-patience N`** (padrão 20). **`--protect-threshold T`:** a idade só zera numa mutação de corpo se a fração das N³ células cuja OCUPAÇÃO mudou for > T (padrão 0 = sempre, como antes).
- **Calibração do limiar (`genese-mutstats --occupancy`, 10³, mutação atual separada/small, piso 10%, 6.628 mutações de corpo):** o mais comum é a mutação de corpo NÃO mudar a silhueta (só troca de material): 72,6% (pais aleatórios) e 75,1% (populações evoluídas das rodadas T2, M_plains, L500). Fração de ocupação mudada em TODAS as mutações de corpo: **p50 = 0,0000, p75 = 0,0040, p90 = 0,1010**. Só entre as que mudam a silhueta (1.754): p50 = 0,071, p75 = 0,158, p90 = 0,262. Com o denominador N³, **um limiar "p75" de 0,004 equivale a "mudou a silhueta em mais de 4 células"**; os 20% de Cheney 2018 ficam acima do p90 (só 4,5 a 4,9% das mutações de corpo passam de 20%). Cabe ao Felipe escolher o valor do braço "limiar": 0,004 (p75), ou ~0,07 (mediana das que mudam a silhueta).
- **Linhagem:** `best.jsonl` e `population.jsonl` ganham `parent` (id do pai; −1 para aleatório, imigrante, genocídio e síntese; ver `origin`) ANTES de `"genome"` (que continua sendo o último campo). `lineage.csv`: uma linha por indivíduo vivo por geração (geração, id, id do pai, origem, idade, nota, hash da silhueta, hash do corpo; FNV-1a de 64 bits, a fase só entra para músculos). `--save-pop-at G1,G2,...` grava `population_gNNN.jsonl`. `log.csv` ganha, no fim: `robust_record, robust_rejected, distinct_silhouettes, distinct_bodies, body_mutations, age_resets`.
- **`newGeneration()` no AFPO (achado 8):** nunca foi chamado. Efeito: o registro de divisões de nó nunca é zerado, então a mesma divisão da mesma ligação recebe o MESMO id de nó em todas as linhagens para sempre, e um genoma não consegue dividir de novo uma ligação que já dividiu (`opAddNode` falha). Nas 125 redes das populações finais (T2, M_plains, L500_s4-6), **até 13,0%** das ligações habilitadas (667 de 5.141; é um limite superior, pois uma ligação nova pode coincidir com um desvio) já têm um nó "divisor" e ficam bloqueadas. Corrigir muda a sequência aleatória das rodadas, por isso ficou atrás de `--afpo-newgen` (padrão: desligado).
- **Identidade (executável antigo = o commit `6a0e9c6`, GPU, semente 8, 5 gerações, configuração das rodadas):** `log.csv` (colunas antigas, sem `seconds`), `best.jsonl` e `population.jsonl` idênticos, com e sem `--no-synth --no-genocide --no-varmut`. Também em CPU com genocídio disparado (grade 4, 90 gerações, 2 genocídios).

## 2026-11-12 — E2-AFPO lançado (o experimento que escolhe o algoritmo)

- **Medição do caos** (O Coder, `docs/MEDICAO_CAOS_2026-11-12.md`): 50 genomas × 10 perturbações de 1 mm na CPU: só 6% com CV > 10% (0% entre os 5 melhores de cada rodada); o caos que existe é quase todo **fragilidade** (o bicho vira inválido). Regra combinada não acionada: K = 3 só para aceitar recordes (`--robust-record 3`), uma avaliação no resto.
- **Revisão do Auditor 2** (`docs/AUDITORIA_E2_2026-11-12.md`): código correto e idêntico ao antigo sem as opções; achados não bloqueantes (auditoria repetida de cópias; calibração do limiar misturava pais aleatórios: só com evoluídos, p75 = 0,022; a ocupação mudada infla quando o corpo desce uma camada; orçamentos diferentes, a análise corta em 12.999 avaliações). Decisões: limiar 0,004; `--afpo-newgen` desligado; paciência do genocídio 50 (p90 do intervalo entre recordes confirmados); síntese com idade mediana; 6 sementes por braço; o braço "atual" refeito com o executável novo (precisa da linhagem) e usado como teste de identidade de 500 gerações. O ME-forma **não** entra no E2 (é o E3; não há código).
- **Régua pré-registrada:** métrica principal = nº de silhuetas distintas entre os indivíduos com nota ≥ 50% da melhor, na segunda metade do orçamento; comparações puro × atual e limiar × corrigido (Mann-Whitney com Holm); distância dos campeões na CPU com 10 avaliações por indivíduo (ferramenta a escrever antes da análise).
- **Lançado às 22:52** com `experiments/fila.sh` (3 simultâneas; BARRIER + GATE de identidade depois do lote 1; vigia `e2_portao.sh` para os pares s6, s8 e s9, que cria um arquivo de PARADA se algum divergir).

## 2026-11-19 — E2-AFPO: métrica primária (SD), pela régua pré-registrada

- Script: `analysis/e2_sd.py` (segue a §5 de `docs/AUDITORIA_E2_2026-11-12.md`: corte em 12.999 avaliações, janela de 6.500 a 12.999, silhuetas distintas entre os indivíduos com nota ≥ 50% da melhor da geração; Mann-Whitney exato, bilateral).
- SD por semente (6 a 11): atual 4,18 / 1,82 / 1,57 / 9,73 / 2,59 / 1,84 (mediana 2,21); puro 1,68 / 15,15 / 3,30 / 1,26 / 2,22 / 2,39 (2,30); corrigido 1,71 / 6,34 / 1,49 / 2,04 / 6,45 / 4,04 (3,04); limiar 9,18 / 10,13 / 7,13 / 11,33 / 5,11 / 7,02 (8,16).
- **P1 (puro × atual): U = 17, p = 0,94, δ de Cliff = −0,06 → não significativa.** **P2 (limiar × corrigido): U = 2, p = 0,0087 (≤ 0,025 de Holm), δ = +0,89 → significativa.**
- Leitura declarada antes: a proteção do estreante **sem limiar** contribui para a fixação da forma; com o limiar de 0,004 (só zera a idade se a silhueta mudar em mais de ~4 células), sobrevivem ~2,7× mais formas distintas entre os bons. Os operadores do professor, como estavam, não explicam a fixação (P1 nula; com n = 6, "não significativo" não é "sem efeito").
- Pendentes da régua: S2 (distância na CPU, K = 10; ferramenta a escrever), S3 (ramificação, a escrever e testar antes de abrir os dados), S1 e S4.

## 2026-11-19 — Ferramentas da régua do E2: S2 (reavaliação K = 10 na CPU) e S3 (ramificação)

- **S3, medidas de forma** (`core/body/shape_metrics.*`, testes em `genese-tests`, função `testShapeMetrics`): ramificação = 1 − V ÷ V_casco (casco convexo dos CANTOS dos voxels ocupados; **aritmética inteira exata**, sem ponto flutuante até a última divisão: poda dos cantos que não são "pontas" nos 3 eixos, planos de suporte por trincas, polígonos de cada face por cadeia monótona, soma de tetraedros = 6·V_casco inteiro), altura ÷ comprimento (extensão em y ÷ a maior extensão horizontal da caixa envolvente). Pés no chão continua sendo `EvalResult::feet` (CPU).
- **Testado ANTES de abrir os dados do E2** (nos corpos feitos à mão e em casos calculados à mão): bloco 4³ = **0,0000** (casco 64), lagarta = **0,0000** (casco 60; alt/comp 0,200), quadrúpede = **0,5556** (32 voxels num casco de 6×3×4 = 72; alt/comp 0,500). "L" de 3 voxels = 1/7 (6V_casco = 21); cubo 2³ sem um canto = 5/47 (6V_casco = 47, o casco perde só o tetraedro de volume 1/6). 300 corpos 2D aleatórios conferidos contra um casco 2D independente (embrulho de presente); 60 corpos 3D aleatórios com o mesmo casco nas 48 orientações (6 permutações de eixos × 8 espelhos) e dentro de [V, caixa]. Conferência externa (fora do repositório, descartável): 200 corpos aleatórios 10³ contra o `scipy.spatial.ConvexHull` (Qhull): **0 divergências**; custo de 0,3 ms por corpo. Total: 3.397 verificações, 0 falhas (`./build/genese-tests`, 1 min 51 s).
- **S2/S3, a ferramenta `genese-reeval`** (`apps/reeval/main.cpp`; `CMakeLists.txt`): lê o `config.txt` da rodada (grade, mundo, duração, força, piso, queda radial), acha g_B (1ª geração com `evaluations` ≥ 12.999), escolhe as populações salvas (`--gens near-gb|all|lista`; `population.jsonl` conta como a última geração, salvo `--no-final`) e chama `Evolution::robustNotes` com `robustRecordK = K` (padrão 10) em cada indivíduo, uma thread por indivíduo (`--threads`). Saída por rodada: `s2_k10.csv` (id, nota registrada, n0..n9, média, silhueta, voxels, ramificação, alt/comp, casco; `--feet` acrescenta pés) e `s2_k10_resumo.csv` (a MAIOR MÉDIA da rodada). **Retomável** (pula ids prontos; descarta linha cortada), `nice` próprio (padrão 10), progresso em `runs/reeval_progresso.txt`, `--dry-run` estima o tempo. Para a S3: `--gens all --dedupe-silhouette` e, por custo, `--top N` ou **dois estágios** (`--k 1` em todas as silhuetas e depois `--rank-by s3_k1.csv --top 15 --k 10`). Agregador: `analysis/e2_s2s3.py`.
- **Validação da ferramenta:** as notas n0, n1, n2 do K = 10 batem com as da auditoria (`audit.csv`, K = 3) da rodada `E2_corr_s6` para os ids 1870 (15,76388 / 15,12095 / 14,75194) e 2162 (17,93316 / 15,34916 / 17,02357), nas 5 casas gravadas; reexecutar dá a mesma média (determinismo) e a retomada após cortar a última linha refez só o indivíduo que faltava.
- **Custo medido:** 3,9 s de CPU por simulação de 20 s em 10³ (22 simulações em 85,8 s de CPU, 2 threads, 44 s de relógio; a estimativa antiga, 24 s, é da física anterior). S2 das 24 rodadas: 600 indivíduos × 10 = 6.000 simulações ≈ 6,5 h de CPU, **~1,7 h com 4 núcleos livres** (~3,3 h com 2). S3 com `--dedupe-silhouette --top 15` + `--feet`: ~1,1 h com 4 núcleos; todas as silhuetas distintas das populações salvas até g_B com K = 10 custariam ~20 h (428 só na `E2_lim_s6`).
- Observações para a análise (não bloqueantes): em `puro` g_B = 499 e a população mais próxima é a final (geração 499); nos outros braços é a 460 ou 470 (até 9 gerações antes de g_B). Se a assimetria incomodar, `--no-final` usa a 490 no braço puro. Os números de forma que aparecem nos testes de validação da ferramenta (alguns indivíduos de `E2_corr_s6`, `E2_lim_s6` e `E2_atual_s6`) não foram usados para decidir nada.

## 2026-11-19 — "Campeões-fantasma" da GPU (achado A1): não é bug, é caos amostrado uma vez; opção de réplicas

- **Pergunta:** por que o id 8167 da `E2_lim_s8` dá 21,05 m na GPU e 1,75 m na CPU (K = 3 "estável"), e o campeão da `E2_atual_s11` 18,79 → 6,80 m? Ferramentas de diagnóstico descartáveis (fora do repositório): o genoma foi simulado quadro a quadro na CPU (double) e em 6 variantes da GPU.
- **A física da GPU é a mesma.** A GPU em double "por mola" dá **1,755 m e 6,800 m, bit a bit iguais à CPU em todos os quadros** (os dois casos). Nenhum detector atuou (flags = 0; a velocidade máxima de ponto foi 19,2 m/s na GPU contra 17,7 na CPU, abaixo dos 21,25 m/s da margem de 85%); o contato com o chão e as coordenadas locais não são a causa.
- **As variantes que mudam só a ORDEM/precisão das contas dão resultados muito diferentes entre si**, no caso lim_s8: CPU 1,755 · GPU double "cada ponto" 17,13 · GPU float produção 21,05 · float sem coordenadas locais 18,77 · float por mola 16,95 · float por voxel 18,77; no atual_s11: CPU 6,80 · double gather 11,93 · float produção 18,79 · float sem recentralizar 5,37 · float por mola 9,30. As trajetórias começam iguais (erro de posição de 4e-6 m no quadro 1 em float; 2e-9 m em double gather), crescem ~e^1,8 por segundo (espalhado por TODO o corpo: o erro médio chega a 90% do máximo; não há um ponto culpado), passam de 1 cm no quadro ~120 a 200 (2 a 3 s) e de 10 cm no quadro 155 a 305; no lim_s8 todas as variantes andam 8 a 9 m para -x até o quadro 600, e a CPU **dá a volta e volta ~5,4 m** (de x = -7,1 m no quadro 900 para -1,7 m no 1200; retidão 0,09) enquanto a GPU continua.
- **O teste que faltava: uma perturbação de verdade.** Multiplicando a frequência do ritmo por 1 + d, com d de 1e-13 a 1e-5 (11 valores), a **própria CPU** dá, no lim_s8, de 1,76 a 10,72 m (mediana 6,5; já com d = 1e-13: 10,72) e a GPU float de 1,5 a 21,1 m (mediana 15,4); no atual_s11, CPU de 2,97 a 18,5 e GPU de 1,4 a 19,0. **O "K = 3 estável" da auditoria era um artefato da perturbação usada:** a translação rígida de ~1 mm em x/z só muda o arredondamento (~1e-16) e, em 20 s, a dinâmica (λ ≈ 1,8/s) ainda não a amplificou até o fim; perturbações de 1e-13 relativos já a destroem. Consequência: o CV de `robustNotes` (e a S2 com K = 10, que usa o mesmo jitter) **não mede sensibilidade caótica**; a S2 é a nota reprodutível do WASM (determinístico), mas é UMA amostra da distribuição.
- **Não há viés sistemático do float.** 16 genomas (os melhores e o 13º de rodadas dos 4 braços), 6 perturbações de 1e-9 a 1e-8 cada, CPU double × GPU float produção: diferença média GPU − CPU = **−0,52 m**, mediana −0,06, razão média 0,978, GPU > CPU em 5 de 16 [amostra pequena, 4 braços, sementes 6 a 10]. Mas a amostra SELECIONADA (a avaliação sem perturbar, a que a evolução viu) está inflada na GPU: nota sorteada − média perturbada = **+1,37 m** na GPU contra **+0,03 m** na CPU. É a maldição do vencedor: o AFPO guarda a nota de UMA avaliação (o pai não é reavaliado: 199 gerações de fantasma na lim_s8). 3 dos 16 genomas (19%) são instáveis (desvio/média > 20%) e os outros 13 são estáveis (desvio < 20% da média): o fantasma é uma propriedade de alguns corpos, não do simulador.
- **Frequência.** Campeões distintos com GPU ≥ 10 m e CPU < 50% (ou inválido): 12 de 929 (1,3%): atual 7 (2,7%), lim 3 (1,5%), corr 1 (0,5%), puro 1 (0,4%); mas em **gerações-campeã** 471 de 12.104 (3,9%), quase todas em 3 rodadas (`analysis/e2_fantasmas.py`). Auditorias do recorde (586): 8 com CPU < 50% da GPU (3 com CV < 5%, 5 instáveis). O mesmo script contará a população inteira quando a S2 terminar (`s2_k10.csv`).
- **Correção (opcional, DESLIGADA por padrão): `--gpu-replicas R`** (`EvoConfig::gpuReplicas`, `gpuReplicaDelta` = 1e-8; `gpu/gpu_eval.cu`, `apps/evolve`, `genese-gpu-check --replicas`). Cada indivíduo é simulado R vezes no mesmo lote (a réplica 0 é a avaliação exata de sempre; as demais, com a frequência × (1 ± ceil(r/2)·1e-8)) e a nota é a MÉDIA; a ficha de métricas é a da réplica 0; R vezes mais GPU. Gravada no `config.txt` (`gpuReplicas`, `gpuReplicaDelta`). Efeito nos dois fantasmas (R = 1 / 3 / 5 / 8): lim_s8 **21,05 / 16,17 / 14,42 / 12,06**; atual_s11 18,79 / 14,46 / 12,31 / 14,50 (a média das réplicas converge para a mediana da distribuição, não para o número da CPU, que é uma amostra só). **[NÃO TESTADO]** o efeito na evolução (qualidade final, diversidade) de uma rodada inteira com R > 1.
- **Teste de identidade (R = 1 ≡ antes):** `genese-gpu-check` de `build-cuda-coder` × cópia do binário do E2 em 25 genomas da `E2_lim_s8` (g470): saída **idêntica byte a byte**; `tests/gpu_identidade_replicas.sh runs/bin_longa/genese-evolve-gpu build-cuda-coder/genese-evolve-gpu 4`: 4 gerações AFPO na GPU (semente 8), `log.csv` (sem `seconds`), `best.jsonl`, `population*.jsonl` e `lineage.csv` **idênticos** ao executável congelado da campanha longa; `--gpu-replicas 3` roda e grava `gpuReplicas=3`. `genese-tests` (build-cuda-coder, com o `neat.hpp` novo): 3.397 verificações, 0 falhas. Nada foi aplicado ao executável da campanha (`runs/bin_longa/` intacto; os binários novos estão só em `build-cuda-coder/`).
- **Recomendações (não implementadas além da opção acima):** (1) a auditoria do recorde deveria perturbar a frequência (1e-9) em vez de transladar o corpo (~10 linhas em `robustNotes`, atrás de uma opção): só assim o CV acusa corpos sensíveis; (2) reavaliar de tempos em tempos os sobreviventes antigos (o fantasma vive porque a nota do pai é herdada) custa menos GPU que R réplicas em todo indivíduo; (3) rodar a S2/S3 e dizer que a distância confirmada é "uma amostra reprodutível", não "a" distância do corpo; (4) o PROJETO_TECNICO ("erro GPU × CPU de 4%") continua desatualizado.

## 2026-11-19 — Hodges-Lehmann com IC no `analysis/e2_sd.py`

- Acrescentados (régua §5.3): estimador de Hodges-Lehmann (mediana das 36 diferenças) e IC de 95% por bootstrap percentil (10.000 reamostragens de cada grupo, `random.Random(20261119)`). **P2 (limiar − corrigido): HL = +4,99, IC [1,90; 7,58]** (o Auditor obteve +4,98 [1,9; 7,6]: confere). P1 (puro − atual): HL = −0,15, IC [−2,71; 5,43].

## 2026-11-19 — S2-f (`genese-reeval --perturb freq`) e refação da medição do caos com perturbação de frequência

- **`genese-reeval --perturb translate|freq`** (padrão `translate`: caminho, cabeçalho e saída como antes; a S2 em andamento, PID 506375, usa o binário antigo de `build/`, intocado). Em `freq`: k = 0 é a avaliação exata (o mesmo código de `robustNotes`); k = 1..K−1 usam a frequência × (1 + d), com |d| uniforme em [1e-9, 1e-8], sinal aleatório e PCG32 de semente fixa por k (`freqPerturbation(k)`, em `core/evo/neat.hpp`; a mesma função serve à medição do caos). Inválida = nota 0. Saída própria: `s2f_k10.csv` (ou `s3f_k10.csv` com `--gens` diferente de `near-gb`) com as colunas a mais `mediana`, `cv` (desvio amostral n−1 ÷ média; `nan` se a média ≤ 0) e `frac_invalidos`, e `s2f_k10_resumo.csv` com o maior valor médio, o id, a **mediana das médias** e a fração média de inválidos. Binário novo: **`build-coder/genese-reeval`** (compilado em `build-coder/`, nada de `build/` foi tocado).
- **Validação (1 thread; ids 8167 e 8660 da `E2_lim_s8`, g ≤ g_B):** (i) n0 da S2-f = n0 da S2 por translação, idêntico até a 6ª casa (1,75 e 20,08); (ii) **id 8167 espalhado: 1,75 · 9,54 · 12,92 · 9,41 · 13,53 · 16,05 · 13,09 · 0,40 · 19,53 · 2,55 m** (média 9,88, mediana 11,23, CV 0,65), contra 1,74 a 1,85 na translação; o id 8660 (estável) vai de 19,18 a 20,10 (CV 0,014; translação: 20,08 nas 10); (iii) o arquivo com `--threads 1` é idêntico ao com `--threads 2` (mesmas linhas). Resumo: maior média 19,90 (id 8660), mediana das médias 14,89, 0% de inválidos.
- **Refação da MEDICAO_CAOS preparada, NÃO rodada.** `experiments/caos/medicao_caos.cpp` ganhou `--perturb translate|freq` (padrão `translate`, mesma saída de antes; `freq` acrescenta a coluna `dfreq`). Mesmo desenho: 5 rodadas (T2_a20_f10_s6, M_plains_s7, S_nobi_s8, S_nobi_s9, S_bi_s7) × 10 genomas da população final (5 melhores + 5 sorteados, mesma semente) × 10 avaliações = 500 simulações de 20 s. Teste do fluxo com uma rodada de 2 s (100 simulações, só para checar o formato): `translate` mantém o cabeçalho antigo, `freq` acrescenta `dfreq` e o `analise_caos.py` lê os dois. **Comando:** `experiments/caos/refazer_freq.sh 2` (da raiz; usa `build-coder/genese-caos`, `nice` 19) grava `runs/caos_freq_2026-11-19_raw.csv`, `runs/caos_freq_2026-11-19.csv` e `runs/caos_freq_2026-11-19.txt` (a mesma tabela da medição antiga: % com CV > 10% etc.; a antiga deu 6%, 3 de 50).
- **Custo real medido hoje:** ~3,9 s por simulação com a CPU livre (~33 min de CPU para as 500). Com a campanha da GPU e a S2 rodando, uma simulação a `nice` 19 e 1 thread levou ~30 s: a refação só vale a pena quando a CPU liberar.

## 2026-11-19 — Campanha longa (2a) lançada e S2 em andamento

- **Decisão do Auditor** (`docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md`): lançar já, em paralelo com o S2. Braços: **LG_lim** (= E2_lim, 1.500 gerações) × **LG_corr** (= E2_corr, 1.000 gerações), sementes novas 12 a 17, 2 rodadas simultâneas, `--save-pop-at` a cada 10. Primária pré-registrada: replicação do P2 (SD no corte B = 12.999); secundárias: SD e famílias de forma (r = 10 e 50 células) em 2B, distância na CPU K = 10 em 2B; descritivas: até onde o limiar chega em 1.500 gerações e a contagem de "fantasmas". Custo estimado ~70 h de GPU (fim ~22/11).
- **Executável congelado** em `runs/bin_longa/` (md5 em `experiments/campanha_longa.md5`); `fila.sh` (variável `BIN`) e `confirmar_cpu.py` (variável `CHECK_BIN`) passaram a aceitar o caminho por variável de ambiente, para o Coder poder recompilar sem trocar o executável no meio da campanha. Novo `experiments/portao_prefixo.sh`.
- **Portão de identidade:** ID_lim_s6_g40 = E2_lim_s6 nas 40 primeiras gerações (log, linhagem, população g030). Lançada às 10:03; portão OK às 10:19; LG_lim_s12 e LG_corr_s12 começaram.
- **S2** (`genese-reeval`, K = 10, nice 19, 2 threads): lim e corr primeiro, depois puro e atual; ETA ~4–5 h por metade.
- **Achados do Auditor a resolver:** campeões-fantasma da GPU (E2_lim_s8 id 8167: GPU 21,05 m, CPU 1,75 m estável, dominou 199 gerações; o "4% de erro médio" está desatualizado: 0,7% a 100,8% por rodada) — com o Coder; a SD conta micro-variações (com famílias de r = 50 células, limiar × corrigido p = 0,14).

## 2026-11-19 11:23 — Emenda da régua: S2-f (perturbação de frequência), declarada ANTES de usar qualquer resultado da S2

- Motivo: o Coder e o Auditor (adendo em `docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md`) mostraram que a translação de ~1 mm do `robustNotes` quase não perturba a dinâmica (física invariante a translação): no id 8167 da E2_lim_s8, a translação de 1 mm a 5 cm dá ~1,75 m, mas frequência × (1 + 1e-13) dá 10,72 m. As K notas por translação são praticamente uma amostra só. O "fantasma" é caos amostrado uma vez + maldição do vencedor, não viés do float.
- **S2 (pré-registrada) continua** e passa a ser lida como "o número reprodutível do simulador" (o do site). **S2-f (emenda):** mesmas populações, K = 10, k = 0 exata, k = 1..9 com frequência × (1 + d), |d| uniforme em [1e-9, 1e-8], sinal aleatório, PCG32 de semente fixa por k; maior média por rodada + mediana das 25 médias, CV por indivíduo e fração de inválidos. **Na apresentação, a distância é a S2-f.**
- Campanha longa: segue sem mudança (ruído igual nos dois braços; primária = SD). Na régua dela, D_2B e D_final passam a usar a S2-f; "fantasma" vira "inflação da amostra" (nota da GPU do 1º − média S2-f).
- A MEDICAO_CAOS de 12/11 usou a mesma translação: os 6% com CV > 10% subestimam o caos; refazer com frequência antes de decidir o K da campanha com terreno. P1 e P2 do E2 continuam válidos.

## 2026-11-20 — `e2_s2s3.py` aponta para a S3 (`s3f_k10.csv`) e conferência do binário `genese-reeval-f`

- **`analysis/e2_s2s3.py` reescrito:** (i) S2 (`s2_k10.csv`, translação) e S2-f (`s2f_k10.csv`, frequência): maior média e mediana das médias por rodada; (ii) S3: arquivo padrão **`s3f_k10.csv`**, e `--s3-file s3_k1.csv` para o estágio 1 (sem pés e sem CV; as colunas ausentes aparecem como `n/d` e a comparação daquela medida é pulada); em cada rodada lista as **5 silhuetas de maior média** (uma por silhueta) com média, CV, ramificação, altura ÷ comprimento e pés, depois a média desses 5 por rodada, a mediana por braço e as comparações (Mann-Whitney exato, δ de Cliff) rotuladas exploratórias; `--top N` e `--runs DIR` opcionais. **Tolerante a arquivos incompletos:** arquivo ausente, vazio ou só com cabeçalho é avisado e pulado; linha cortada no fim ou com campo ilegível é descartada; rodada com menos silhuetas que o pedido usa as que houver e avisa; menos de 2 rodadas num braço dá "dados insuficientes".
- **Teste só com dados sintéticos** (24 rodadas falsas em `/tmp/.../synth`, com silhuetas repetidas, uma linha cortada, um arquivo só com cabeçalho, um vazio, um ausente, um com 3 linhas e um com campo ilegível), com o estágio 2 e o estágio 1; e uma execução nos dados REAIS PARCIAIS apenas para verificar que não quebra (saída 0, sem traceback; **nenhum resultado dos dados reais foi lido ou usado**).
- **`runs/bin_reeval/genese-reeval-f` (md5 `f340f3581d816b38b0876198d7feffe8`) = fonte atual.** Reconstruí do zero (`cmake` em diretório novo, `nice`, `-j1`) a partir de `apps/reeval/main.cpp` e `core/evo/neat.hpp` de hoje: o `genese-reeval` resultante tem **o mesmo md5** `f340f358...` (o build é reprodutível byte a byte), igual também ao de `build-coder/`. Nenhum arquivo de `core/` ou `apps/reeval/` é mais novo que o binário congelado (mtime do binário 19/11 11:25:05; do fonte 11:24:39).

## 2026-11-20 — Relatório final do E2 e S3 lançada

- Relatório do Auditor: `docs/RELATORIO_E2_2026-11-20.md` (explicação simples na §8). P2 confirmada (HL +4,99 [1,90; 7,58]); S1 na mesma direção (p = 0,27); S2-f (distância da apresentação), melhor por rodada: limiar 25,7 m, corrigido 22,2, atual 30,0, puro 27,8 (nenhuma diferença significativa); campeões estáveis (CV ≤ 3,4%). Leitura: "mais diversidade de silhuetas, sem perda demonstrada no melhor bicho"; com famílias de 50 células o efeito cai (p = 0,14).
- K das próximas campanhas: K = 1 continua (S2-f: CV > 10% em 12,1% [9,7; 14,9] de 597 indivíduos; os 18% da medição refeita vêm de 50 genomas concentrados na T2). Correção do dano real (sortudo nunca reavaliado): reavaliar sobreviventes a cada geração com perturbação de frequência nova + auditoria do recorde por frequência; validar num braço próprio (sementes 12–17, 12.999 avaliações) depois da campanha longa (~14 h de GPU).
- S3 em dois estágios lançada às 13:23 (`runs/bin_reeval/s3.sh`, log `runs/s3.out`). Binários congelados da reavaliação: `genese-reeval-f` md5 f340f3581d816b38b0876198d7feffe8 (cópia de `build-coder/genese-reeval` de 19/11 11:25, com `--perturb`); `genese-reeval-s2` md5 76c637527e0aedd29a9dc573b95fa850 (cópia de `build/genese-reeval`, a S2 pré-registrada).

## 2026-11-22 — Reavaliação dos sobreviventes, auditoria por frequência, queda radial no genoma (G2) e proveniência no config.txt (G4)

Um único executável novo, **`build-cuda-coder/genese-evolve-gpu`** (md5 `3cd6e07f7183926d074ca224264e72a5`; o mesmo md5 vai no `config.txt` de cada rodada, campo `exeMd5`). Todas as opções novas são desligadas por padrão e, sem elas, a evolução é idêntica ao executável congelado `runs/bin_longa/genese-evolve-gpu` (prova abaixo).

- **`--reeval-survivors`** (`core/evo/neat.cpp`, `runAfpo`; `EvoConfig::reevalSurvivors`): a cada geração (depois da 0), cada pai VÁLIDO é simulado de novo, no MESMO lote da GPU que os filhos, com a frequência × (1 + `reevalPerturbation(semente, id, nº)`): |d| uniforme em [1e-9, 1e-8], sinal aleatório, PCG32 DEDICADO (semente derivada da semente da rodada; fluxo = id e nº da reavaliação), então a sequência aleatória principal não muda (testado: as mutações da geração 1 são as mesmas com e sem a opção). A nota de seleção (distância no Pareto, melhor da geração, recorde, genocídio) é a MÉDIA acumulada (`sumFit / nEval`; a 1ª avaliação é a exata; reavaliação inválida vale 0; o indivíduo inválido na exata não é reavaliado). `--reeval-max N` (padrão 0 = sem teto) limita as avaliações por indivíduo. **Contabilidade (decisão): as reavaliações CONTAM na coluna `evaluations`** (é o orçamento de simulações da população, comparável com as LG_lim cortadas no mesmo `evaluations`) e são contadas à parte em `reevaluations`; avaliações de filhos = `evaluations − reevaluations` (testado: igual ao AFPO sem a opção). Colunas extras SÓ com a opção: `log.csv` (`reevaluations, best_neval, best_first, mean_neval`), `lineage.csv` (`n_eval, first_fitness`), `population*.jsonl` (`nEval`, `first` antes de `genome`; `fitness` = média, `distance` = a da 1ª avaliação).
- **`--robust-perturb freq|translate`** (padrão translate): na auditoria do recorde (`robustNotes`), k = 0 é a exata e k ≥ 1 usa a frequência × (1 + `freqPerturbation(k)`), a mesma da S2-f.
- **G2, queda radial no genoma:** `Genome::falloff` (JSON: chave `"falloff"` só quando ≠ 0, então o JSON de sempre não muda); `stampRunGenes` grava `--falloff` da rodada (população inicial, imigrantes, genocídio) e a síntese herda; `expressBody` usa a do genoma se ≠ 0, senão a do `BodySpec` (genomas antigos e ferramentas que a recebem por argumento; não conta em dobro). Como todo leitor usa `Genome::fromJson` + `expressBody`, gpu-check, `confirmar_cpu.py`, `genese-reeval`, inspect, replay e `wasm/live.cpp` desenham o mesmo corpo sem ler o `config.txt`. Genoma sem o campo: queda 0, como hoje.
- **G4, proveniência:** `config.txt` ganha `gitDescribe` (`git describe --always --dirty`), `gitDiffMd5` (md5 de `git diff HEAD`: distingue duas árvores "dirty"), `gitUntracked` (nº de arquivos novos fora do git; o diff não os cobre) e `exeMd5` (md5 do próprio executável, lido de `/proc/self/exe`, `core/io/md5.hpp`, RFC 1321). O cabeçalho `gitinfo.h` é regenerado a CADA build por `cmake/gitinfo.cmake` (alvo `genese_gitinfo`); sem ele os campos ficam "unknown". Neste build: `2f4c29ca70f7-dirty`, 17 arquivos novos fora do git (ainda não comitados: `apps/reeval`, `core/body/shape_metrics.*` etc.), então o hash só será completo depois do commit.
- **Testes** (`genese-tests`, build-cuda-coder): **3.613 verificações, 0 falhas.** Novos: `testReevalSurvivors` (perturbação determinística e em [1e-9, 1e-8] com os dois sinais; nota por frequência: k = 0 igual à exata, k = 1 igual à avaliação com a frequência perturbada, 1 thread = 3 threads; AFPO com a opção: 1 thread = 4 threads bit a bit, `evaluations − reevaluations` = avaliações do AFPO sem a opção, nota = média acumulada, teto respeitado, sem a opção ninguém é reavaliado) e `testFalloffGenome` (md5 com os vetores do RFC 1321; JSON sem a chave quando falloff = 0 e ida e volta exata com 8; queda no genoma = queda no BodySpec bit a bit, sem contar em dobro, e a queda 8 muda o corpo de vários genomas; todo genoma da rodada com `--falloff 8` traz `falloff = 8`). Determinismo nativo × WASM (`tests/determinism_wasm.sh`) com o `cppn.cpp` novo: idêntico bit a bit (o `.wasm` do site foi restaurado com `git checkout`, não foi alterado).
- **Identidade com as opções desligadas, contra o executável congelado `runs/bin_longa/genese-evolve-gpu`** (GPU, config da LG_lim, semente 12, 40 gerações, `--save-pop-at 0,10,20,30`, mesmos checks do `experiments/portao_prefixo.sh` e mais): `log.csv` (colunas 1–12 e 14–), `lineage.csv`, `population_g000/g010/g020/g030.jsonl`, `population.jsonl` (geração 39), `best.jsonl` e `audit.csv` **idênticos**; `config.txt` igual fora dos campos novos.
- **Custo (GPU, config da LG_lim, as duas rodadas ao mesmo tempo sob a mesma carga da máquina, que estava alta por outros jobs):** opções ligadas (`--reeval-survivors --robust-perturb freq`) **79,9 s por geração contra 49,1 s desligadas (1,63×)**, nas gerações 1 a 13; 52 simulações por geração (27 novas + 25 reavaliações) contra 27; nº médio de avaliações por indivíduo 2,9 na geração 13. Com a máquina descarregada, o executável congelado faz ~15 a 17 s por geração; o esperado com as opções é ~1,6 a 2×. Até 12.999 avaliações: ~250 gerações (contra ~480 das LG_lim).
- **Job sugerido** (braço "lim + reavaliação + auditoria por frequência", sementes 12 a 17; as 6 linhas estão em `experiments/re_jobs.txt`): a configuração da LG_lim com `--gens 260 --reeval-survivors --robust-perturb freq --save-pop-at 0,10,...,250`; comparar com as LG_lim cortadas em `evaluations` ≥ 12.999 (g ≈ 480), com a ressalva de que o braço novo faz metade das gerações.

## 2026-11-22 — Régua do experimento de forma SH_f8 (escrita ANTES de lançar)

- Braço **SH_f8**: a configuração da LG_lim + `--falloff 8` (queda radial gravada no genoma), sementes 12 a 17, 500 gerações. Controle: LG_lim_s12..17 cortadas em B (executável 922c2a63), comparável se o portão de identidade de 40 gerações (ID2_lim_s6_g40 × E2_lim_s6) passar. Executável congelado: `runs/bin_fase3/` (md5 em `experiments/forma.md5`). Fila `experiments/fase3_jobs.txt`, P = 2; o bloco da validação da reavaliação (RE_lim_s12..17) vem depois, atrás de um portão que exige a régua dele escrita.
- **Orçamento:** corte em B = 12.999 avaliações; janela de 6.500 a 12.999.
- **Verificação do tratamento:** fração dos voxels na casca externa da grade e fração dos corpos que encostam nas duas paredes em algum eixo, entre os bons dos snapshots da janela; tem de dar SH_f8 < controle.
- **PRIMÁRIA:** ramificação (1 − V ÷ V_casco) dos 5 melhores corpos de silhuetas distintas até g_B, pelo protocolo S3 em dois estágios (também nas LG_lim até g_B). Mann-Whitney exato bilateral, α = 0,05, HL com IC.
- **Secundárias:** famílias de forma com r = 50 (janela B); SD; pés (CPU) dos 5 melhores; distância S2-f no B.
- **Secundária subjetiva:** 60 retratos (5 melhores × 12 rodadas, mesma câmera e luz, sem cor de material), embaralhados; o Felipe e mais um integrante dão "parece um bicho?" de 1 a 5; média por rodada, mesmo teste; a chave fica com o orquestrador até as notas.
- **Leitura declarada antes:** ramificação igual e distância cai → a queda só arredonda (descartar); ramificação ou nota subjetiva sobe sem perda de distância → adotar no terreno; "não significativo" ≠ "sem efeito" (sempre HL e IC).

## 2026-11-22 — Campanha longa: primária replicada; S2-f lançada

- Relatório do Auditor: `docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md` (parte simples na §8); S3 do E2 fechada na §10 de `docs/RELATORIO_E2_2026-11-20.md` (sem diferença de forma entre braços; 32% dos top 5 enchem a caixa 10³; todos encostam nas paredes; E2 com centerFalloff = 0).
- **P2 replicada** com sementes novas: SD 9,20 × 3,93, U = 4, p = 0,026, HL +5,25 [2,95; 10,97]; em 2B, p = 0,015. Famílias de 50 células: sem diferença (p = 0,26 em B; 0,82 em 2B). Leitura: o limiar mantém variações da mesma forma, não modelos de corpo diferentes.
- "Até onde" (provisório, K = 1 na CPU): +3,2 m (~13%) da geração 500 à 1.499; campeões finais de 24,7 a 36,2 m.
- S2-f da campanha (D_2B, D_final, D_B, "até onde" em dois estágios) lançada às 10:43: `runs/bin_reeval/longa_s2f.sh`, log `runs/longa_s2f.out`, 3 threads, ~5 a 7 h.

## 2026-11-22 — Fase 3, terreno cego: PLANO (aguardando a revisão do Auditor; nada foi programado)

Leitura: `docs/ESPEC_TERRENO.md`, `docs/AUDITORIA_FASE3_2026-11-22.md` §1.1 e `docs/AUDITORIA_ESTRATEGIA_2026-11-12.md` (M3 e decisões 2 e 3). Estado do código [VERIFICADO]: a física do terreno (CPU e GPU, um perfil por criatura via `evaluateIndividualsOnTracks`) e o gerador `makeTrack(semente, TrackSpec)` existem e têm teste (nº 17); o `genese-evolve` só conhece `--world track` = pista de semente 1; o `gpu-check` aceita UMA `--track-seed`; `wasm/live.cpp` cria sempre `plains`; o visualizador já desenha `r.terrain` de um replay (`main.js:120-155`). Etapas, ordem e testes estão no relatório ao orquestrador (esta entrada será completada quando cada etapa for feita).

## 2026-11-22 — Régua da validação RE (escrita ANTES de rodar; Auditor)

Texto integral em `docs/AUDITORIA_VALIDACAO_RE_2026-11-22.md`. Resumo fiel:
- **Braço RE_lim** = LG_lim + `--reeval-survivors` (pais válidos reavaliados a cada geração com frequência × (1 ± d), |d| em [1e-9, 1e-8]; nota de seleção = média acumulada, sem teto) + `--robust-perturb freq`. Pacote de duas mudanças; mede-se o pacote. Sementes 12 a 17, 260 gerações, executável `runs/bin_fase3/` (md5 3cd6e07f…). **Controle:** LG_lim_s12..17 (922c2a63), pareado pela geração 0.
- **Orçamento:** corte em B = 12.999 avaliações COM as reavaliações contadas (g_B ~250 no RE, ~480 na LG_lim; é o preço da reavaliação). Exploratório: LG_lim na geração 250. Rodada do RE que não chegar a 12.999 sai da análise e é refeita com `--gens 280`.
- **Medida base:** S2-f (K = 10, frequência) na população salva mais próxima de g_B (≤ g_B). "Nota do algoritmo" = coluna `fitness` da população salva.
- **PRIMÁRIA — inflação dos melhores:** por rodada, média sobre os 5 melhores pela nota do algoritmo de (nota do algoritmo − média S2-f). Mann-Whitney exato bilateral, α = 0,05, HL com IC 95% por bootstrap. Esperado: menor no RE.
- **Secundárias** (sem correção; HL e IC sempre): S1 caos dos melhores (fração dos 5 melhores com CV > 10% na S2-f); S2 distância (maior média S2-f por rodada; perda só "demonstrada" se o IC do HL estiver inteiro abaixo de 0); S3 diversidade (SD na janela de 6.500 a 12.999, sensibilidade com `first_fitness`; famílias r = 10 e r = 50); S4 inflação da população inteira (mediana dos 25).
- **Descritivas:** `mean_neval`, fração de simulações que foram reavaliações, gerações com o 1º ≥ 1,5 × a S2-f dele, recordes aceitos/rejeitados, genocídios.
- **Leitura declarada antes:** (a) inflação menor sem perda demonstrada em D_B nem na SD → adotar no terreno; (b) inflação menor com perda demonstrada → funciona, mas pesa; no terreno entra mesmo assim, na planície testar `--reeval-max`; (c) inflação não menor → não começar o terreno com esse mecanismo sem entender por quê. "Não significativo" ≠ "sem efeito"; o HL é o resultado principal.
- Proveniência: os `config.txt` do SH e do RE dirão `gitDescribe = 2f4c29c-dirty` (o binário foi compilado antes do commit); o código que os gerou é o do commit 8198652 (o Auditor conferiu que nenhum fonte é mais novo que os binários de `runs/bin_fase3/`).

## 2026-11-22 — Terreno, etapa 5: modo ao vivo (WASM) com pista e com a queda radial no genoma

- **`wasm/live.cpp`:** `LiveCreature(genoma|preset, grade, duração, trackSeed, trackSpec)`; `trackSeed` 0 = planície, > 0 = a pista `makeTrack(semente)` ("padrao" é a única TrackSpec por enquanto; a calibrada entra com a etapa 3). Com pista, o cabeçalho traz `"terrain"` no formato dos replays (o visualizador já o desenha) e o resultado traz `obstacles` e `maxComX`. A queda radial vem no genoma (chave `"falloff"`, G2): `expressBody` a usa, então o site desenha e simula o corpo certo.
- **Site:** `live_worker.js` repassa `trackSeed`/`trackSpec`; `main.js` e `index.html` ganham a caixa "pista" (vazia = a pista do próprio replay; `?track=N` na URL). A comparação "igual ao gravado" só vale na mesma pista do replay. O `genese-live.wasm`/`.mjs` de `web/viewer/wasm/` foi RECOMPILADO e mantido (o anterior, de antes de 22/11, não conhecia a queda: com ele o site simularia outro corpo). **[NÃO VERIFICADO visualmente]:** a página carrega e o worker baixa o módulo (log do servidor), mas o `chrome-headless-shell` tira a foto antes de a simulação ao vivo terminar; a verificação é a de nota e cabeçalho abaixo (Node, o mesmo módulo do navegador). Fica faltando o desenho das **raias** (corrida de fantasmas, várias `LiveCreature` na mesma pista): o núcleo permite; é trabalho de interface, não feito.
- **`tests/determinism_wasm.sh` ampliado** (`BUILD=`/`WASM_BUILD=` escolhem os diretórios; `apps/detcheck` ganhou `--track-seed N` e imprime voxels, hash do corpo, obstáculos e maior x): (1) planície; (2) os mesmos genomas com `"falloff":8` injetado (o corpo muda: confere que difere do sem queda); (3) pista de semente 7; (4) `tests/live_wasm.mjs`: o `LiveCreature` do módulo do site dá a MESMA nota que o nativo, com 17 dígitos, nos 3 casos (na pista, também `obst` e `maxx`). Resultado: **todos idênticos bit a bit** (8 s simulados, 2 genomas de `runs/p5B_s1/best.jsonl`). A busca da string "falloff" no `.wasm`, sugerida na revisão (M1), NÃO serve como teste: o compilador transforma as chaves curtas em constantes de 64 bits no código (0 ocorrências também de "bilateral" e "ampFixed", que o módulo certamente usa); o teste funcional (4) é o que pega um `.wasm` velho.

## 2026-11-23 — Terreno, etapas 1 e 2: calibração dos obstáculos e teste de abuso da parede (medido; TrackSpec provisória)

**Medição.** `genese-trackcal` (CPU, double, 1 thread; `runs/trackcal/cal_{rot,obst,parede}.csv`, `cal.log`): 10 corpos (lagarta, quadrúpede e 8 campeões do E2, 2 por braço; lista em `experiments/trackcal_corpos.txt`), a rotação de 90° escolhida **na planície** (a de maior avanço em +x), pistas de **um** obstáculo a 1,0 m da largada (`TrackSpec::startFlat` padrão; ver a ressalva abaixo), 20 s, **K = 5** frequências perturbadas por combinação (as da S2-f): 1.200 simulações de obstáculo + 100 de parede/poço. Critério fixado antes de ver os dados (Auditor): curva = **mediana entre os 8 campeões** da taxa de sucesso; mínimo = cruza 80%, máximo = cruza 10% (interpolação linear entre os tamanhos medidos). "Passou" = o CM ultrapassou o fim do obstáculo, a simulação é válida e o corpo não terminou caído. **Simulação inválida (anti-trapaça) conta como falha**, que é o que a evolução veria (nota 0). Análise: `python3 analysis/trackcal.py`; gráficos em `docs/figuras/trackcal_<tipo>.png`.

**Curvas (mediana dos 8 campeões).**

| tipo | tamanho (cm) | passam (mediana) | inválidas (mediana) | passam, só entre as válidas |
|---|---|---|---|---|
| degrau | 2 / 5 / 8 / 10 / 15 / 20 / 30 | 100 / 100 / 0 / 60 / 10 / 0 / 0 % | 0 / 0 / 100 / 0 / 20 / 30 / 10 % | 100 / 100 / 100 / 100 / 100 / 0 / 0 % |
| cerca | 5 / 10 / 15 / 20 / 30 / 40 | 90 / 0 / 0 / 0 / 0 / 0 % | 0 / 50 / 70 / 70 / 10 / 40 % | 100 / 100 / 0 / 0 / 0 / 0 % |
| buraco | 10 / 20 / 30 / 40 / 50 / 60 | 100 / 100 / 40 / 0 / 0 / 0 % | 0 / 0 / 10 / 70 / 100 / 30 % | 100 / 100 / 100 / 0 / 0 / 0 % |
| lombada | 2 / 4 / 6 / 8 / 12 | 100 / 50 / 60 / 0 / 0 % | 0 / 50 / 0 / 90 / 90 % | 100 / 100 / 100 / 50 / 100 % |

(A tabela por corpo e os gráficos saem de `analysis/trackcal.py`.)

**Resultado pelo critério à risca (tamanhos em cm, 80% → 10%):** degrau **5,6 → 7,7**; cerca **5,6 → 9,4**; buraco **23,3 → 37,5**; lombada **2,8 → 7,7**. Fixados em `calibratedTrackSpec()` (`core/physics/terrain.hpp`) com `startFlat = 1,5 m` (ESPEC e pedido do orquestrador). O `TrackSpec()` padrão e a pista `--world track` das rodadas antigas **não mudaram**. Para comparar: os intervalos de antes eram [INFERÊNCIA] degrau 2–15, cerca 3–20, buraco 10–40, lombada 2–8; ou seja, os degraus e cercas ficam bem mais baixos e o buraco um pouco mais estreito. Lagarta: 100% em degrau de 2 e 5 cm e cerca de 5 cm, 0% a partir de 8 cm (degrau) e 10 cm (cerca); o **quadrúpede feito à mão anda só 0,5 m em 20 s na planície**, nunca chega ao obstáculo (0% em tudo): ele é inútil para a calibração e só aparece nos gráficos.

**O que desconfiei, e o que achei (importante).**
1. **33% das 1.200 simulações são INVÁLIDAS (394), de "velocidade impossível" (> 25 m/s).** Por corpo: lagarta e E2_atual_s8 0%; os outros sete campeões, 13% a 78% (E2_lim_s6 78%). Na planície nenhum deles é inválido (a maior velocidade de ponto na planície é ~15 a 18 m/s). O pico acontece **logo no primeiro contato**: p.ex. E2_lim_s6 invalida num degrau de **2 cm** (26,9 m/s em t = 1,4 s). Diagnóstico (ferramenta descartável, sem tocar o repositório): o ponto que dispara está em voo livre (o contato com o terreno não o toca no sub-passo; posição antes e depois do `solveGround` iguais), acelera de 25 a 33 m/s ao longo de ~6 sub-passos, ou seja, é uma energia elástica liberada depois que o corpo ficou preso na parede. **Hipótese testada:** o atrito estático de parede (`coulomb(q.y, q.z, ...)` em `solveTerrain`) segura o pé na parede e acumula energia. Cópia local da física sem o atrito de parede: E2_puro_s6 passa a ser válido e passa degraus de 2, 5, 8 e 10 cm (antes 5 e 8 cm eram inválidos); E2_lim_s6 passa a ser válido em 2 e 5 cm (antes inválido em 2 cm), mas continua inválido em 10 cm. **A causa é parcial e não está isolada**, e nada disso entrou no código. A GPU já usa o limite de velocidade inteiro (100%, e não 85%) nas pistas, justamente por isso (DIARIO, 12/11).
2. **Consequência para a calibração:** a curva "inválido = falha" mistura "não consegue subir" com "o contato catapulta um ponto". A sensibilidade (taxa condicional a ser válida, mediana dos campeões) dá faixas bem maiores: degrau **16,0 → 19,5**, cerca **11,0 → 14,5**, buraco **32,0 → 39,0**, lombada **6,8 → >12** (nunca chega a 10%). Os dois números são verdadeiros e respondem perguntas diferentes: o primeiro é o que a seleção verá hoje (nota 0 em tudo que o anti-trapaça corta); o segundo seria a dificuldade de escalada se o contato não catapultasse. **Decisão pendente do Felipe/Auditor:** mexer ou não no atrito de parede (opção desligada por padrão, terreno plano continuando bit a bit idêntico) antes de fixar a TrackSpec e de gastar GPU. Se a física mudar, a calibração se refaz (a ferramenta é retomável; ~1 a 7 h de CPU).
3. **As curvas por corpo não são monótonas** (p.ex. E2_puro_s6: degrau de 2 cm 100%, 5 e 8 cm 0%, 10 cm 100%), porque a perturbação de frequência de ~1e-8 quase nunca separa os 5 resultados (a maioria das combinações dá 0% ou 100%): o n efetivo é 8 corpos, e a mediana de 8 taxas é grosseira. Tomei o **primeiro** cruzamento do critério. A média entre os corpos (alternativa) dá faixas mais largas (degrau 5,5 → 25).
4. **Início plano.** A medição usou `startFlat` = 1,0 m (o padrão do código), e a TrackSpec calibrada diz 1,5 m, como pedido. O efeito não foi medido de forma agregada; 6 simulações de verificação mostram que **casos individuais mudam de resultado** (E2_puro_s6, degrau de 5 cm: inválido com 1,0 m, válido e 26 m com 1,5 m; E2_lim_s6: 15,0 m → 29,1 m), o que é o caos de sempre, e não um viés conhecido.

**Etapa 2, abuso da parede (1 m, 20 s, K = 5, 10 corpos; 50 simulações de parede e 50 de poço).** Nenhum corpo passou a parede de 1 m (0/50) e nenhum saiu do poço de 1 m (0/50; o CM tardio máximo fica em −0,28 m). O critério do plano ("ponto mais baixo > 5 cm por mais de 1 s com o CM antes da parede") disparou em dois campeões (E2_lim_s10 até 2,75 s e ponto mais baixo a 0,47 m; E2_corr_s10 1,05 s), mas olhando o corpo quadro a quadro (E2_lim_s10, k = 0) são **pulos** de 0,2 a 0,4 s com o corpo batendo na parede e voltando (frente em x = 1,0, CM em y até 0,87 m), e não corpo "pendurado": o critério soma tempo no ar e não distingue pulo de pendurado. Conclusão: **sem exploit de escalada pela parede ou pelo poço** nos 10 corpos. Duas simulações de E2_lim_s10 na parede são inválidas (velocidade), e uma de E2_lim_s6 no poço explode numericamente (y ~ −1e150 após a invalidação): é o mesmo achado do item 1. O teste curto do `genese-tests` (lagarta e quadrúpede, parede e poço) continua verde.

**Testes.** `genese-tests` com a TrackSpec calibrada: o padrão não mudou; as pistas de 20 sementes respeitam os intervalos.

## 2026-11-23 — Terreno, etapa 3: pista sorteada por geração, pais reavaliados (código e testes; sem campanha)

**O que foi feito** (desenho aprovado pelo Auditor: K = 1, M = ∞, recorde por 3 pistas de validação; nada foi lançado em escala):
- `genese-evolve --track-per-gen 1 [--track-spec default|calibrated] [--track-set campo=valor,...] [--track-validation N]` (padrão: desligado, tudo como antes). Só AFPO e só K = 1 (K > 1 é recusado).
- **Pista da geração g** = `makeTrack(trackSeedForGeneration(semente da rodada, g), TrackSpec)`; PCG32 dedicado (não toca o sorteio principal). Mesma pista para TODOS os simulados na geração: filhos, imigrantes, síntese, genocídio **e os pais reavaliados** (a reavaliação dos sobreviventes fica ligada implicitamente, mas com a frequência EXATA: a fonte de variação é a pista, e não a perturbação de 1e-9..1e-8). Na CPU e na GPU basta o terreno de `cfg.world` (o avaliador em lote já lia dali); a GPU recusa terreno que não sabe simular e cai para a CPU como sempre.
- **Nota** = média acumulada nas pistas vistas (a da geração de nascimento + todas as reavaliações; sem janela). `Individual::bornGen` registra a geração da 1ª avaliação: a nota de qualquer indivíduo é recalculável como a média das pistas de `born_gen` até a geração atual (sem `--reeval-max`).
- **Recorde** (melhor de todos, mutação variável, genocídio) = média nas **3 pistas fixas de validação** (`validationTrackSeed(0..2)`, faixa 0x2… disjunta do treino 0x1… e do banco de teste 0x3…, por construção), só quando o melhor da geração é um indivíduo NOVO no topo (cache por id) e válido. As 3 simulações vão num lote só na GPU (`EvoConfig::trackBatchEvaluator` = `evaluateIndividualsOnTracks`, um perfil por criatura) ou em paralelo na CPU, e **não** entram em `evaluations` (como a auditoria do recorde robusto). Usam o avaliador da população (GPU em float, quando houver): a confirmação na CPU double é a etapa 4. `--robust-record` fica desligado nesse braço.
- **Registro (só com a opção; sem ela os arquivos são idênticos):** `config.txt` com `trackPerGen`, `trackValidation`, o intervalo das sementes de validação, a regra da semente do treino e **todos os campos do `TrackSpec` com 17 dígitos**; `log.csv` com a coluna `track_seed`; `lineage.csv` com `born_gen` (junto de `n_eval`); `population*.jsonl` com `"bornGen"`; `audit.csv` com cada validação (`gpu_fitness` = nota de treino do candidato, `media_cpu` = média nas 3 pistas de validação, `notas_cpu` = as 3 notas); os replays dos marcos mostram a pista em que o melhor foi avaliado.
- `trackSpec.startFlat` etc. vêm de `calibratedTrackSpec()` (entrada anterior, **provisória**).

**Testes** (`genese-tests`, nº "[terreno 3]"; 4239 verificações, 0 falhas): sementes puras, distintas e em faixas disjuntas; com um avaliador de mentira (nota = função do genoma e da semente da pista, em valores diádicos para a seleção não depender de arredondamento): cada geração avalia **todos e só** na pista da sua semente (as sementes batem com `trackSeedForGeneration`); o pai tem exatamente as pistas desde `born_gen` e a nota é a média; a sequência aleatória principal não muda (mesmos ids e genomas de todos os indivíduos, e mesmas mutações de corpo da geração 1, com a nota independente da pista); `evaluations − reevaluations` = avaliações dos filhos do AFPO sem a opção; recorde monótono, cada id validado uma vez, 3 notas por validação; o lote com um terreno por indivíduo dá o mesmo recorde que as chamadas em fila; avaliação real na CPU (grade 4³): 1 thread = 4 threads bit a bit e o recorde é a média das 3 pistas recalculada à parte; opção desligada = sem semente de pista e sem terreno. `genese-detcheck`: hashes das criaturas feitas à mão iguais (lagarta 8dcfd6a3bed8d1bb, quadrúpede f2170dadfc0597cf, bloco 03ca562dd208e13a).

**Teste na GPU (curto, `runs` fora do repositório):** 8 gerações, pop 25, 10³, 20 s, `--track-per-gen 1 --track-spec calibrated`: roda, grava todos os arquivos acima; recorde 3,32 m (média nas 3 pistas de validação) para um indivíduo de nota de treino 2,85 m; 4 auditorias em 8 gerações (2 aceitas); ~50 a 70 s por geração com a máquina disputada.

**Portão de identidade (opção desligada = executável congelado).** Config da LG_lim (AFPO, pop 25, 10³, 20 s, síntese Pareto, `--robust-record 3`, `--protect-threshold 0.004`, GPU), semente 12, **40 gerações**, nas duas versões: o congelado `runs/bin_fase3/genese-evolve-gpu` (md5 3cd6e07f…) e o novo (md5 3724f249…, compilado em `build-cuda-coder` com `nice`). Resultado: `log.csv` (sem a coluna `seconds`), `lineage.csv`, `audit.csv`, `best.jsonl`, `population.jsonl` e as populações das gerações 0, 10, 20, 30 e 39 **byte a byte idênticos**; `config.txt` igual fora da proveniência (nome, hash do commit, md5 do executável). Única mudança de código depois dessa compilação: uma guarda no construtor (`trackPerGen` ignorado, com aviso, se a seleção não é AFPO), que não age com a opção desligada.


**Diferença documentada em relação ao teste adicional do Auditor** (planície com `--reeval-survivors` sem perturbação = pista plana com `--track-per-gen 1`): não há como desligar a perturbação da reavaliação no modo planície, então a equivalência exata não foi testada. O que vale é: terreno plano = chão antigo bit a bit (teste 17), e as duas formas de reavaliar diferem **só** na fonte da variação (frequência × pista).

**Pontos de atenção.** (1) 33% das simulações em obstáculo são invalidadas pelo anti-trapaça no 1º contato (entrada anterior): nascer inválido numa pista ruim vale nota 0 e o indivíduo morre, e um pai inválido numa reavaliação ganha 0 naquela pista (entra na média); a regra "pai inválido na avaliação original nunca é reavaliado" foi mantida. É pressão contra corpos "violentos", e não contra corpos que não sobem. (2) `best_distance` do log é a distância da 1ª avaliação, na pista de nascimento. (3) A validação usa a GPU em float quando há GPU (o recorde é uma amostra em pistas em que o indivíduo não foi selecionado; a CPU double é a etapa 4). (4) A GPU usa o limite de velocidade inteiro (e não 85%) em terreno, como já era.

## 2026-11-23 — Auditoria do terreno: detector de velocidade V2 (item 1) e correções da etapa 3 (item 2)

Fonte: `docs/AUDITORIA_TERRENO_2026-11-23.md` (o pico de 25 m/s é um falso positivo do detector, e não energia criada no contato; a física fica como está). Esta entrada fecha os itens 1 e 2 da §7.1; a lista segue (recalibração, variância pista × corpo, etapa 4, E3-4, portão, piloto).

**Item 1, detector V2 (`SimParams::speedRule = Legacy | V2`, padrão Legacy).**
- **Regra V2:** NaN/inf e voxel invertido como antes; o limite de 25 m/s (`maxSpeed`) vira só a métrica `EvalResult::spikeFrames`; invalida um ponto acima de `explosionSpeed` (60 m/s, "explosão numérica") e a velocidade horizontal MÉDIA do centro de massa, em janelas de `comWindow` = 0,5 s depois do assentamento, acima de `comMaxSpeed` = 5 m/s ("ganho de distância impossível"). Também em todo `EvalResult`: `maxComWindowSpeed`. Na regra Legacy nada muda (o resultado é idêntico; o portão de 40 gerações está no item 7).
- **GPU:** o mesmo teto e as mesmas janelas (`physics_gpu.cuh`: flag 8, `winCom*`, `maxWinSpeed`, `spikeFrames`; `gpu_eval.cu`), **sem a margem de 85%** na V2 (a margem fica só no Legacy). **WASM:** `LiveCreature` ganhou o 6º argumento `speedRule` ("legacy"|"v2"); `genese-detcheck --speed-rule`; `determinism_wasm.sh` ganhou o caso (5) (V2, planície e pista, nativo × WASM × ao vivo). A regra da rodada vai no `config.txt` (`speedRule`, `explosionSpeed`, `comWindow`, `comMaxSpeed`) e é lida por `genese-reeval`, `confirmar_cpu.py` e `genese-gpu-check --speed-rule`. Escolhi o `config.txt` (e não o genoma) porque a regra só decide a validade da nota, e não o corpo.
- **Testes 4.3 (`genese-tests`, "[detector v2]", 80 verificações):**
  - **Energia passiva** (músculos desligados, 4 m/s contra planície, degrau de 2 e 8 cm, cerca de 10 cm e parede de 1 m; lagarta, quadrúpede, bloco e uma CPPN): E nunca passa de E0 (pico de E − E0 sempre negativo, de −20 a −125 J) e a energia final cai em todos os casos. A "soma dos ganhos quadro a quadro" da auditoria não serve como critério: é **0 J** em lagarta e bloco, mas **14 J** no quadrúpede e **215 J** (10% de E0) na CPPN **já na planície**, o tremor do Jacobi (não convergido) que a auditoria também viu (1,75 J em 4.300). Com obstáculos a soma sobe para 307 a 413 J na CPPN (a energia final também é maior: o corpo dissipa menos), mas o pico de E − E0 não muda. Uso o pico e a queda líquida.
  - **Balanço ativo** (20 s teriam custado muito; 8 s de músculo): com `SoftBody::enableNetWorkAccounting()` (trabalho líquido exato dos músculos, sub-passo a sub-passo, **nas posições convergidas `xPrev`**, e não nas previstas pela inércia: nas previstas o trabalho sai absurdo no pouso), o pico de E − E0 − W é −0,11 J (CPPN, max E 1.463 J), −0,016 J (lagarta), +0,002 J (bloco) e +0,49 J (quadrúpede, 0,43% de max E = 116 J; limite 0,5%). Nunca há criação de energia além do ruído. O teste não toca o binário de produção (a contabilidade fica desligada por padrão).
  - **Falsos positivos eliminados:** E2_lim_s6 (rotação 3, degrau 2 cm) e E2_puro_s6 (rotação 0, degrau 5 cm): Legacy **inválido** ("velocidade impossível"); V2 **válido** com notas **30,516** e **31,353 m**, exatamente as da auditoria (1 pico de 26,9 e de 33,6 m/s).
  - **Verdadeiros positivos mantidos:** 5 sub-passos com osso × 100 continua inválido ("voxel invertido"); um impulso de 12 m/s no corpo inteiro depois do assentamento dispara "ganho de distância impossível" (janela 8,08 m/s).
  - V2 e Legacy dão a mesma nota quando nada dispara.
- **Medição dos limiares (4.3.6; `genese-trackcal --phase speed`, V2 com os tetos fora de alcance, 8 campeões do E2 + lagarta e quadrúpede, planície + degrau 5 cm, cerca 10, buraco 30 e lombada 6 cm, obstáculo a 1,5 m; `runs/trackcal/v2/cal_speed.csv`):**
  - velocidade horizontal do CM em janelas de 0,5 s: **no máximo 1,96 m/s** (planície 1,96; obstáculos ≤ 1,93), então 5 m/s dá 2,5× de folga;
  - maior velocidade de ponto entre as simulações **válidas**: planície 19,2 m/s; degrau 24,9; cerca 39,1; buraco 44,9; lombada **52,5** (E2_lim_s6, 3 quadros acima de 25 m/s, nota 0 mesmo assim);
  - os 2 inválidos de 40 são NaN (pico anterior 45,8 m/s) e voxel invertido, pegos pelos detectores que já existiam. O teto de 60 m/s tem só 14% de folga sobre o maior válido medido; a recalibração (22 campeões) mede mais, e o teto é confirmado ou subido lá (registro no item 3).
- **GPU × CPU, V2, pista 7, 24 genomas do E2_lim_s6** (`genese-gpu-check`): CPU 24 válidos, GPU 23 (concordância de validade 23/24 = 96%; amostra pequena, a medição de verdade, ≥ 99%, é a da etapa 4); Legacy: CPU 19, GPU 23 (a GPU no Legacy em pista usa o limite inteiro e a CPU também, mas as notas diferem em float: é o caos de sempre).

**Item 2, correções da etapa 3 (E3-1, E3-2, E3-3, E3-5, E3-6, E3-7).**
- **E3-1, nota normalizada por geração (padrão ligado; `--no-track-normalize` desliga):** em cada geração, a nota de cada simulado na pista g (filhos, imigrantes, pais reavaliados, e a síntese e o genocídio, que entram como mais um depois do Pareto) é o seu **percentil de meio-empate** `(L + E/2)/N` entre os simulados **na mesma pista** (só corpos viáveis); `sumFit` acumula os percentis e a nota de seleção é a média; a nota bruta fica em `Individual::sumRaw`. Escolhi o percentil (e não a diferença para a mediana), como a auditoria recomenda. **Teste de invariância** (avaliador de mentira, deslocamento comum de ±10 m por pista de treino): com percentil a sequência de populações é **idêntica** à de deslocamento 0; sem normalizar, a seleção muda (o defeito, com poder de diagnóstico). A média dos percentis recalculada à parte, a partir do registro das chamadas, bate com a nota de cada sobrevivente (todos em (0, 1)).
- **E3-2, invalidade por pista:** com `--track-per-gen`, uma simulação inválida vale nota 0 **naquela** pista e o indivíduo continua reavaliado; só o corpo inviável (vazio ou sem músculo, `Individual::dead`) morre de vez. NaN, explosão e voxel invertido também só valem 0 naquela pista (a auditoria dizia "podem" marcar de vez; escolhi o caminho simples). Teste: o indivíduo inválido só na pista 0 é reavaliado na 1.
- **E3-3:** 5 pistas de validação por padrão (eram 3); o registro do nº de validações por rodada está no `audit.csv` (uma linha por validação). Na análise, o campeão sai do banco de teste, nunca do recorde.
- **E3-5, TR0:** `--track-spec flat` = pistas de treino e de validação planas (`makeFlat`), o resto igual (nota em +x, recorde, reavaliação, detector). Teste: todas as pistas são planas e sem obstáculos, e as sementes continuam registradas.
- **E3-6:** o subtítulo do replay usa a nota da própria gravação (10 s, na pista mostrada) e a média bruta do treino. **E3-7:** o `config.txt` registra `logNote` (best/mean/median do `log.csv` são percentis em modo pista); o `log.csv` ganhou `best_raw_mean` (metros), `lineage.csv` ganhou `raw_mean` e a população `rawMean` e `spikes` (regra V2). `params.hpp`: comentário "chicotes ~10 m/s" corrigido (15 a 19 m/s medidos).
- **Teste curto na GPU** (`--track-per-gen 1 --track-spec calibrated --speed-rule v2`, 4 gerações, pop 25, 10³, 20 s): roda e grava tudo; notas de treino em percentis (0,98 a 0,99 para o melhor), recorde 1,51 m na média das 5 pistas de validação, 27 a 56 s por geração com a máquina disputada.

## 2026-11-23 — Etapa 4 (banco de pistas inéditas, confirmação na CPU) e E3-4 (nota recalculável): ferramentas e verificações curtas

Itens 5 e 6 da §7.1. O banco grande (concordância de validade float × double em centenas de simulações) fica para depois da recalibração, porque precisa da TrackSpec final; aqui estão as ferramentas, os testes e as verificações curtas, todas com o modo pista ligado.
- **Banco de teste:** 20 pistas `testTrackSeed(0..19)` (faixa 0x3…, disjunta do treino 0x1… e da validação 0x2…), com a TrackSpec da rodada. Teste (`genese-tests`, "[terreno 4]", 5 verificações): o banco é determinístico, as 20 pistas são distintas (hash das alturas), disjuntas, com obstáculos; o `config.txt` reconstrói o TrackSpec (17 dígitos), o braço plano e a regra do detector sem perda.
- **Leitor único do `config.txt`** (`core/evo/run_config.hpp`: `readRunConfig`, `applyRunConfig`, `trackOf`): grade, queda radial, força, duração, regra do detector, TrackSpec, braço plano, semente. Usado por `genese-gpu-check --config`, `genese-gpu-proto --config` e (nos testes) pelo teste do banco. `confirmar_cpu.py` passa a regra do detector da rodada.
- **`genese-gpu-check --bank N | --track-seeds a,b,c [--config ...] [--track-spec default|calibrated|flat]`:** cada genoma em cada pista, CPU double e GPU float (um perfil por criatura), CSV longo (nota, validade, motivo, picos, obstáculos, maxComX, janela do CM).
- **`confirmar_cpu.py --tracks`** (`--bank 20 --top 5 --train-tracks 10`): para os melhores da população final, recalcula na CPU em double a média bruta nas pistas que o indivíduo viu (`born_gen`..última, sementes do `log.csv`), compara com a gravada (`rawMean`), mede a média no banco e a **razão de generalização** (banco ÷ treino, Nadizar 2023) e a concordância de validade float × double.
- **`experiments/e34_verificacao.sh`:** (i) GPU double = CPU double bit a bit nas pistas de cada geração (`genese-gpu-proto --genomes ... --track-seed S --config`); (ii) o `confirmar_cpu.py --tracks`.
- **Resultados de uma rodada curta na GPU** (3 gerações, pop 25, 10³, 20 s, `--track-per-gen 1 --track-spec calibrated --speed-rule v2`, V2 e percentil):
  - **(i) GPU double = CPU double, bit a bit:** 4/4 criaturas idênticas nas pistas das gerações 0, 1 e 2 (12 de 12), com o TrackSpec lido do `config.txt`. Isso confere a **física do terreno** em double na GPU; o detector V2 roda no kernel float (a GTX 1050 não cabe o kernel de métricas em double na memória compartilhada), então para ele vale a concordância de validade float × double.
  - **(ii) nota recalculável:** para os 3 melhores da população final, a GPU em float reproduz a média bruta gravada pela rodada **exatamente** a partir de `config.txt` + `log.csv` (`track_seed`) + `bornGen` (2,3131 = 2,3131; 1,6257 = 1,6257; 1,7039 = 1,7039); na CPU em double a mesma média difere (1,71; 1,69; 1,57): +35%, −4% e +9% de erro da GPU, o caos de sempre. Banco de 5 pistas inéditas: CPU 1,52 / 1,13 / 1,30 m; GPU 1,42 / 1,13 / 1,16; **razão de generalização 0,89, 0,67 e 0,83**; concordância de validade float × double 15/15. É uma rodada de 3 gerações: serve para provar a mecânica, não para ler números.
- **Banco no E-0 e na calibração:** `genese-trackcal --phase bank --bank 20 --spec calibrated|flat` (CPU double, corpo na rotação escolhida na planície) e `analysis/e0_variancia.py` (decomposição nota ~ corpo + pista, regra de 25% e 5% da auditoria, IC por bootstrap).

## 2026-11-23 — Item 7: portão de identidade com tudo desligado e determinismo nativo × WASM com o detector V2

- **Portão de identidade (`experiments/portao_identidade.sh`, versionado):** config da LG_lim (AFPO, pop 25, 10³, 20 s, síntese Pareto, `--robust-record 3`, `--protect-threshold 0.004`, GPU), semente 12, **40 gerações**, executável congelado `runs/bin_fase3/genese-evolve-gpu` (md5 3cd6e07f…) contra o novo (md5 44e8d890…, compilado em `build-cuda-coder` depois de TODAS as mudanças de código de V2, percentil, TR0 e banco; as duas rodadas lado a lado, `nice` 10). Resultado: `log.csv` (sem `seconds`), `lineage.csv`, `audit.csv`, `best.jsonl`, `population.jsonl` e as populações das gerações 0, 10, 20, 30 e 39 **byte a byte idênticos** (md5 iguais aos do portão de 23/11 de manhã: lineage e0f6ac5b, audit b683582c, best 61c87eca, população final 8974f6f6); `config.txt` igual fora da proveniência e das 5 linhas novas do detector. Única mudança de código depois dessa compilação: contadores `invalid_sims` e `spike_sims` do modo pista (inertes com a opção desligada).
- **`tests/determinism_wasm.sh`** (módulo WASM recompilado com Emscripten 7.0.0; `web/viewer/wasm/genese-live.{mjs,wasm}` regenerados e commitados), 8 s, 2 genomas de `runs/p5B_s1`: planície, queda 8 no genoma, pista 7, o modo AO VIVO (`LiveCreature`) em 3 casos, e o caso novo (5) com a **regra V2** (planície e pista 7, nativo × WASM e nativo × ao vivo com o 6º argumento `speedRule`): **todos idênticos bit a bit**. Os hashes das criaturas feitas à mão (`genese-detcheck`) não mudaram: lagarta 8dcfd6a3bed8d1bb, quadrúpede f2170dadfc0597cf, bloco 03ca562dd208e13a.

## 2026-11-24 — Itens 3, 4 e 8 da auditoria: recalibração V2 (nova `calibratedTrackSpec()`), E-0 (variância pista × corpo), banco float × double e piloto `TR_piloto_s12`

Fecha os itens 3, 4 e 8 da §7.1 de `docs/AUDITORIA_TERRENO_2026-11-23.md` e a medição do banco grande float × double (item 5, a parte que dependia da recalibração). **Nenhuma campanha foi lançada** (a régua do item 9 espera o Felipe).

**Item 3, recalibração V2.**
- **Medição** (`genese-trackcal --phase obst --speed-rule v2 --explosion-speed 1e9 --start-flats 1.5,1.65,1.8,1.95,2.1`, CPU double, 20 s; `runs/trackcal/v2b/cal_obst.csv`, **3.480 simulações**): 24 corpos (22 campeões de `experiments/trackcal_corpos2.txt`: 8 do E2, 12 do RE_lim, 2 do SH_f8; mais lagarta e quadrúpede só nos gráficos), 29 tamanhos (degrau 8, cerca 7, buraco 7, lombada 7) × **5 fases de contato** (o obstáculo em x = startFlat; as réplicas são a fase da marcha, e não a frequência). Rotação de cada corpo = a de maior avanço em +x na planície (`cal_rot.csv`). "Passou" = o CM ultrapassou o fim do obstáculo, simulação válida na V2 e corpo em pé no fim. Curva do tipo = **média** das taxas dos 22 campeões, **IC 95% por bootstrap sobre os corpos** (2.000 reamostragens); mínimo = cruza 80%, máximo = cruza 10% (interpolação linear). `python3 analysis/trackcal2.py runs/trackcal/v2b/cal --ceiling 100`; figuras `docs/figuras/trackcal2_<tipo>.png`.
- **Curvas (média dos 22 campeões, % que passam; entre colchetes o IC 95%):**

| tipo | tamanho (cm) → % que passam [IC 95%] |
|---|---|
| degrau | 2: 98 [95–100] · 5: 95 [90–99] · 8: 79 [66–90] · 10: 74 [60–85] · 15: 50 [36–63] · 20: 24 [14–35] · 30: 6 [1–13] · 40: 2 [0–5] |
| cerca | 5: 92 [85–97] · 10: 62 [49–75] · 15: 45 [31–58] · 20: 25 [13–41] · 30: 5 [1–11] · 40: 1 [0–3] · 60: 0 |
| buraco | 10: 99 [97–100] · 20: 94 [86–99] · 30: 78 [66–89] · 40: 58 [43–73] · 50: 35 [24–46] · 60: 8 [3–15] · 80: 2 [0–5] |
| lombada | 2: 94 [85–99] · 4: 89 [80–96] · 6: 75 [62–86] · 8: 69 [57–80] · 12: 56 [42–71] · 16: 35 [24–49] · 24: 19 [9–31] |

- **Cruzamentos (cm, IC 95% por bootstrap):**

| tipo | mínimo (80%) | máximo (10%) |
|---|---|---|
| degrau | 7,8 [6,3–11,1] | 27,9 [23,3–32,9] |
| cerca | 7,0 [5,9–8,6] | 27,7 [23,0–31,0] |
| buraco | 28,8 [24,0–34,7] | 59,3 [57,1–70,0] |
| lombada | 5,2 [4,0–7,1] | **não cruza** (19% em 24 cm, o maior medido; IC do cruzamento 21,6–24,0 só nas reamostragens que cruzam) |

- **`calibratedTrackSpec()` final** (`core/physics/terrain.hpp`): `startFlat` 1,5; degrau 0,078–0,279; cerca 0,070–0,277; buraco 0,288–0,593; lombada 0,052–**0,240** (para a lombada o máximo é o **fim do intervalo medido**, e não uma extrapolação: decisão minha, a auditoria não cobre o caso de a curva não chegar a 10%; extrapolar linearmente daria ~28 cm). Os demais campos (espessura da cerca, fundo do buraco, vão entre obstáculos, `easy` 0,2) seguem o padrão. O `TrackSpec()` padrão e as rodadas gravadas não mudam (o `config.txt` guarda o TrackSpec inteiro). Teste `[terreno 3d]` atualizado para os valores novos.
- **Mudou muito em relação à calibração provisória de 23/11** (degrau 5,6–7,7 → 7,8–27,9 cm; cerca 5,6–9,4 → 7,0–27,7; buraco 23,3–37,5 → 28,8–59,3; lombada 2,8–7,7 → 5,2–24): a provisória media o detector antigo (inválidas contavam como falha), esta mede a habilidade. A pista fica bem mais difícil. O sorteio de cada obstáculo continua em [mín, mín + (máx − mín)·dificuldade], com `easy` = 0,2 no início.
- **Teto de explosão (60 × 100 m/s).** O CSV foi gravado com o teto desligado (`vmax` por simulação) e o teto é aplicado depois pelo script. Maior `vmax` entre as simulações **válidas**: **83,5 m/s** (mediana 18,8; p99 44,7); 7 simulações válidas passam de 60 (6 na lombada, 1 no buraco; 5 delas **passaram** o obstáculo). Nas 200 do E-0 há mais 3 acima de 55: duas **válidas, a 93,7 m/s (nota 7,5 m) e a 76,1**, e uma inválida (68,6, voxel invertido). As explosões de verdade aparecem como NaN ou 3,4e27 m/s ou já são pegas pelo "voxel invertido" (até 70 m/s nas inválidas). Com 60 m/s a regra mata corpos que andaram normalmente; com 100, só a de 3,4e27. A diferença nas curvas é pequena (só a lombada muda, de 1 a 3 pontos por tamanho; os cruzamentos de degrau, cerca e buraco são idênticos; o do mínimo da lombada vai de [4,0–6,8] para [4,0–7,1]). **Fixei `SimParams::explosionSpeed` = 100 m/s** (era 60; só afeta a regra V2; a GPU lê o mesmo campo; `genese-reeval` idem). Limite físico para não atravessar o chão: 5 cm (célula) por sub-passo = **120 m/s**; a margem sobre o maior válido medido (93,7) é de só 7% com 100 e de 28% com 120. Os dados não distinguem 100 de 120 (nada válido entre 94 e 120, e as explosões reais passam de 1e27); fica **pendente a decisão** se subo para 120 (o piloto abaixo rodou com 100, gravado no `config.txt`).
- **Desconfiança dos números (checagens feitas):**
  - *Curvas monótonas?* Sim, em média (degrau 79 → 74 entre 8 e 10 cm é só ruído dentro do IC); por corpo há dentes (o tamanho 20 cm do degrau passa 80% no E2_lim_s10 e 0% no E2_atual_s7), esperados com 5 fases.
  - *Corpos tudo-ou-nada:* das 638 células corpo × tamanho dos campeões, 393 (**62%**) dão o mesmo resultado nas 5 fases (eram 90% nas "réplicas por frequência" de 23/11): a fase do contato varia de verdade, mas ainda há muita determinação pelo corpo; o n efetivo é 22 corpos, e por isso os IC são largos (mínimo do degrau 6,3 a 11,1 cm). Nenhum corpo passa todos os tamanhos; nada passa o quadrúpede feito à mão (nunca anda na rotação escolhida, só nos gráficos) e o SH_f8_s12 a partir de 8 cm no degrau.
  - *Invalidez:* das 3.480 simulações, 214 (6,1%) terminam "voxel invertido" ou NaN (39 degrau, 55 cerca, 56 buraco, 64 lombada; 45 só no E2_lim_s6 e 39 no E2_atual_s7) e contam como falha; só 1 por "explosão". É o que a evolução veria, mas **é alta** (os corpos moles esmagados no obstáculo): ver o piloto.
  - *Sensibilidade ao atrito de parede (`wallFrictionScale` 0,5, §5 da auditoria):* **não feita** (nem estava na lista da §7.1); pendente.

**Item 4, E-0 (decomposição de variância pista × corpo).** `genese-trackcal --phase bank --bank 20 --spec calibrated --speed-rule v2` (CPU double; 10 corpos de `experiments/e0_corpos.txt` na rotação de `cal_rot.csv` × as 20 pistas inéditas do banco, com a **TrackSpec nova**; `runs/trackcal/v2b/e0_banco.csv`, 200 simulações) e `analysis/e0_variancia.py` (nota ~ corpo + pista, componentes pelos quadrados médios esperados, inválida = 0; resultado em `runs/trackcal/v2b/e0_resultado.txt`):
- **σ²_corpo = 2,21 (18%), σ²_pista = 0,39 (3%), σ²_resíduo = 9,45 (78%)**; razão σ²_pista/σ²_corpo = **0,17** (IC 95% por bootstrap sobre os corpos: **0,07 a 3,42**). Médias por corpo de 0,6 a 5,4 m; por pista de 1,1 a 5,3 m. Com a nota em percentil por pista (a normalização da evolução) o efeito de pista some por construção (σ²_corpo 16%, σ²_res 84%). 28 de 200 simulações inválidas (14%: 26 voxel invertido e 2 NaN; 10 só do E2_lim_s6).
- **Regra da auditoria (≥ 25%: obrigatória; < 5%: opcional):** 17% fica **entre 5% e 25%** → normalização **recomendada**. O IC da razão é muito largo (inclui 0,25 e vai a 3,4) porque são só 10 corpos; não dá para excluir um efeito de pista ≥ 25%. **Conclusão: manter a normalização por percentil ligada (o padrão atual) e não desligá-la.** O efeito de pista é pequeno perto do resíduo.
- **Sobre K = 1:** o grosso da variância (78%) é interação corpo × pista mais o caos, e não a pista isolada: uma única simulação ordena mal os corpos (confiabilidade de uma observação σ²_corpo/(σ²_corpo+σ²_res) ≈ 0,19). Com a média acumulada ao longo das pistas vistas (n pistas) a confiabilidade seria n·σ²_c/(n·σ²_c+σ²_r) ≈ 0,54 (n = 5) e 0,70 (n = 10) [INFERÊNCIA: assume pistas independentes e o modelo aditivo]. Isto sustenta K = 1 por geração **com a reavaliação dos pais** (a nota acumulada) e não K = 1 sem memória.

**Banco grande float × double** (`genese-gpu-check <10 genomas> --config runs/TR_piloto_s12/config.txt --bank 20`; 10 genomas viáveis da população final do piloto × as 20 pistas do banco = **200 simulações**, CPU double × GPU float): **concordância de validade 200/200 = 100%** (≥ 99%: passa) — mas **as 400 simulações foram válidas** (0 inválidas em cada lado), então o teste confere os detectores só no regime normal, e não perto do limiar. A **nota** concorda dentro de 1 a 3% em 9 dos 10 genomas (média no banco, CPU / GPU: 1,57/1,55; 1,18/1,16; 1,20/1,17; 1,14/1,11; 1,12/1,09; 0,87/0,87; 0,47/0,46; 0,18/0,17; 1,19/1,19), e **discorda totalmente em 1: o id 623, CPU 0,00 × GPU 2,15** (ver o piloto).

**Item 8, piloto `TR_piloto_s12`** (`build-cuda-coder/genese-evolve-gpu`, md5 4a6275f2…, `--gpu --threads 1 --seed 12 --gens 30 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --track-spec calibrated --speed-rule v2 --save-pop-at 0,10,20,29`; máquina livre; `runs/TR_piloto_s12/`):
- **Velocidade:** 1.504 simulações em 829,1 s = **1,81 simulações/s** (27,6 s por geração; 33 s na geração 0). A estimativa de 1,6/s do E2 (planície) vale também para a pista, um pouco acima. Conta de custo da régua: 312 mil simulações ≈ **48 h** de GPU a 1,81/s (a auditoria estimava 54 h).
- **Inválidas:** 24 de 1.504 = **1,6%** (alvo < 2%: passa), mas a taxa **cai com as gerações**: 9 de 77 (12%) nas gerações 0 e 1 (população aleatória), 6 de 959 (**0,6%**) da geração 10 em diante. **Picos > 25 m/s** (`spike_sims`): 83 de 1.504 = 5,5% (32 de 959 = 3,3% da geração 10 em diante). Os dois contadores são acumulados no `log.csv`.
- **O que a evolução fez em 30 gerações:** a nota de treino (percentil) do melhor fica em 0,95 a 0,99 desde a geração 0; o recorde (média da GPU float em 5 pistas de validação) é **2,326 m** (id 215, geração 8); 3 recordes aceitos em 18 validações. Na população final, 5 dos 25 estão vazios (imigrantes inviáveis) e 19 têm **100 a 189 voxels** (o piso `--min-fill 0,10` = 100 voxels está ativo em 4; um só, o id 669, tem 1.000 voxels, 283 de músculo e 344 de osso), com 4 a 183 de músculo e osso em 11 deles; o melhor por nota de seleção tem 139 voxels (111 de músculo). É uma rodada de 30 gerações e 1 semente: serve para provar a mecânica e medir o custo, não para ler a forma.
- **Verificações:** (i) `experiments/e34_verificacao.sh` com `GENS="0 10 20 29"` (o script ganhou a variável `GENS` para rodadas que só gravaram algumas populações): **GPU double = CPU double bit a bit em 16 de 16 criaturas** (4 por geração, na pista de cada uma). (ii) `confirmar_cpu.py --tracks --bank 20 --top 5 --train-tracks 10` (CHECK_BIN = `build-cuda-coder/genese-gpu-check`; resumo em `runs/TR_piloto_s12.confirmacao.txt`): para os 5 melhores da população final, a nota de treino recalculada na CPU em double bate com a gravada (GPU float) em 4 dos 5 (gravada/CPU: 1,70/1,69; 1,23/1,24; 1,19/1,26; 1,18/1,13), a média no banco de 20 pistas inéditas na CPU é 1,57; 1,18; 1,14; 1,20 e a **razão de generalização** (banco ÷ treino) é **0,93; 0,96; 0,90; 1,07**; concordância de validade float × double 20/20 em cada um. **O 5º, o id 623 (o de maior nota de seleção), é a exceção: CPU 0,00 em todas as 27 pistas, GPU 2,63 (treino) e 2,15 (banco).**
- **O caso do id 623, achado do piloto (não é um defeito de código, mas muda como ler a GPU):** o corpo de 139 voxels (111 de músculo) anda em **−x na CPU double** e em **+x na GPU float**. Prova: `genese-trackcal --phase rot` na CPU dá dx em +x de **−2,90 m** na rotação 0 e **+3,14 m** na rotação 2 (`fitness` na planície, em qualquer direção, 2,99 m: a mesma distância nos dois sentidos); o `genese-gpu-proto` dá CPU double = GPU double = 2,988 m (a física é a mesma bit a bit) e GPU float 1,89 m. Como o fitness da pista só conta +x, o mesmo corpo vale 0 na CPU e ~2 m na GPU, de forma consistente em 27 pistas de cada lado: o **sentido da marcha de um corpo que anda igualmente bem para os dois lados é decidido pelo arredondamento** (float × double), e a seleção na GPU float premia o corpos cujo sentido sai +x em float. Pelas regras do projeto o número que vale é o da CPU double (confirmação), e a validação do recorde do piloto **não** pegou isso porque roda na GPU float (as "notas_cpu" do `audit.csv` são idênticas às da GPU: 2,06468 e 2,45161 na pista de validação 1 e 2, as mesmas do `genese-gpu-check`; a coluna tem nome enganoso nesse modo). **Pendência para o Felipe decidir antes da campanha:** validar o recorde em CPU double (como o `--robust-record` faz na planície) e/ou checar o sentido na confirmação.
- **Confirmações adicionais desta tarefa:** `genese-tests` 4.336 verificações, **0 falhas** (eram 4.346: a contagem varia com o nº de obstáculos que as pistas novas geram nos laços do teste 3d); `tests/determinism_wasm.sh` com o `.wasm` recompilado (Emscripten 7.0.0; `web/viewer/wasm/genese-live.wasm` regenerado, necessário porque o teto de explosão mudou): **todos os 10 casos idênticos bit a bit** (planície, queda 8, pista 7, ao vivo ×3, V2 em planície e pista, ao vivo V2 ×2); hashes `genese-detcheck`: lagarta 8dcfd6a3bed8d1bb, quadrúpede f2170dadfc0597cf, bloco 03ca562dd208e13a (inalterados). **Correção em `genese-gpu-proto --config`:** passava só a pista e ignorava o corpo da rodada (piso `minFill` 0,10 etc.), de modo que corpos de 10 a 25% da grade saíam VAZIOS ("0 criaturas evoluídas") e o teste da geração 20 dava falha de segmentação; agora usa o `BodySpec` do `config.txt`.
- **Portão de identidade de 40 gerações refeito** com o executável final (`experiments/portao_identidade.sh`, congelado `runs/bin_fase3/genese-evolve-gpu` md5 3cd6e07f… × `build-cuda-coder/genese-evolve-gpu` md5 4a6275f2…, config da LG_lim, semente 12, regra Legacy): `log.csv` (sem `seconds`), `lineage.csv` (e0f6ac5b), `audit.csv` (b683582c), `best.jsonl` (61c87eca), `population.jsonl` (8974f6f6) e as populações das gerações 0, 10, 20, 30 e 39 **byte a byte idênticos**; o `config.txt` só difere na proveniência e nas linhas do detector. Os md5 são os mesmos do portão de 23/11: o teto de explosão de 100 m/s, a TrackSpec nova e a correção do proto não tocam o caminho Legacy.



## 2026-11-25 — Segunda auditoria do terreno: pista espelhada + nota |dx| (`trackMirror`), `wallFrictionScale`, `notas_validacao`

Fonte: `docs/AUDITORIA_TERRENO_2_2026-11-25.md` (§0, §3, §4.1, §6). A TrackSpec calibrada e o teto de 100 m/s foram **aprovados**. **Registro corrigido:** o máximo da lombada é "**≥ 24 cm (censurado)**": a curva da lombada não cai abaixo de 19% no maior tamanho medido (24 cm); 24 cm é o fim do intervalo medido, e não um cruzamento de 10%. (A entrada de 24/11 trazia "não cruza"; o valor gravado na `calibratedTrackSpec()` é o mesmo.)

**Pista espelhada e nota |dx| (`TrackSpec::mirror`; `trackMirror=1` no `config.txt`, ausente = 0).**
- **Perfil** (`core/physics/terrain.cpp`): com `mirror`, `makeTrack` sorteia a pista comum (mesma semente, mesma sequência do gerador: o lado positivo é **idêntico** ao da pista sem espelho) e copia o perfil de x ≥ 0 para x < 0 invertendo o índice; `x0` = −(metade) exato, múltiplo da célula, nº par de células; os obstáculos do lado negativo são os do positivo com [xStart, xEnd] → [−xEnd, −xStart], em ordem crescente; `behind` deixa de existir; `makeFlat` espelhado (TR0) é plano e centrado em x = 0; `makeSingleObstacle` e `makePit` ignoram o espelho (a calibração mede um obstáculo, no sentido +x). O JSON do terreno só ganha `"mirrored":1` nas pistas espelhadas (o das antigas fica igual).
- **Nota** (`Evaluation::finish` na CPU e o mesmo código em `gpu_eval.cu`): em pista espelhada, nota = |dx| (deslocamento líquido em x); `obstaclesPassed` conta os obstáculos do lado do deslocamento líquido (xStart ≥ 0 e xEnd < maxComX para dx ≥ 0; xEnd ≤ 0 e xStart > minComX para dx < 0) e `maxComX` passa a ser o x mais longe nesse lado, em módulo (a auditoria o chama de `maxAbsComX`). Para isso `EvalResult` ganhou `minComX` e a GPU ganhou o vetor `minComX` por criatura (uma comparação por quadro no kernel; a simulação não muda). **Mesmo código na CPU, GPU e WASM:** o WASM é o `core/` compilado; `LiveCreature` ganhou as TrackSpec "calibrada", "espelhada" e "calibrada-espelhada" (5º argumento) e o `genese-detcheck` ganhou `--track-spec calibrated --track-mirror 1`.
- **Onde liga:** `genese-evolve --track-per-gen` liga o espelho por padrão (TR e TR0; `--track-mirror 0` desliga; vai no `config.txt` como `trackMirror`), a validação do recorde usa as mesmas pistas, e `genese-gpu-check --bank/--track-seeds` (padrão ligado sem `--config`; com `--config`, vale o do config, e `--track-mirror` sobrepõe), `genese-trackcal --phase bank` (padrão ligado; `--track-mirror 0` dá a pista antiga) e, por herdarem o `gpu-check --config`, `confirmar_cpu.py --tracks` e `e34_verificacao.sh`. O leitor único `run_config.hpp` lê `trackMirror` (ausente = 0).
- **`audit.csv` e a validação:** no modo pista as colunas passam a `media_validacao` e `notas_validacao` (nos modos sem pista, `media_cpu` e `notas_cpu` como sempre: o `audit.csv` do portão de identidade continua byte a byte igual), e o `config.txt` grava `validationEvaluator=gpu-float` (ou `cpu-double` se a rodada não usa a GPU). O nome antigo enganava: as "notas_cpu" do `TR_piloto_s12` são do avaliador da rodada (GPU float).
- **`wallFrictionScale`** (`WorldParams`, padrão 1,0; `--wall-friction-scale` no `genese-evolve`, `genese-gpu-check`, `genese-gpu-proto` e `genese-trackcal`; `config.txt` só quando ≠ 1,0; ausente = 1,0): multiplica μs e μk SÓ no ramo da parede (`solveTerrain`, `groundContact` na GPU); `x · 1,0` é exato, então com 1,0 o resultado é bit a bit o de antes.

**Verificações (todas rodadas; números reais).**
- **`genese-tests`: 4.373 verificações, 0 falhas** (eram 4.336; +37 do teste novo `[terreno 5]`): simetria do perfil bit a bit no centro de cada célula em 20 sementes; o lado positivo = o da pista sem espelho; obstáculos espelhados em ordem crescente; JSON; a lagarta e a mesma lagarta girada 180° na pista plana espelhada (8 s): **dx +2,7631 e −2,7631, nota 2,7631 nos dois**, e **0,0000 na pista sem espelho** (o defeito que o espelho corrige); um degrau de 3 cm a ±1,5 m: cada sentido vence o do seu lado; `wallFrictionScale` = 1,0 idêntico ao padrão (hash das posições), 0 muda o contato com uma parede de 40 cm e não afeta a planície; o `config.txt` sem `trackMirror` dá pista sem espelho e atrito 1,0.
- **Planície e pista sem espelho bit a bit iguais às de antes:** `genese-detcheck` (CPU) do commit anterior × o novo, nas mesmas 2 criaturas de `runs/p5B_s1`, 20 s: planície, pista 7, pista 7 + V2 e planície + V2 **idênticos byte a byte**. Na GPU: 30 simulações (10 genomas do piloto × 3 pistas do banco, `--config` do piloto, sem `trackMirror`) com o binário novo reproduzem **todas as colunas** (nota, validade, obstáculos, maxComX e picos, CPU double e GPU float) do `TR_piloto_s12.banco10.csv` gravado antes: 0 diferenças em 300 comparações.
- **O caso do id 623 some:** os 10 genomas do `banco10` no banco ESPELHADO de 20 pistas (`TR_piloto_s12.banco10_espelho.csv`, 200 simulações CPU double × GPU float): **nenhum par com uma nota 0 e a outra > 1 m** (antes: 16 pares, todos do id 623). O id 623 passa de CPU 0,00 × GPU 2,15 para **CPU 0,99 × GPU 1,96** (a diferença de 2× que sobra é caos, e não mais o sentido); os outros 9 genomas ficam como antes (1 a 3%); validade float × double 200/200, sem inválidas.
- **GPU double = CPU double bit a bit em pista espelhada:** rodada curta (`--track-per-gen 1 --track-spec calibrated --speed-rule v2`, 4 gerações, semente 21), `e34_verificacao.sh` nas gerações 0, 1 e 3: **12 de 12 criaturas idênticas** (`genese-gpu-proto`, TrackSpec e espelho lidos do `config.txt`, que traz `trackMirror=1` e `validationEvaluator=gpu-float`). Com `wallFrictionScale` 0,0 (geração 1, a criatura que anda 2,19 m com 1,0 anda 3,20 m) e 0,5 o `genese-gpu-proto` continua **idêntico CPU = GPU double**.
- **`tests/determinism_wasm.sh`** (WASM recompilado, Emscripten 7.0.0, `web/viewer/wasm/genese-live.wasm` regenerado): os 10 casos de antes e o **caso novo (6)** (pista espelhada, TrackSpec calibrada, V2: nativo × WASM e o modo ao vivo) **idênticos bit a bit**. Hashes das criaturas feitas à mão inalterados.
- **Portão de identidade de 40 gerações** (`experiments/portao_identidade.sh`, Legacy, tudo desligado; congelado `runs/bin_fase3/genese-evolve-gpu` md5 3cd6e07f… × o novo md5 3e6a75ae…): `log.csv` (sem `seconds`), `lineage.csv` (e0f6ac5b), `audit.csv` (b683582c), `best.jsonl` (61c87eca), `population.jsonl` (8974f6f6) e as populações das gerações 0, 10, 20, 30 e 39 **byte a byte idênticos**; `config.txt` igual fora da proveniência e do detector. Os md5 são os mesmos de 23 e 24/11.
- **Novo executável do piloto:** `runs/bin_piloto_espelho/` (cópia de `build-cuda-coder`: `genese-evolve-gpu` md5 3e6a75ae…, `genese-gpu-check` md5 43a3391d…, `genese-gpu-proto` md5 99171b67…).


## 2026-11-25 — Piloto de ida-ou-não (TR e TR0, semente 11, 100 gerações, espelho ligado): o critério passou

Auditoria 2 §4.3. Executável `runs/bin_piloto_espelho/genese-evolve-gpu` (md5 3e6a75ae…, o do portão de identidade desta data), as duas rodadas **ao mesmo tempo** na GTX 1050 (como a fila da campanha: 2 por vez, `nice` 5, `--threads 1` cada), `runs/TR_p11` e `runs/TR0_p11`. Configuração da régua da §6: `--gpu --threads 1 --seed 11 --gens 100 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --speed-rule v2 --save-pop-at 0,10,...,90,99` e `--track-spec calibrated` (TR) ou `flat` (TR0); teto de explosão 100 m/s, 5 pistas de validação (padrão), percentil por geração, espelho (`trackMirror=1`) e `validationEvaluator=gpu-float` gravados no `config.txt` de cada rodada. **A campanha NÃO foi lançada.**

**Critério declarado antes** (auditoria 2 §4.3; os detalhes da escala reduzida são minha escolha e estão em `analysis/piloto_ida_ou_nao.py`): os 5 melhores de silhuetas distintas do TR na população da geração 100 (a final, índice 99) têm média no banco maior que os 5 melhores da geração 10, medidos do mesmo jeito. Medida: estágio 1 = cada genoma viável, 1 simulação na pista de banco nº 10 (que o estágio 2 não usa: evita a maldição do vencedor); os 5 melhores de silhuetas distintas (`silhouette_hash` do `lineage.csv`); estágio 2 = esses 5 nas pistas de banco 0 a 9 (10 pistas inéditas, espelhadas, TrackSpec calibrada); CPU double, regra V2, o que vale vem do `config.txt`.
- **Resultado:** TR, geração 10: **1,176 m** (corpos 1,217; 1,079; 1,212; 1,077; 1,296); geração 99: **1,761 m** (2,147; 2,284; 1,681; 1,374; 1,320) → **1,761 > 1,176: SIM, o critério passa (ida)**, +50%. Rodado duas vezes, idêntico (a análise é determinística). Limites: 5 corpos × 10 pistas por snapshot, 1 semente; é um teste de "aprende alguma coisa na pista", e não o resultado do experimento.
- **Descritivo (o TR0 avaliado nas mesmas pistas COM obstáculos, mesmo procedimento; 1 semente, sem inferência):** geração 10: 1,001 m; geração 99: **1,561 m** (+56%). O TR na geração 99 (1,761 m) fica só 0,2 m acima do TR0 (1,561 m) nas pistas de obstáculos: **a maior parte da melhora nas pistas aparece também sem treinar nelas** (andar melhor em geral). Isto é uma prévia da verificação de manipulação da régua (TR > TR0 em D_s), com n = 1 e sem teste; não diz nada sobre a forma.

**Velocidade (as duas rodadas em paralelo, 100 gerações cada):** TR: 4.911 simulações em 4.484 s = **1,10 simulações/s**; TR0: 5.184 em 4.514 s = **1,15/s**; juntas **2,25/s** (cada geração ~45 s). O piloto de 30 gerações de 24/11, sozinho na GPU, deu 1,81/s. **Conta da campanha:** 2B = 26.000 simulações por rodada a 1,1/s = 6,6 h por par (TR, TR0) com 2 rodadas por vez; 6 pares em sequência ≈ **39 h** de relógio (a auditoria estimava ~50 h). O número de simulações por geração (49 a 52) é o da régua.

**Inválidas e picos** (contadores acumulados do `log.csv`; o treino só registra a CONTAGEM, não o motivo):
| rodada | inválidas | picos > 25 m/s | inválidas da geração 10 em diante |
|---|---|---|---|
| TR | 91 de 4.911 = **1,85%** | 203 = 4,1% | 82 de 4.384 = 1,9% |
| TR0 | 101 de 5.184 = **1,95%** | 370 = 7,1% | 92 de 4.639 = 2,0% |
Ambas abaixo da meta (< 2%), mas **encostadas nela** (a taxa já não cai depois da geração 10, ao contrário do piloto de 24/11, que caiu para 0,6%: aqui a seleção leva os corpos para perto do limite do esmagamento; hipótese, não testada). **Motivo das inválidas:** o treino não o grava (pendência para a campanha: contar por motivo no `log.csv`, mexendo no executável e refazendo o portão). Nas simulações do critério (CPU double, estágios 1 e 2 do TR: 150 simulações): 'voxel invertido' 2 (geração 10) e 0 (geração 99), 'sem músculo' 1 + 1 (corpos viáveis na expressão mas sem músculo: invalidez do corpo, não do detector); no TR0 avaliado em obstáculos: 'voxel invertido' 7 de 75 (geração 10) e 1 de 75 (geração 99). Nenhuma NaN, nenhuma explosão, nenhuma por centro de massa. Concordância de validade float × double nessas simulações: coincide, salvo o TR0 em obstáculos na geração 10 (CPU 7, GPU 3 invertidos: o limite do esmagamento é sensível ao float; nesse caso a GPU é a mais permissiva).

**A média bruta ao longo das gerações** (metros; `best_raw_mean` do `log.csv` = média bruta nas pistas vistas do melhor da geração, GPU float, sujeita à maldição do vencedor; e a mediana da `raw_mean` da população, do `lineage.csv`; por década de gerações 0–9, 10–19, …):
- TR, melhor: 2,11 · 2,25 · 1,98 · 2,45 · 2,94 · 3,51 · 3,59 · 2,79 · 2,68 · 3,32 (g0 1,95; g10 2,18; g50 2,96; g99 4,93). Mediana da população: 0,65 · 0,41 · 0,79 · 0,83 · 1,01 · 1,10 · 0,93 · 1,37 · 1,35 · 1,22. **Tendência de alta**, devagar e ruidosa (a média da década do melhor oscila).
- TR0, melhor: 6,34 · 12,16 · 12,16 · … (o mesmo indivíduo é o melhor da geração 10 em diante: 12,16 m na pista plana; o recorde de validação também fica em 12,16 m desde a geração 10); mediana da população: 0,78 · 1,34 · 1,67 · 2,04 · 3,42 · 1,84 · 4,34 · 4,81 · 2,30 · 4,18.
- Recorde (média da GPU float nas 5 pistas de validação): TR 1,22 (g0), 1,93 (g10), 4,37 (g50 em diante); 59 validações, 4 aceitas; TR0 3,76 → 12,16 (g10), 4 validações, 4 aceitas.
- **Composição da população final** (voxels, osso e músculo): no TR, 24 vivos de 100 a 182 voxels, **muitos quase só de osso** (por ex. 100 voxels com 99 de osso e 1 de músculo; 10 dos 24 têm ≤ 8 músculos) e 5 quase só de músculo; no TR0, de 100 a 360 voxels, mais músculo (os 2 maiores, 340 e 360 voxels, 100% músculo). O TR **selecionou corpos duros e baixos** no piloto (o objetivo de energia do AFPO barateia o osso e o terreno penaliza o esmagamento); é 1 semente e 100 gerações, e não é uma leitura da forma (S3 da régua).

**Decisão pendente para você / o Auditor antes da campanha:** (a) os inválidos por motivo no treino (acima); (b) as rodadas do TR mostram "osso + 1 músculo" como atrator: se isso é o efeito do terreno ou do objetivo de energia só a campanha (S3) separa; (c) a régua final TR × TR0 em `docs/AUDITORIA_TERRENO_2_2026-11-25.md` §6 segue sem a aprovação.

## 2026-11-25 — Inválidas por motivo no `log.csv`, executável do terreno congelado e filas da campanha (preparadas, NÃO lançadas)

Pendência (a) do piloto de ida-ou-não. **Nada foi lançado**: a régua da §6 da auditoria 2 segue sem a aprovação do Felipe.

**Contadores por motivo (só no modo pista).**
- `Evolution::countTrackSims` (`core/evo/neat.cpp`) classifica cada simulação pelo `Individual::reason`, o mesmo texto na CPU (`evaluate.cpp`) e na GPU (`gpu_eval.cu`). O `log.csv` com `--track-per-gen` ganha, depois de `spike_sims`, as colunas acumuladas **`inv_nan, inv_explosao, inv_com, inv_voxel, inv_sem_corpo, inv_outro`**:
  - `inv_nan` = "NaN/inf na simulação"; `inv_explosao` = "explosão numérica" (e "velocidade impossível", da regra Legacy); `inv_com` = "ganho de distância impossível" (centro de massa, V2); `inv_voxel` = "voxel invertido";
  - `inv_sem_corpo` = corpos INVIÁVEIS (vazio ou sem músculo; não entram em `invalid_sims`);
  - `inv_outro` = qualquer outro texto (rede de segurança; deve ficar em 0).
  - Invariante: `inv_nan + inv_explosao + inv_com + inv_voxel + inv_outro = invalid_sims` (a definição de `invalid_sims` não mudou).
- Sem `--track-per-gen` o `log.csv` não muda. `evaluate.cpp` não foi tocado, então o `determinism_wasm.sh` não precisou ser refeito.
- **Teste** `[terreno 6]` (`genese-tests`, 4 verificações): um avaliador de mentira devolve os 4 motivos do detector, corpos inviáveis e válidos por id; os contadores do log = o tally do avaliador, a soma dos motivos = `invalid_sims`, e invalidadas + inviáveis + válidas = todas as simulações de treino. **`genese-tests`: 4.377 verificações, 0 falhas** (eram 4.373).
- **Rodada real na GPU** (semente 31, 5 gerações, pista calibrada espelhada, V2): na geração 4, 233 simulações, `invalid_sims` 15 = `inv_voxel` 15 (NaN 0, explosão 0, CM 0), `inv_sem_corpo` 1. Ou seja, no regime do treino as invalidações são **voxel invertido** (corpo esmagado no obstáculo), como no critério do piloto.
- **Portão de identidade de 40 gerações** (Legacy, tudo desligado; congelado `runs/bin_fase3/genese-evolve-gpu` md5 3cd6e07f… × o novo md5 4a1ddc69…): `log.csv` (sem `seconds`), `lineage.csv` (e0f6ac5b), `audit.csv` (b683582c), `best.jsonl` (61c87eca), `population.jsonl` (8974f6f6) e as populações das gerações 0, 10, 20, 30 e 39 **byte a byte idênticos**.

**Executável congelado da campanha: `runs/bin_terreno/`** (cópia de `build-cuda-coder`; `runs/` não vai para o git, o md5 vai) e `experiments/terreno.md5`:
```
4a1ddc691da86aedef19fa6c1f43d652  runs/bin_terreno/genese-evolve-gpu
e0954258ed66a424d447edef9f97f2a9  runs/bin_terreno/genese-gpu-check
ed6c8f92f0d2007188c60e8315c9b79a  runs/bin_terreno/genese-gpu-proto
```

**Filas (`experiments/terreno_jobs.txt`, corte 2B, `--gens 540`; `experiments/terreno_jobs_B.txt`, corte B, `--gens 270`).** Para o `experiments/fila.sh` com P = 2: primeira linha `GATE md5sum --status -c experiments/terreno.md5`; depois 12 rodadas em pares na ordem TR_s12, TR0_s12, TR_s13, TR0_s13, …, TR_s17, TR0_s17 (sementes 12 a 17). Todas com a config da §6: `--gpu --threads 1 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --speed-rule v2` (teto de explosão 100 m/s e espelho são os padrões do executável; 5 pistas de validação por padrão; sem queda radial e sem perturbação de frequência), `--save-pop-at` a cada 10 gerações e na última, e `--track-spec calibrated` (TR) ou `flat` (TR0). Lançamento (documentado no cabeçalho dos arquivos): `BIN=runs/bin_terreno/genese-evolve-gpu nohup experiments/fila.sh experiments/terreno_jobs.txt 2 > /dev/null 2>&1 &`. As rodadas são deterministas, então a versão B é o prefixo da 2B (as 270 primeiras gerações são idênticas); só uma das duas filas deve ser lançada (os nomes das rodadas coincidem e a fila pula pastas que já têm `log.csv`).
- **`fila.sh` mudou num ponto:** rodadas em modo pista (`--track-per-gen` nos argumentos) NÃO fazem a confirmação comum na CPU ao terminar (ela avalia `best.jsonl` na planície, o que não se aplica, e gastaria CPU concorrendo com a GPU); a análise da régua (banco de pistas inéditas, dois estágios, CPU double) é feita à parte. As outras filas não mudam.
- **Verificação sem lançar:** o portão de md5 passa (`md5sum --status -c experiments/terreno.md5`); os 12 `--name` das duas filas coincidem com o NOME; a linha de argumentos do TR0_s17 de cada fila, com `--gens 1`, roda no executável congelado e grava os arquivos (a 270 e a 540 só mudam `--gens` e a lista de `--save-pop-at`).
- **Custo (piloto de 25/11, 2 rodadas em paralelo, ~1,1 simulações/s cada):** 2B ≈ 6,6 h por par, ~39 h para os 6 pares; B ≈ 19,5 h.

## 2026-11-25 — Campanha de terreno lançada com UMA semente (decisão do Felipe)

- O Felipe aprovou a campanha TR × TR0 com **uma semente só** (12): "como não é um artigo, se ficar bom naquela, já tá ótimo"; o resto fica para as férias. Corte em 2B (`--gens 540`), as duas rodadas ao mesmo tempo na GTX 1050, executável congelado `runs/bin_terreno/` (portão md5 OK). Fila `experiments/terreno_1semente_jobs.txt`, log `runs/terreno_1semente_jobs.log`; lançada às 20:54, ~6,6 h estimadas pelo piloto.
- Consequência: a régua da auditoria 2 §6 vira **descritiva** (n = 1 por braço, sem Mann-Whitney). A verificação de manipulação (TR > TR0 nas pistas inéditas) e a primária (ramificação) são relatadas como números de uma semente, sem afirmar efeito.

## 2026-11-25 — Site (fase 4), parte 1: corrida de fantasmas, campeões versionados e a nova estrutura de páginas

O site era `web/viewer/` (um bicho de cada vez) e `web/gallery/`. Passou a ter módulos compartilhados e páginas novas, **sem build** (ES modules + Three.js 0.170.0 fixo por importmap, como antes). Nada do núcleo C++ nem de `wasm/live.cpp` foi mudado: **o WASM é o mesmo binário** (`web/viewer/wasm/genese-live.*`), então o `determinism_wasm.sh` não precisou ser refeito.

**Estrutura** (escolha minha, dentro do §11 do PROJETO_TECNICO: "Abertura", "Zoológico", "Laboratório", "Ciência"; o Zoológico e o Laboratório continuam sem página):
- `web/shared/`: `kit.js` (palco: luzes, chão com grade, bloom), `creature_view.js` (pele de gelatina de UMA criatura, a mesma do visualizador), `terrain_view.js` (pista em raias), `sim_client.js` + `sim_worker.js` (um Web Worker por bicho; o worker novo aceita a regra de velocidade `legacy`/`v2`, que o `live_worker.js` antigo não passava), `nav.js`, `estilo.css`. O `viewer/main.js` e o `live_worker.js` **não foram tocados** (duplicação deliberada: não arriscar regressão no que já funcionava).
- `web/corrida/`: a corrida de fantasmas (abaixo). `web/data/`: dados versionados (ver `web/data/LEIAME.md`).

**Dados dos campeões** (`analysis/exportar_site.py`, regras em `experiments/site_campeoes.json`): 41 campeões = o melhor ESTÁVEL (maior média S2-f com CV < 5% e sem inválidos; regra do relatório do E2 §5, item 5) de cada rodada: E2 (4 braços × sementes 6 a 11 = 24), campanha longa (limiar e corrigido, sementes 12 a 17 = 12; o do limiar é o melhor de TODAS as populações salvas, relatório da campanha longa §10.4) e queda radial SH_f8 (sementes 12 a 16 = 5; a s17 não tem nenhum indivíduo estável). O arquivo (`web/data/campeoes.json`, 139 kB) grava a origem de cada um (rodada, id, geração da população, CSV da nota), a nota (`nota_n0`) e como simular (`avaliacao`, lida do `config.txt`: grade, duração, regra de velocidade, pista). O destaque é o **id 38418** da `LG_lim_s17`, geração 1.410, 149 voxels, **36,17 m** (CV 0,000).
- **Conferência WASM = nota gravada, nos 41:** um script em Node (WASM, planície, 20 s, regra da rodada) reproduz a `n0` de todos, **diferença 0 nos 41** (6 casas decimais iguais; exemplos: 38418 → 36,169892; E2_lim_s6 → 34,924284). No navegador (Chrome headless), a corrida com 6 campeões deu "✓ igual ao gravado" nos 6.
- **Terreno (TR × TR0), pronto para receber os campeões sem código novo:** `experiments/site_campeoes_terreno.json` + `python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_terreno.json --saida web/data/campeoes_terreno.json` (regra `recorde`: o último recorde aceito do `audit.csv`; regra de velocidade, TrackSpec e espelho lidos do `config.txt`). Quando o arquivo existir, a corrida o carrega sozinha e aparece a pré-seleção "Terreno". O caminho foi testado com as rodadas PILOTO (`TR_p11` e `TR0_p11`, que terminaram): saem o id 344 (4,368 m, 168 voxels; V2, calibrada-espelhada) e o id 260 (12,161 m, 340 voxels; pista plana), os mesmos números do diário do piloto. Arquivo de teste não versionado. **Não li nada de `runs/TR_s12` nem de `runs/TR0_s12`.** `analysis/varrer_pistas.mjs` varre sementes de pista no WASM para escolher a `pista_sugerida` (escolha editorial, a declarar como tal). Achado a registrar: os campeões do piloto em pistas de semente pequena (2, 3, 7) saem **inválidos ("voxel invertido")** em CPU double; na pista 1 eles passam (2,55 e 3,44 m). É a mesma fragilidade já medida (o esmagamento no obstáculo), e não um defeito do site. O WASM só aceita semente de pista de 32 bits (`int`): as pistas de validação do treino (2^61 + n) não podem ser reproduzidas no site.

**Corrida de fantasmas** (`web/corrida/`): até 8 campeões na MESMA prova, cada um simulado AGORA no navegador (um Web Worker por bicho). Como a simulação anda ~3× o tempo real para bichos de ~150 voxels (medido em Node: 20 s simulados em 6 s), a prova larga quando todos têm "fôlego" (`simTime + taxa × duração ≥ duração`) e, se algum for lento demais, espera e avisa. Placar ao vivo com barras, faixa de posição e etiquetas sobre os bichos. Dois tipos de prova: **planície** (nota = distância total; o chão é isotrópico, então cada bicho é girado na tela, por um ângulo rígido e constante, para correr para a direita) e **pista com obstáculos ESPELHADA** (calibrada, nota = |dx|, obstáculos nos dois lados da largada; os bichos vão para lados opostos). No fim, mostra a nota do navegador e a gravada (✓). Pré-seleções: os 6 melhores, seis sementes do limiar, as 4 versões do E2, queda radial com × sem. Parâmetros de URL no cabeçalho do `corrida/index.html`.
- **Achado visual (honesto):** os campeões da planície, postos na pista com obstáculos nº 7, quase não saem do lugar e vários são desclassificados ("voxel invertido" / velocidade): a especialização na planície aparece, e é exatamente a pergunta do experimento de terreno.
- **Verificado visualmente** (Chrome headless, screenshots em `/tmp/.../scratchpad/shots/c*.png`, não versionados): planície com 4, 6 e 8 raias; pista com obstáculos; seletor de bichos; resultado final com ✓. **Não verificado:** desempenho em tempo real numa GPU de verdade (o headless usa SwiftShader, sem noção de fps), celular, Firefox/Safari.

**Parte 2 — abertura (`web/index.html`, `inicio.js`, `inicio.css`).** O campeão de 36,17 m (id 38418, g1.410) andando AO VIVO (WASM, em laço, com rastro e câmera que segue e gira) e a "trilha dos recordistas" da `LG_lim_s17`. `analysis/exportar_trilha.py` lê o `best.jsonl` (o melhor de cada geração, com o genoma) e fica com os momentos em que o recorde SUBIU: **58 recordistas** (g0 id 10, 1,47 m, 299 voxels → g1.408 id 38418, 36,17 m, 149 voxels); 11 viram cartões ("marcos": o 1º, todo recordista ≥ 25% melhor que o marco anterior, e o último). Cada cartão tem um retrato do corpo feito no próprio navegador (`shared/miniatura.js`: uma simulação curta de 0,6 s por marco, só para pôr o corpo em repouso, e um renderer fora da tela); clicar põe aquele recordista para correr; "Ver a evolução" percorre os 11. O número grande é o que o NAVEGADOR calcula; no campeão é comparado com a nota gravada (n0 = 36,1699), nos demais mostra-se também a nota da evolução (GPU, 1 avaliação), que pode diferir (caos).
- **O que a trilha NÃO é (e a página diz):** não é a árvore de pais e filhos. A cadeia direta do 38418 (pelo `lineage.csv`) tem só 2 elos: 38418 (mutação de ritmo, g1.408) ← 38332 (**síntese**, g1.404, sem pai). O campeão da rodada descende de um indivíduo criado pela **predação por síntese** (operador do professor), que quebra a linhagem; a trilha, então, é a dos RECORDISTAS ("quem era o melhor em cada fase"), e a nota de cada cartão é a da evolução.
- **Verificado visualmente** (screenshots de 1280×720 e 1280×900): abertura com o campeão (distância 15,79 m aos 9,5 s), cartões com retratos, marco 3 (g18, 7,11 m: o navegador reproduz os 7,11 m da evolução), seção de baixo. **Não verificado:** celular, a animação "Ver a evolução" em movimento (só os quadros estáticos), desempenho em GPU real.

**Parte 3 — página Ciência (`web/ciencia/`, `web/data/ciencia.json`, `analysis/verificar_ciencia.py`).** Gráficos SVG feitos à mão (sem biblioteca: `charts.js`, três tipos: pontos por semente com mediana, "de → para" e barras), a partir de números COPIADOS, como texto, dos relatórios `RELATORIO_E2_2026-11-20.md`, `RELATORIO_CAMPANHA_LONGA_2026-11-22.md`, `RELATORIO_RE_SH_2026-11-24.md` e do DIARIO (piloto do terreno); cada gráfico cita o documento e a seção. A história, em seções: (1) a categoria dos estreantes funcionou e se repetiu (SD do E2, p = 0,0087; replicação, p = 0,0260; mas "diversidade fina": famílias r = 10 × r = 50); (2) sem perder velocidade (D_2B, p = 1,00); (3) até onde um bicho chega (g~480 → g1.499, ganho mediano +2,28 m); (4) **o que não funcionou**: os operadores do professor (puro × atual, p = 0,94), a reavaliação dos sobreviventes (inflação 0,14 × 0,37 m, p = 0,394; dinastias de fantasma 6 × 69/30) e a **queda radial** ("só arredondou": casca 0,559 → 0,074, ramificação 0,228 × 0,211 p = 0,59, distância 12,51 × 24,56 m, HL −13,75 [−19,10; −6,32]); (5) o caos (12,1% dos corpos com CV > 10%); (6) o terreno (piloto: 1,176 → 1,761 m no TR e 1,001 → 1,561 m no TR0, com a leitura honesta de que a maior parte da melhora aparece sem treinar nos obstáculos). Nenhum número foi arredondado, calculado nem inventado; os rótulos dos testes (PRIMÁRIA, SECUNDÁRIA, EXPLORATÓRIA, DESCRITIVA) são os dos relatórios.
- **Verificação mecânica** (`python3 -I analysis/verificar_ciencia.py`): cada série de pontos (e a mediana) tem de aparecer, na mesma ordem, numa mesma linha do documento citado; cada número decimal das estatísticas tem de existir no documento. **97 conferências, 0 erros**; **teste negativo:** trocando um valor ("10,13" → "10,31") o script acusa o erro (96 OK, 1 erro). Não verifica a prosa (só interpreta).
- **Pronta para o terreno:** se existir `web/data/ciencia_terreno.json` (mesmo formato; seções com `id`), as seções dele substituem as de mesmo id (a seção "terreno" atual, que relata o piloto) ou são acrescentadas. Sem código novo.
- **Verificado visualmente** (1280×900 e celular 390×800, screenshots): destaques, todos os gráficos (corrigidos: rótulos de mediana que colidiam, legenda dos "de → para", pontos empilhados, coluna única para o texto dos gráficos caber), leituras, terreno, glossário. **Não verificado:** a animação de entrada dos gráficos em movimento (só o estado final), Firefox/Safari, impressão.
- **Decisão pendente sobre `web/viewer/data/index.json`:** o arquivo já estava modificado antes desta tarefa (lista 1.168 replays locais em vez de 1.017) e **não foi commitado**: os replays que ele lista são ignorados pelo git (`.gitignore`), então o índice commitado só faz sentido junto com a regeneração local (`genese-replay`). Fica como está.

**Pendências do site:** zoológico e laboratório (§11); README de entrega e vídeo; escolher a `pista_sugerida` e exportar os campeões do terreno quando a campanha terminar (`analysis/varrer_pistas.mjs`, `analysis/exportar_site.py` com o manifesto do terreno, e acrescentar `ciencia_terreno.json` com o resultado); testar o desempenho da corrida em GPU real e em celular de verdade; Three.js continua por CDN (jsdelivr, versão fixa 0.170.0): para apresentar sem internet, baixar o three para `web/vendor/` e trocar o importmap.


## 2026-11-27 — Terreno: sementes 13 e 14 concluídas; leitura preliminar das 3 sementes; decisão pelos sentidos completos

- **Campanha:** TR/TR0 das sementes 13 e 14 terminaram em 26/11 às 16h17 (540 gerações, código 0); a análise automática (CPU) terminou às 19h08. Tabela completa no apêndice de `docs/RELATORIO_TERRENO_2026-11-26.md`.
- **Leitura preliminar (orquestrador, NÃO auditada):**
  - banco de 20 pistas inéditas, média dos 5 melhores: TR × TR0 = 3,27 × 1,36 (s12), **3,98 × 6,32 (s13)**, 3,37 × 1,25 (s14). O treino com obstáculos vence em 2 de 3 sementes; na s13 o TR0 (campeões de ~120 voxels, 100% músculo, ~26 m no plano) vence também nos obstáculos (3,49 × 2,45 obstáculos vencidos);
  - ramificação dos 5 melhores menor no TR nas 3 sementes (0,32 × 0,48; 0,11 × 0,28; 0,12 × 0,32), contra a hipótese;
  - generalização banco ÷ treino maior no TR nas 3 (0,86/0,60/0,66 × 0,08/0,24/0,07);
  - **correção:** a população "de osso" do TR (86%) é só da s12 (s13: 0; s14: 0,14). A frase "a marca do terreno está no material" não se sustenta; os campeões do TR em s13/s14 são grandes (400 a 1.000 voxels) e de muito músculo;
  - maior degrau vencido: 12,6/12,6/11,8 cm (TR) e 11,4/15,5/10,5 (TR0); a pista vai até 27,9 cm.
- **Processo (falha minha, registrada):** a recomendação da `AUDITORIA_FASE3` de adiar os sentidos ficou como pergunta ao Felipe e nunca foi respondida; o terreno cego foi rodado mesmo assim. O Felipe decidiu (27/11) pela **versão completa** dos sentidos e do cérebro. Plano do Auditor: `docs/PLANO_SENTIDOS_2026-11-27.md` (commit 4326530). Campanha escolhida: a **recomendada** (§5: piloto + corpo fixo 3 corpos × cego/cérebro + coevolução SENS × TR, ~24 h de GPU); A1 sem correção, para que TR_s12–s14 valham como braço cego.
- **Controle de versão:** a tag `antes-sentidos` marca o código exato anterior ao trabalho do Coder dos sentidos (o executável congelado do terreno saiu desse código).

## 2026-11-27 — Sentidos e cérebro (controle de nível 2): implementação do Coder (E1 a E6)

Especificação: `docs/PLANO_SENTIDOS_2026-11-27.md` §8. Relatório com todos os números: `docs/RELATORIO_CODER_SENTIDOS_2026-11-27.md`. Tag do código anterior: `antes-sentidos`. **Nada foi lançado** (nem piloto nem campanha).

Decisões de código que o plano não trazia (todas [INFERÊNCIA], escolha do Coder):
- **Uma matemática só** (`core/control/brain_math.hpp`, `GENESE_HD`): o cérebro roda na CPU, no WASM e na GPU a partir do mesmo arquivo, com cópias literais de `det::sin/exp/tanh` (a GPU confere 1,1e6 entradas bit a bit). `detmath.hpp` não foi tocado.
- **Soma global pré-calculada com associação definida:** a camada oculta é `tanh((b + Σ_local w·x) + G)`, com `G = Σ_global w·g` calculada uma vez por bicho. Não é a soma sequencial simples (a associação é outra), mas é a mesma na CPU e na GPU, e economiza 40% das multiplicações da 1ª camada.
- **Reduções de ordem fixa** (CM, velocidade do CM, α·x, β·x): 256 faixas por `i mod 256` + árvore binária fixa, emulada na CPU (`reduceFixed`) exatamente como o bloco de 256 threads. Resultado: a GPU em double é bit a bit a CPU também com cérebro (12 de 12: 4 criaturas × 3 pistas).
- **Fábrica única** `makeCreature`; `controllerFor` (neat.hpp) encerra o programa se o genoma tem cérebro (zoo, inspect, reeval, trackcal dão erro). O JSON do cérebro é um bloco `"brain":{"version":2,...}` só no fim; sem cérebro o JSON é idêntico byte a byte (25 de 25 genomas reais da TR_s12 conferidos).
- **Partes da mutação:** `MutationRates::bodyShare` (0,5) e `brainShare` (0,25), um único `u = rng.uniform()`; sem cérebro, exatamente o `chance(0.5)` de antes. `--brain-share 0` = o portão do cérebro mudo; `--fixed-body` põe `bodyShare = 0`, `brainShare = 0,5`, sem imigrantes e sem genocídio.
- **Rótulo de linhagem:** com cérebro, o filho de mutação de cérebro sai como "mutação (cérebro)" no `lineage.csv` (só com cérebro).
- **Achado — amostragem na borda da célula:** com o CM em x = 0 exato as 61 amostras da visão caem nas bordas das células de 5 cm e `floor` decide por arredondamento; em movimento é irrelevante.
- **Achado — energia criada (T9):** com cérebro de saída aleatória o quadrúpede cria até 2,6 J (escala 1,0) a 3,1 J (escala 3,0) por 8 s (cego: 0,49 J). Reportado; o detector do CM e a validação em pistas inéditas continuam sendo a defesa (R7 do plano segue aberto).

## 2026-11-27 — Sentidos: piloto (semente 11, 100 gerações) e lançamento da campanha recomendada

- **Código:** E1–E6 do Coder (`docs/RELATORIO_CODER_SENTIDOS_2026-11-27.md`); auditoria: aprovado com condições (`docs/AUDITORIA_SENTIDOS_2026-11-27.md`).
- **Régua (§5.7) aprovada pelo Felipe** em 27/11 ("Manda bala" em resposta à mensagem que a descrevia: ganho ≥ 20% nos 3 de 3 corpos, banco novo 40–59). Pela condição C1, a frase primária é "o cérebro ajudou"; "usa a visão" só se a lesão de visão derrubar ≥ 20% nos 3 corpos. A1 sem correção.
- **Piloto (C3 ok):** exeMd5 500b0919… no config.txt; geração 0 idêntica à do TR_p11. s/geração (em par): TR_p11 44,8; completa 50,9 (1,14×); média 53,1 (1,18×). Inválidas no treino: 91 (TR_p11) × 52 × 74; NaN/explosão 0.
- **Tamanho (regra §5.2):** 5 melhores (rawMean) no banco 0–9, CPU double, intactos: completa 1,448 m, **média 1,879 m (+30%) → fica a `media`**. Ressalva: n = 1, 100 gerações, e a vantagem vem de 2 genomas do mesmo corpo de 571 voxels (3,00 e 2,53 m). CPU: 0/100 inválidas.
- **Lançado:** `runs/sentidos_campanha.sh` (CF 6 rodadas × 400 gerações, depois CO SENS_s12 e s13 × 540), com `--brain media`.

## 2026-11-27 (noite) — Sentidos CF: defeito do `--fixed-body` (o corpo "fixo" mudava) e correção

- **Sintoma** (rodadas CF, executável congelado `runs/bin_sentidos/`, já mortas): `CF_cerebro_s12` tinha 25 cópias válidas de 224 voxels na g000, mas na g050 24 dos 25 tinham **0 voxels** (a mediana do log.csv ficou em 0 até o fim); `CF_cego_s12` (g260) e `CF_cego_s13` (g70) tinham corpos de outros tamanhos (0, 102, 170 voxels; 392 voxels num corpo de 499). Esses `runs/CF_*` são **inválidos** e não entram em nenhuma análise.
- **Causa** [VERIFICADO]: o `InnovationTracker` da rodada recomeçava do zero, mas o genoma do arquivo vem de OUTRA rodada (ids de nó até 370 e inovações até ~370). Uma mutação de ritmo (nó novo, ligação nova) ganhava um id de nó ou um número de inovação **já usado pelo corpo do arquivo**: o genoma ficava com nós de mesmo id e a síntese, que agrupa os genes por inovação, fundia genes diferentes (na g010 já havia a ligação 13→7 do corpo trocada por 14→11 com a mesma inovação 32). O corpo mudava no primeiro indivíduo vindo da síntese, e os filhos dele herdavam o corpo estragado. O mesmo caminho atinge os 3 corpos; não afeta a CO nem o cego (genomas nascidos no próprio rastreador). A "separação de partes" estava certa: a mutação de ritmo só toca ligações e nós da parte do ritmo.
- **Suspeita da geração 0 (0,38 m):** descartada. Os 25 genomas da g000 de `CF_cego_s12` e `CF_cerebro_s12` são idênticos ao arquivo (nós, ligações, frequência 4, força 0,2). Reavaliado na CPU (double, 20 s) na MESMA pista da g0 (semente 1264167986720720415, calibrada, regra V2): 0,454 m (a GPU em float deu 0,379). É a pista, não a cópia: a g1 já dá 9,7 m em outra pista. Os 4,2 m do banco são a média de 20 pistas.
- **Correção** (só o caminho `--fixed-body`): `InnovationTracker::reserveFor` (registra o par e a inovação de cada ligação do genoma do arquivo e põe os contadores de inovação e de id de nó acima dos dele), chamada no início de `runAfpo` só com `fixedBody`; e uma **trava**: com corpo fixo, todo indivíduo novo (filho de ritmo, de cérebro, síntese, qualquer operador) tem a grade de materiais conferida contra a do arquivo antes de ser avaliado; se diferir, a rodada aborta com mensagem em vez de simular outro corpo em silêncio.
- **Teste** (`testFixedBody`, em `genese-tests`): 400 mutações de ritmo em cadeia a partir do corpo `CF_s12_id5715.json`: com o rastreador do zero, **394 genomas com colisão e 341 com o corpo mudado** (reproduz o defeito); com `reserveFor`, 0 e 0. Mais uma rodada curta e completa (AFPO, cérebro `media`, síntese, 10³): todos os indivíduos de todas as gerações têm a grade do arquivo.
- **Executável novo:** `runs/bin_sentidos_cf/` (md5 em `experiments/sentidos_cf.md5`); `experiments/sentidos_CF_jobs.txt` e `sentidos_ABL_jobs.txt` (as ablações usam o mesmo `--fixed-body`) passam a usá-lo. O `runs/bin_sentidos/` continua intocado e é o da CO. **md5 de `genese-evolve-gpu`: 860673b1c04b42f4cc26acc8b2a374f0** (os outros 3 em `experiments/sentidos_cf.md5`). Verificações: `genese-tests` 5043 verificações, 0 falhas (5039 + 4 do teste novo); sem `--fixed-body`, GPU, 3 gerações, mesma linha do TR_s12 (cego e `--brain media`): as 3 populações salvas e o log.csv (menos os segundos) saem **byte a byte iguais** aos do `runs/bin_sentidos/` (md5 500b0919…); CF_cerebro_s12 de 3 gerações no executável novo: 25 indivíduos de 224/27/97 (voxels/músculos/osso) em todas as populações, `analysis/sanidade.py` OK.

## 2026-11-29 — Sentidos: resultado da campanha recomendada (relatório do Auditor)

- Relatório: `docs/RELATORIO_SENTIDOS_2026-11-29.md` (CPU double, banco novo 40–59). Corpo fixo rodado com o executável corrigido (`runs/bin_sentidos_cf/`), lançado por `experiments/lancar.sh` (fumaça OK, nenhuma FALHA do vigia).
- **CF, cego × cérebro (linha de base B0):** s12 5,46 × 7,03 (+28,8%; B0 4,70); s13 5,92 × 9,58 (+61,9%; 4,70); s14 5,32 × 6,10 (+14,7%; 4,18). **Veredito: NÃO APROVADO pela régua.** Na leitura "≥ 20% nos 3 corpos" (a da mensagem aprovada pelo Felipe) o s14 falha; na do plano §5.7 (mediana) falha o critério de validade no s13 (80% das simulações do cérebro válidas). As duas leituras dão o mesmo veredito.
- **"Usa a visão": NÃO** (lesão da visão: 7,6%, −14,7%, 6,5%). Desligar o cérebro (δ = 0) derruba 40%, 55% e 30%; o ganho é maior na pista plana (×2,3 a ×2,8): o cérebro faz o corpo andar melhor, não olha a pista. Sem a ablação "sem sentidos", sentir × onda mais rica não se separa. O cérebro gasta 18 a 35% menos trabalho por metro.
- **CO (n = 2, descritivo):** SENS abaixo do TR no banco novo (2,66 × 2,88; 3,10 × 3,79); nas SENS o δ = 0 quase não muda a nota (o cérebro coevoluído não foi usado).
- **Risco R3 confirmado no s13:** só 33/50 simulações do cérebro com a mesma validade em GPU float × CPU double (11 válidas só na GPU).
- Bichos para fotos/site: CF_cerebro_s13 id 9827 (11,09 m), CF_cerebro_s12 id 10161 (7,86 m), CF_cerebro_s14 id 10144 (7,19 m).

## 2026-11-29 — Evolução incremental: código, portões e filas (Coder; NADA lançado)

Plano: `docs/PLANO_INCREMENTAL_2026-11-29.md`. Relatório com todos os números e decisões: `docs/RELATORIO_CODER_INCREMENTAL_2026-11-29.md`. Tag do código anterior: `antes-incremental`.
- **Feito:** `--init-pop` (população inicial = a final da etapa anterior, genoma e id exatos, reavaliada), `--freeze-body` (corpo travado POR INDIVÍDUO, trava que aborta, síntese por grupo de corpos idênticos), transição de cérebro neutra ao liberar sentidos (`brainRelease`) com **verificação de identidade na partida** (`identidadeEtapa=OK n=25`), pistas pareadas por tempo absoluto (`--track-seed/--track-gen-offset`) e **checkpoint/retomada exata** (`--save-state-at`, `--resume`) para estender uma etapa de 300 para 400 gerações (decisão do Felipe: 300 por etapa e +100 se sobrar tempo).
- **Números:** `genese-tests` 5128 verificações, 0 falhas. Retomada: 3 + 2 gerações = 5 diretas, **byte a byte** (log sem `seconds`, linhagem, auditoria, `best.jsonl`, 5 populações, config), na GPU. Caminho antigo intacto: TR_s12 41 gerações e CF_cerebro_s12 3 gerações idênticos aos de `runs/`. Transições: CPU double 12 de 12 idênticas (controle sem zerar: 8 de 8 mudam); GPU double e float idênticos em `nobrain:senses`, `senses:vision`, `vision:open` (controle: 0 de 4). Custo medido: I2 com os corpos grandes do TR_s14, uma rodada sozinha, ~30–38 s/geração.
- **Sanidade:** S1–S10 em `analysis/sanidade.py` (desvio declarado: S6 usa a silhueta, porque o `bodyHash` inclui a fase dos músculos, que evolui no corpo travado) e `analysis/sanidade_teste.py` (14 casos quebrados de propósito, todos FALHAM). Saída igual à antiga em TR_s12, CF_cerebro_s12 e SENS_s12.
- **Filas** (não lançadas): `experiments/incremental_s{12,13,14}_{A,B,C,extA,extB,extC}.txt`, lançáveis só por `experiments/lancar.sh` com `experiments/incremental.md5` (executável congelado em `runs/bin_incremental/`, `genese-evolve-gpu` md5 c2d0b083010cd18dc1705af198e1ba11). Ainda abertas e deixadas como parâmetros/anotações: energia como 3º objetivo (mantida), pré-teste da pista difícil (não feito; variante fora das filas).

## 2026-11-29 — Evolução incremental lançada

- Código: Coder (`docs/RELATORIO_CODER_INCREMENTAL_2026-11-29.md`); auditoria: aprovado com condições (`docs/AUDITORIA_INCREMENTAL_2026-11-29.md`). Pista difícil descartada no pré-teste (nenhum bicho passa cerca > 19,4 cm).
- **Pré-registro:** a régua do plano §5 (critério comum: D > 0 em 3/3 sementes, mediana dos ganhos ≥ 20%, validade ≥ 90% por semente; banco 100–119, CPU double), C2 e T1 incluídos (por último, cortáveis) e a extensão +100 válida só para os pares I×C a 400 (P3 sempre a 300/900). Foram as recomendações do orquestrador; o Felipe respondeu "só deixa rodando" sem objeção explícita (aprovação tácita, registrada como tal). 300 gerações por etapa, 3 sementes, energia mantida.
- Driver 565.90 (runs/incremental_driver.txt). Lançado pelo agendador de 2 vagas `experiments/incremental_campanha.sh` (cada rodada pelo `lancar.sh`, com fumaça e vigia).

## 2026-12-02 — Natureza: corpos prontos (quadrúpede, lagarta, hexápode) com só o ritmo e o cérebro evoluindo (Coder; NADA lançado)

Pedido do Felipe: "simular que a evolução já chegou nas quatro patas": partir de corpos no formato da natureza, evoluir só o ritmo (e o cérebro) na pista com obstáculos e ver se passam. Até aqui o `--fixed-body` só aceitava um GENOMA (CPPN), e as CPPNs evoluídas nunca desenharam pernas.
- **O que entrou (opção nova `--fixed-grid nome|arquivo`, desligada por padrão):** o corpo é uma GRADE de voxels pronta (corpo embutido ou arquivo de texto em camadas, formato em `core/body/natureza.hpp`: `.` vazio, `s` mole, `r` osso, `m` músculo), colocada no cubo `--grid` (centrada em x e z, apoiada no chão) e **gravada no genoma** (`Genome::fixedGrid`, N³ caracteres; o JSON só traz a chave quando ela existe). Por isso replays, confirmação na CPU, reeval, inspect e o site (WASM, ao ser recompilado) desenham o mesmo bicho sem ler o config.txt (regra 3, a mesma do `falloff`). `expressBody` lê os materiais da grade; **a fase de cada músculo continua vindo da parte de ritmo da CPPN** (π·tanh da saída, no centro da célula). Não há maior componente, queda ao chão nem piso de tamanho (a grade é dada; `placeInCube` recusa peças soltas, grade que não cabe e corpo sem músculo). Liga o mesmo modo do `--fixed-body` (sem mutação de corpo, sem imigrantes nem genocídio, trava que aborta se algum indivíduo tiver outra grade, `reserveFor` do rastreador). Sem `--fixed-body`, a CPPN de ritmo inicial é sorteada da `--seed` (fluxo PCG32 próprio "NATUREZA"; os 25 indivíduos da geração 0 são cópias dela, como no CF): **a semente comum ao par cego/cérebro dá o mesmo bicho de partida**. Com `--fixed-body`, é o genoma do arquivo. `config.txt` (só com a opção): `fixedGrid`, `fixedGridMd5` (md5 da cadeia de N³ caracteres), `fixedGridVoxels/Muscles/Rigid`. Síntese e cruzamento conservam a grade.
- **Corpos (10³, apoiados no chão; desenhos em `natureza.hpp`):** `quadrupede10` = 168 voxels (32 músculo, 72 osso, 64 mole): tronco de 2 camadas 10×6 com borda rígida e miolo mole sobre 4 pernas 2×2 de 3 de altura (osso em cima, 2 de músculo embaixo); `lagarta10` = 120 voxels (80 músculo, 0 osso, 40 mole): 10×3×4, barriga e dorso de músculo com o miolo mole; `hexapode10` = 98 voxels (12 músculo, 54 osso, 32 mole): tronco 10×2×4 com borda rígida sobre 6 pernas finas de 1 voxel e 3 de altura. Os presets pequenos de `presets.hpp` (quadrúpede 6×3×4 = 72 voxels, lagarta 10×2×3 = 60) NÃO serviam como estavam: ficam abaixo do piso de 10% da grade (100 voxels) dos CF e são pequenos para 10³; os novos seguem a mesma ideia em escala de 10³.
- **Medido antes de lançar (CPU double, física 40×2, pista calibrada espelhada, regra V2, 20 s; K ritmos ALEATÓRIOS = a CPPN de ritmo sorteada, sementes 1..K; ferramenta descartável):**

| corpo | válidos | nota média | melhor | observação |
|---|---|---|---|---|
| quadrupede10 | 8/8 | 0,40 m | 1,07 m | centro de massa a 36 cm em 2 s (pernas levantam o tronco) |
| lagarta10 | 8/8 | 0,43 m | 1,35 m | corpo baixo (centro a 16 cm) |
| hexapode10 | 14/16 | 0,34 m | 1,07 m | 2 de 16 "voxel invertido" (perna fina de 1 voxel esmagada em certos ritmos; a seleção as descarta); centro a 34 cm |

  Nenhum explode (maior vmax 24,5 m/s, na lagarta, abaixo do teto 100 m/s da V2) e nenhum passa de um obstáculo com ritmo aleatório (era de se esperar: a 1ª parede está a 1,5 m e a melhor nota é 1,35 m). Isto é só o ponto de partida; a pergunta da rodada é o que a evolução do ritmo faz a partir daí. Uma variante do hexápode com o pé de osso (6 músculos) foi medida e descartada (não conferi o número a tempo; não é a usada).
- **Testes:** `genese-tests` **5237 verificações, 0 falhas** (5128 + 109 do novo `testFixedGrid`: leitor com 5 entradas estragadas recusadas, contagens dos 3 corpos, colocação no cubo, JSON sem a chave idêntico ao de sempre e ida e volta com ela, `expressBody` = grade + fase da CPPN, 60 mutações de corpo da CPPN sem efeito e 60 de ritmo sem mudar nenhum material, cadeia malformada vira corpo vazio e não outro bicho, o corpo independe de `BodySpec.resolution`, 3 corpos × 3 ritmos × 2 s válidos com o centro de massa do quadrúpede e do hexápode acima de 22 cm, rodada curta e completa AFPO 10³ com 30 indivíduos todos com a grade e a contagem do desenho). **Sanidade** (`analysis/sanidade.py`, chave `fixedGrid` do config.txt): em toda população salva, todo genoma traz a MESMA cadeia, com o md5 do config.txt, e (voxels, músculos, osso) = o do config.txt = o simulado; rodada curta de fumaça (quadrúpede + cérebro, 4 gerações) OK; cópia com um voxel trocado numa população → FALHA "2 grades diferentes"; cópia sem a chave num genoma → FALHA "sem a grade gravada". (Não acrescentei esses dois casos ao `sanidade_teste.py`.)
- **Portão de identidade (sem a opção, byte a byte):** a GPU está ocupada pela fila CFB, então NÃO rodei o portão de 40 gerações na GPU. Rodei uma versão em **escala reduzida, na CPU** (anunciada): executável do HEAD anterior (`git archive`, construído à parte) × o novo, mesmos argumentos. (A) AFPO comum com pista, grade 6³, pop 8, 20 gerações, 2 s, genocídio e síntese; (B) `--fixed-body CF_s12_id5715.json --brain media`, 10³, pop 6, 6 gerações. `log.csv` (sem `seconds`), `lineage.csv`, `audit.csv`, `best.jsonl`, `population.jsonl`, as 3 populações salvas e o `config.txt` (fora da proveniência): **todos idênticos** nos dois cenários. `genese-detcheck` (criaturas à mão): saída idêntica. **Falta, antes de lançar (a GPU livre):** `experiments/portao_identidade.sh runs/bin_incremental/genese-evolve-gpu runs/bin_natureza/genese-evolve-gpu <pasta>` e a fumaça do `lancar.sh` (que roda na GPU) [NÃO TESTADO]. O executável congelado, na CPU (sem `--gpu`), produziu em 3 gerações com `--fixed-grid hexapode10` arquivos byte a byte iguais aos do executável de CPU de desenvolvimento.
- **Congelado:** `runs/bin_natureza/` (construído da árvore limpa (HEAD `0799fed`, código em `aab8407` e `d2276a9`); `-DCMAKE_CUDA_COMPILER=/usr/local/cuda-12.6/bin/nvcc`), `experiments/natureza.md5`: `genese-evolve-gpu` **a6066ce9f89b697bed0aab5b30e6dc2d** (gpu-check 4c1c7193…, gpu-proto 9c9f7772…, libgenese_core.a 73b6d55d…).
- **Fila (NÃO lançada):** `experiments/natureza_jobs.txt` (gerada por `experiments/gerar_fila_natureza.py`): `NAT_{cego,cerebro}_{quad,lagarta,hexa}`, 300 gerações, a mesma linha do CFB trocando `--fixed-body` por `--fixed-grid`, `--brain media` nos braços com cérebro, sementes 221 (quadrúpede), 222 (lagarta), 223 (hexápode), comuns ao par. Lançar só por `BIN=runs/bin_natureza/genese-evolve-gpu experiments/lancar.sh experiments/natureza_jobs.txt 2 experiments/natureza.md5`, depois que a fila CFB liberar a GPU.
- **Limites a lembrar:** (i) 1 semente por corpo, descritivo; (ii) a CPPN de ritmo inicial é UMA, copiada nos 25 (se der azar de partida, só as mutações de ritmo diversificam); (iii) o site (`wasm/live.cpp`) só desenha esses genomas depois de recompilar o WASM (não toquei em `web/` nem `wasm/`); (iv) a trava do laço compara materiais, e a grade é a mesma por construção; a fase evolui.

## 2026-12-03 — Fechamento: site publicado, PDF do grupo, relatórios finais

- Site publicado no Cloudflare Pages: **https://genese-8eb.pages.dev** (projeto `genese`; `experiments/publicar_site.sh` monta `dist/` com os 45 arquivos versionados de `web/`, 1,6 MB; deploy com `npx wrangler@3 pages deploy dist --project-name genese`). Conferido: todas as páginas 200, `application/wasm`, duelo renderizado no headless a partir do endereço público. O token de deploy é do Felipe (expira em ~3 semanas) e não foi salvo.
- PDF do grupo atualizado (22 páginas, vereditos finais, link do site). README com o link.
- Relatórios finais: `docs/RELATORIO_INCREMENTAL_2026-12-03.md`, `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md`, `docs/CONFERENCIA_FINAL_2026-12-03.md`.
- Incidentes do dia, registrados em `docs/SANIDADE.md`: falso alarme do vigia (NaN por contagem absoluta → taxa), ABI da ferramenta de análise contra biblioteca congelada (§7), falso negativo do portão de identidade (filtro do config só de um lado; corrigido).

## Planos futuros registrados

- **Fase 3:** sentidos (cérebro de nível 2), **corridas** em pistas com rampas, curvas e obstáculos, e a **Arena** (sumô entre criaturas, coevolução com placar Elo e torneio do zoológico). Ideia do Felipe.
- Experimento "custo energético × distância pura" (rodada D).
