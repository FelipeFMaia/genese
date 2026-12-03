# Próximos passos depois da campanha incremental (O Auditor, 2026-12-01)

> **Pedido.** Estudar o que seria MELHOR fazer diante da hipótese de trabalho do Felipe e do orquestrador ("o limitante é o corpo, e não a informação nem o cérebro"), com evidência dos nossos dados e da literatura, e propor 2 ou 3 opções ordenadas com custo, risco e o que cada uma responde.
> **Estado:** rascunho da fase 1 (escrito em 01/12, com a análise na CPU da campanha incremental ainda rodando). A §7 é atualizada na fase 2, com os números da régua.
> **O que eu fiz:** li os relatórios do terreno, dos sentidos, o plano e a auditoria do incremental e o DIARIO de 26/11 a 29/11; contei a composição de corpos de todas as populações salvas da campanha; reanalisei CSVs já gravados (pré-teste da pista difícil, CF, TR, B0, TR0, calibração) com um script meu que reconstrói os obstáculos de cada pista; rodei **uma** verificação nova na CPU (3 campeões da planície no banco de teste, 60 simulações, `nice 15`, 2 threads); li 8 artigos (PDFs em `.../scratchpad/pdfs_corpo/` e `pdfs_incr/`). Não alterei código, filas nem o git; não usei a GPU.
> **Rótulos:** **[VERIFICADO: fonte]** conferi pessoalmente; **[NÃO VERIFICADO]** não consegui conferir; **[INFERÊNCIA]** raciocínio meu, explicado.
> **Scripts (fora do git):** `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/corpo/` (`pistas2.cpp`: lista os obstáculos de cada pista do banco; `bloqueio.py`: taxa de passagem por tipo e altura e "o que parou o bicho"; `comp.py`: composição de corpos por população).

---

## 0. Em meia página

**A hipótese "o limitante é o corpo" está certa na forma, mas errada no lugar.** Os nossos dados dizem que o que limita são **os corpos que a nossa busca guarda**, e não o espaço de corpos de voxel nem a física:

1. **Correção de um erro meu (CRÍTICO para a narrativa): o "teto físico de 19,4 cm" da auditoria de 29/11 é um artefato.** A pista sorteia cada obstáculo em [mín, mín + (máx − mín)·dificuldade], e a dificuldade começa em 0,2 e só chega a 1 no fim dos 40 m (`core/physics/terrain.cpp:99–103`). Na pista difícil, a cerca mais alta possível nos primeiros metros é 17,4 + 0,2 × 10,3 = **19,5 cm**. Os bichos andam 2 a 5 m, então **nunca encontraram uma cerca acima de ~20 cm**. Quando encontraram cercas de 18–20 cm, passaram **33%** delas (19 de 57) [VERIFICADO: `bloqueio.py` sobre os CSVs do pré-teste]. Não há teto medido: há censura.
2. **A física e o controle cego permitem muito mais.** Na calibração de 24/11 (obstáculo único, 5 fases), campeões da planície que **nunca viram um obstáculo** passaram cercas de 20 cm em 5 de 5 (RE_lim_s13 id 6597 e id 7025; E2_lim_s10 id 9966) e de **30 cm em 2 de 5**; degraus de 30 cm em 3 de 5 [VERIFICADO: `runs/trackcal/v2b/cal_obst.csv`].
3. **As populações da campanha incremental colapsaram para 3 corpos, e 2 deles são "zumbis".** Em todo braço, na g299, sobram 3 corpos em proporção ~9/8/8: um andador (s13: 254 voxels, 180 de músculo; s14: 476/336) e dois corpos de 100–120 voxels com **1 a 12 voxels de músculo**. Na semente 12 **não sobra andador**: os 3 corpos têm 7, 2 e 1 voxel de músculo em ~105 (de I3 em diante, só 2 e 1) [VERIFICADO: `comp.py` em `runs/{I2,I3,I4,C3,C4,F}_s1x/population_g299.jsonl`]. O mecanismo é o Pareto distância × energia com a idade igual para todos (§1.4). Logo, **2/3 das vagas foram gastos em corpos que não andam**, e na s12 o cérebro controla 1 a 2 voxels de músculo.
4. **A literatura descreve exatamente isso:** com um objetivo de custo e um ambiente difícil demais, "the majority of selection bears down on the simplicity objective, and therefore simpler morphologies evolve" (Auerbach & Bongard 2014). E corpos que vencem obstáculos (pernas, ganchos, membros) aparecem quando **cada corpo recebe um controle otimizado antes de ser julgado** (EvoGym 2021, Gupta 2021, Strgar 2024) e com populações de centenas (Sims 1994: 300; Gupta: 576), não com μ = 25 em 540 gerações num ambiente ruidoso.

**Recomendação (§4):**
- **Opção A (agora, CPU, zero código no núcleo, ~1 dia):** fechar o diagnóstico com o que já existe: curvas de passagem por altura em cada braço, decomposição "velocidade na planície × retenção nos obstáculos", composição dos corpos e o **controle positivo** "campeões da planície, cegos, no mesmo banco de teste" (já rodado: §1.6; média 5,19 m, o melhor 7,26 m, validade 77%).
- **Opção B (em seguida, GPU ~8 a 11 h, zero código):** corpo fixo (`--fixed-body`, o CF) com **corpos bons** (2 campeões da planície), cego × cérebro. Responde se o cérebro e a visão passam a servir quando o corpo consegue agir, e põe um número em "quanto o corpo manda".
- **Opção C (férias e artigo):** refazer a busca de corpos: corrigir o A1, tirar a energia do Pareto (ou virar restrição), μ ≥ 50, ≥ 1.500 gerações, nota mais robusta, e só depois discutir codificação com membros (Karl Sims com pele de voxel), grade maior e força do músculo.
- **Até a apresentação, a prioridade é a entrega exigida** (README, vídeo, comentários do código) e o site. A e B rodam em segundo plano e cabem; C não cabe.

---

## 1. O que os nossos dados dizem

### 1.1 O "teto de 19,4 cm" é censura pela rampa de dificuldade (correção da `AUDITORIA_INCREMENTAL` §4)

- **Mecanismo** [VERIFICADO: `core/physics/terrain.cpp:99–103`]: `sized(lo, hi)` = lo + (hi − lo)·dificuldade·U(0,1), com dificuldade = `easy` + (1 − `easy`)·progresso, `easy` = 0,2 e progresso medido nos 40 m da pista.
- Na pista difícil (`fenceMin` = 0,174, `fenceMax` = 0,277): a cerca mais alta possível vai de 19,5 cm no início a 21,6 cm aos 10 m [INFERÊNCIA: conta direta]. Na calibrada: de 11,1 cm no início a 15,3 cm aos 10 m.
- Os "maiores obstáculos vencidos" de todos os relatórios (12–15 cm na calibrada; 18,9–19,4 cm na difícil) são **exatamente** o que a rampa deixa encontrar no trecho que os bichos percorrem. Não medem capacidade.
- **Taxa de passagem no próprio lugar** (cada obstáculo alcançado conta como uma tentativa: passou se o centro de massa passou do fim dele; "parou" se foi o primeiro não vencido e o centro de massa terminou a menos de 1 m do início dele) [VERIFICADO: `bloqueio.py`]:

| grupo (pistas) | cerca 8–10 cm | 10–12 | 12–14 | 14–16 | 16–18 | 18–20 | > 20 cm |
|---|---|---|---|---|---|---|---|
| pré-teste, pista difícil (TR, CF, g539; 140–149) | — | — | — | — | 34/92 (37%) | 19/57 (33%) | **nenhuma alcançada** |
| CF cérebro (40–59) | 168/183 (92%) | 112/127 (88%) | 40/60 (67%) | 7/14 (50%) | — | — | nenhuma alcançada |
| CF cego (40–59) | 130/160 (81%) | 64/89 (72%) | 16/31 (52%) | 0/1 | — | — | — |
| TR, os 5 de cada semente (0–19) | 137/183 (75%) | 57/97 (59%) | 9/35 (26%) | — | — | — | — |

- Com o limiar de "parou" em 0,5 m em vez de 1 m, as taxas sobem alguns pontos (pista difícil: 45% e 38%), e a conclusão não muda [VERIFICADO].
- **O que parou os bichos** (primeiro obstáculo não vencido, simulações válidas): na pista difícil, buraco 115, lombada 98, cerca 96, degrau 68; no TR, buraco 205, lombada 196, degrau 159, cerca 137 [VERIFICADO]. **A falha é espalhada por todos os tipos**, inclusive pelos pequenos: no TR, cercas de 8–10 cm falham 25% das vezes e buracos de 30–40 cm, 38%.
- **Leitura [INFERÊNCIA]:** os bichos não batem num muro de altura; eles têm uma **confiabilidade por obstáculo** de ~60–90% e param no primeiro azar. Com p = 0,75 por obstáculo, o número esperado de obstáculos vencidos antes de parar é p/(1 − p) = 3, que é o que se vê (1,6 a 6 por pista).
- **Consequência para a apresentação:** a frase "nenhum bicho passa de 19,4 cm" **não pode ser usada**. A frase certa: "nas distâncias que os bichos alcançam, a pista só oferece cercas até ~20 cm; nessas, eles passam um terço das vezes".

### 1.2 A física permite cercas de 20 a 30 cm (calibração de 24/11)

Obstáculo único em x = 1,5 a 2,1 m (5 fases da marcha), CPU double, regra V2, cada corpo na rotação em que anda melhor [VERIFICADO: `runs/trackcal/v2b/cal_obst.csv`; contagem minha]:

| corpo (origem: planície, cego) | cerca 15 / 20 / 30 / 40 cm | degrau 15 / 20 / 30 cm |
|---|---|---|
| RE_lim_s13 id 6597 (190 voxels, 143 de músculo, 0 de osso) | 5/5 · 5/5 · **2/5** · 0/5 | 3/5 · 4/5 · **3/5** |
| RE_lim_s13 id 7025 (160, 120, 0) | 5/5 · 5/5 · **2/5** · 0/5 | 5/5 · 3/5 · 0/5 |
| E2_lim_s10 id 9966 (244, 194, 0) | 4/5 · 5/5 · 0/5 · 0/5 | 5/5 · 4/5 · 0/5 |
| média dos 22 campeões (DIARIO 24/11) | 45% · 25% · 5% · 1% | 50% · 24% · 6% |

- Com a força do músculo de 20%, molas e osso atuais e **controle em malha aberta**, há corpos no nosso espaço que passam cercas de 20 cm sempre e de 30 cm às vezes.
- **Leitura [INFERÊNCIA]:** nem a física nem a força do músculo são, hoje, o teto que se vê na pista. Isso não prova que a física é suficiente para 40 cm (nenhum corpo passou); prova que o que se observa na campanha está abaixo do que a física deixa.
- Ressalva: os corpos têm 30 a 50 cm de altura e 1 m de comprimento (placas e "tapetes" de músculo; `terreno_cpu forma`), não pernas. O que passa a cerca é o corpo inteiro, ondulando por cima.

### 1.3 Velocidade na planície × retenção nos obstáculos

M(banco) = M(plana) × R, com R = "retenção" (quanto da distância na planície sobrevive aos obstáculos) [VERIFICADO: `RELATORIO_TERRENO` apêndice e `RELATORIO_SENTIDOS` §2; R calculado por mim]:

| grupo | banco [m] | plana [m] | R |
|---|---|---|---|
| TR s12 / s13 / s14 | 3,27 / 3,98 / 3,37 | 3,51 / 6,20 / 6,59 | **0,93 / 0,64 / 0,51** |
| TR0 s12 / s13 / s14 | 1,36 / 6,32 / 1,25 | 16,8 / 26,4 / 16,9 | 0,08 / 0,24 / 0,07 |
| CF cérebro s12 / s13 / s14 (plana K = 1) | 7,03 / 9,58 / 6,10 | 8,67 / 20,92 / 10,00 | 0,81 / 0,46 / 0,61 |

- **O TR (treinado na pista) é lento até na planície:** 3,5 a 6,6 m em 20 s, contra 17 a 26 m do TR0. No s12, os obstáculos custam só 7%: **o que limita o TR s12 é a velocidade, não os obstáculos.**
- O cérebro do CF multiplicou a velocidade na planície (×2,3 a ×2,8) mais do que a retenção (que caiu no s13). [INFERÊNCIA] Coerente com "o cérebro aprendeu a andar melhor, não a passar obstáculos" (RELATORIO_SENTIDOS §0).
- Para a fase 2: a análise do incremental mede `PLANA (K = 3)` e `TESTE` dos 5 de cada braço, então R sai de graça por braço.

### 1.4 Composição das populações: 3 corpos, 2 zumbis, e o porquê (achado 3 da auditoria de 29/11)

[VERIFICADO: `comp.py`; (voxels/músculo/osso) × número de indivíduos na g299]

| semente | g000 (I2, F) | g299 de I2, C3, I3, C4, I4, F (todos parecidos) |
|---|---|---|
| s12 | 17 corpos; o maior grupo, 107/7/100 ×4 | I2, C3, F: **107/7/100 ×9, 105/2/103 ×8, 104/1/103 ×8**; I3, C4, I4: **só 105/2/103 e 104/1/103** |
| s13 | 23 corpos | **254/180/32 ×8–10** (o andador), 100/12/0 ×7–10, 100/1/3 ×7–9 (F: o andador é 289/198/46) |
| s14 | 24 corpos | **476/336/46 ×7–9** (o andador), 120/2/118 ×8, 102/2/100 ×8 |

**Mecanismo** [VERIFICADO: `population_g299.jsonl` de I4_s13, I4_s12 e C3_s14: todos os 25 têm `age` = 299; `energyOf` em `core/evo/neat.cpp:608–615`]:
- com o corpo travado, ninguém zera a idade: todos envelhecem juntos, e **o objetivo de idade fica inerte**;
- a energia é **constante dentro de um corpo** (depende só dos materiais);
- então o Pareto (distância, energia) mantém **um grupo por degrau de energia** na frente de corpos: o andador (melhor distância, energia alta) e os zumbis (energia mínima). Dentro de cada grupo, os indivíduos só se ordenam pela distância, e as frentes sucessivas pegam um de cada grupo, daí a divisão ~9/8/8 [INFERÊNCIA: a partir da ordenação por frentes; bate com as contagens].
- Foi o risco R6 do plano ("energia como objetivo segura vagas de corpos ruins"), agora medido: **16 a 17 das 25 vagas**.

**O que isso faz com a campanha [INFERÊNCIA]:**
- nas sementes 13 e 14, cada braço é, na prática, "um cérebro num corpo andador, com ~8 indivíduos" (os 5 escolhidos para a régua devem sair quase todos do andador; a fase 2 confere);
- na semente 12, o cérebro controla **1 a 2 voxels de músculo** num bloco de osso. Ali, nenhum sentido pode mostrar efeito, e a régua (que exige 3 de 3 sementes) fica **reprovada por construção**. Isso tem de estar escrito junto do veredito, como "s12 não informativa (corpo com 1–2 músculos)", e não como "o sentido não ajudou".
- **O I1 (o TR) também é zumbi:** a g539 do TR_s12 é 107/7/100 ×4, 115/7/108 ×3, 120/7/113 ×2…; os bons corpos do TR_s12 (o 5715 de 224 voxels, que com cérebro chegou a 7,03 m) **existiam no meio da rodada e se perderam** [VERIFICADO: `RELATORIO_TERRENO` apêndice, o 5715 veio da g220].

### 1.5 A semente (o conjunto de corpos) explica quase toda a variação; o braço, quase nada

Prévia do treino (GPU float, média do `best_raw_mean` nas últimas 50 gerações) [VERIFICADO: `log.csv` de cada braço; batem com os números do orquestrador]:

| semente | I2 | C3 | I3 | C4 | I4 | F |
|---|---|---|---|---|---|---|
| s12 | 2,41 | 2,81 | 2,08 | 2,10 | 2,16 | 2,19 |
| s13 | 8,54 | 8,99 | 9,43 | 10,00 | 9,72 | 11,49 |
| s14 | 7,67 | 8,02 | 8,46 | 8,59 | 9,04 | 8,74 |

- Entre sementes: ×4. Entre braços da mesma semente: ±10–20%, do tamanho do ruído do recorde. **Não é a régua** (a régua é CPU double, banco 100–119; §7).
- Inválidas no treino: s12 ~0%; s13 e s14, 2 a 7% [VERIFICADO: `invalid_sims`].

### 1.6 Controle positivo: campeões da planície, cegos, no banco de teste da régua

Os 3 campeões da §1.2, **sem nenhum treino em obstáculos e sem cérebro**, avaliados com a mesma ferramenta e o mesmo banco da régua (`bank:100-119`, CPU double, V2, espelhada; config do TR_s13; ferramenta `runs/incremental_analise/terreno_cpu_incremental`).

Os 3 genomas exatos das populações (`RE_lim_s13/population.jsonl` ids 6597 e 7025; `E2_lim_s10/population_g470.jsonl` id 9966), 60 simulações, 9 min de CPU [VERIFICADO: `scratchpad/corpo/planicie3_teste.csv`]:

| corpo | M (20 pistas, inválida = 0) [m] | válidas | mediana [m] | obstáculos vencidos/simulação |
|---|---|---|---|---|
| 6597 (190 voxels) | **7,26** | 17/20 | 8,87 | 4,50 |
| 7025 (160) | 4,78 | 18/20 | 4,44 | 3,35 |
| 9966 (244) | 3,53 | **11/20** | 1,17 | 2,10 |
| média dos 3 | **5,19** | 46/60 (77%) | — | 3,32 |

- Inválidas: as 14 são "voxel invertido" (corpo esmagado no obstáculo), a fragilidade já conhecida dos corpos moles.
- Taxa de passagem no próprio lugar (`bloqueio.py`): cercas de 8–14 cm 86–91%, degraus de 8–16 cm 80–100%, buracos de 30–40 cm 85% — **mais alta que a do TR** (§1.1) com corpos que nunca viram um obstáculo.
- **Leitura [INFERÊNCIA]:** um corpo rápido da planície (6597, 35,8 m em 20 s no plano), cego e sem treino de obstáculo, faz 7,3 m no banco da régua. A comparação com os braços está na §7 (fase 2). É uma comparação **entre campanhas** (outra evolução, 1.500 gerações, regra de velocidade Legacy no treino): vale como controle de capacidade, não como braço pareado.

---

## 2. O que a literatura faz para ter corpos que vencem obstáculos

| trabalho | o que fazem | o que serve para nós | rótulo |
|---|---|---|---|
| **Sims 1994** (SIGGRAPH), §2 e §6 | morfologia como **grafo dirigido** com recursão: membros, segmentos e simetria saem de poucos genes; população ~300, sobrevivem 1/5 | o caminho "cara de bicho" com membros; custo alto de código | [VERIFICADO: §2, §6: "population sizes were typically 300, and the survival ratio was 1/5"] |
| **Cheney et al. 2013** (GECCO), §3.2.1, §3.4, §4.2 | CPPN-NEAT em 10³, 4 materiais, população 30, **1.000 gerações**, 35 rodadas; aparecem "L-Walker", trote e galope com **osso nas pernas longas** | pernas aparecem na planície com CPPN-NEAT; **o custo de músculo piora a nota e reduz o L-Walker** | [VERIFICADO: §4.2 (Penalty Functions): "a cost for actuated voxels does perform significantly worse than a setup with no cost (p = 1.9 × 10⁻⁵)"; Fig. 11: "the L-Walker is more common without a voxel cost"; Fig. 13: "inclusion of stiff material to create bone-like support in longer appendages"; Fig. 15: um robô que desenvolveu "teeth" para se agarrar a anéis-obstáculo] |
| **Auerbach & Bongard 2014** (PLoS Comp Biol), "Multi-objective Selection" | Pareto (deslocamento, simplicidade) em ambientes com blocos de gelo | **é o nosso TR e o nosso incremental**: com custo e ambiente difícil demais, o corpo simplifica | [VERIFICADO: "where the environments become too difficult to succeed in (because the organisms get trapped in the large gaps [...]), multi-objective selection actually results in the evolution of morphologies that are significantly less complex than those that evolve to locomote on flat ground [...] the majority of selection bears down on the simplicity objective"] |
| **Cheney et al. 2018** (J R Soc Interface), §III-D | AFPO com proteção; μ = 25, λ = 25 (população 50), **5.000 gerações** | o nosso μ é o mesmo; as nossas gerações são ~10× menos (540) | [VERIFICADO: "µ = 25 parents and λ = 25 mutants for a population size of 50. Trials last for 5000 generations"] |
| **Bhatia et al. 2021, Evolution Gym** (NeurIPS), §3.3, §5.3, apêndice | voxels 2D; **controle treinado por RL para cada corpo** antes da nota; atuador de **0,6 a 1,6×** o comprimento; tarefas com obstáculos (Hurdler, UpStepper, Climber) | os corpos com pernas e ganchos aparecem com controle otimizado por corpo; **as tarefas mais difíceis (entre elas o Hurdler, de obstáculos altos) não foram resolvidas por nenhum algoritmo** | [VERIFICADO: §1: "none of the baseline algorithms are capable enough to successfully find robots that complete the task in our hardest environments"; §3.3: "the action value u is within the range [0.6, 1.6]"; apêndice: "In Hurdler-v0, the robot is able to clear many tall thin vertical obstacle, but its hook-like jumping design ultimately fails when it gets caught on a wider vertical barrier"; §5.3: "For every task, the hand designed robots are outperformed by at least one algorithm (usually more)", e no Climber "we tested numerous natural robot designs. However, none of them successfully climbed very far"] |
| **Gupta et al. 2021** (Nat. Commun.), "Successful evolution of diverse morphologies in complex environments" | corpos articulados (UNIMAL); **RL por corpo**; terreno variável (morros, degraus, entulho); **P = 576**, torneios assíncronos | bípedes, trípedes e quadrúpedes no terreno variável; diversidade mantida por torneios pequenos | [VERIFICADO: "each evolutionary run starts with a population of P = 576 agents"; "VT/MVT agents tend to be longer along the direction of forward motion and shorter in height"] |
| **Strgar et al. 2024** (RSS), Resumo e Introdução | evolução de corpo por fora, **controle aprendido por gradiente** para cada corpo por dentro; dezenas de milhares de corpos | contra a "premature convergence to simple bodies"; corpo julgado pelo melhor controle que ele admite | [VERIFICADO: Resumo: "has been constricted by [...] premature convergence to simple bodies or clumsy behaviors"; Introdução: "obviates the drastic premature design convergence suffered by previous work"] |
| **Pigozzi et al. 2023** (GECCO), Resumo | voxels; detectar se o corpo passa por uma abertura com tato mínimo | **o sentido só se torna útil com o corpo certo**: é a hipótese que a opção B testa | [VERIFICADO: Resumo: "some robot morphologies facilitate the evolution of more accurate affordance detection, while others do not if all have the same evolutionary optimization budget"] |
| Mertan & Cheney 2024 (já no plano incremental) | controle fixo × aprendível na coevolução | o controle aprendível sofre com a co-adaptação frágil | [VERIFICADO no plano incremental §1.2] |

**Leitura [INFERÊNCIA]:**
1. Ninguém resolve obstáculos altos só com mais sentidos. Quem tem corpos que vencem obstáculos usa (a) um espaço de corpos com **membros** (Sims, Gupta) ou (b) **controle otimizado para cada corpo** antes de julgá-lo (EvoGym, Gupta, Strgar), e (c) populações de centenas a milhares.
2. O nosso desenho tem as três desvantagens: corpos de voxel sem membros explícitos, um controle que coevolui junto (o corpo é julgado com o ritmo que tem no momento), e μ = 25 com 540 gerações numa nota ruidosa (confiabilidade de uma observação ≈ 0,19; DIARIO 24/11).
3. E tem um viés a mais, que a literatura descreve: **o objetivo de energia no Pareto empurra para corpos mínimos quando a tarefa fica difícil** (Auerbach & Bongard; Cheney 2013 com o custo de músculo). O TR virou osso (s12) e o incremental guardou zumbis.

---

## 3. Como testar "o limitante é o corpo" de forma barata

Cada teste abaixo separa uma das quatro explicações: **(F)** física e força do músculo; **(E)** espaço de corpos (a codificação não gera corpos capazes); **(B)** busca (os corpos capazes existem, mas a seleção não os guarda); **(C)** controle.

| teste | custo | separa | já temos? |
|---|---|---|---|
| T1. Curva de passagem por altura no próprio lugar, por braço | 0 (CSVs da análise) | C: o cérebro e a visão sobem a curva no mesmo corpo? | parcial (§1.1); a fase 2 faz por braço |
| T2. Velocidade na planície × retenção, por braço | 0 | velocidade × obstáculo | parcial (§1.3); a fase 2 faz por braço |
| T3. Campeões da planície, cegos, no banco da régua | ~10 min de CPU, 0 código | **B × E/F**: se um corpo de outra campanha, sem treino de obstáculo, empata ou vence os braços com cérebro, o espaço e a física não são o teto; o problema é qual corpo a busca guardou | rodado (§1.6) |
| T4. Corpo fixo (CF) com corpos bons, cego × cérebro (opção B) | GPU ~8–11 h, 0 código | **corpo × controle**: quanto sobe com um corpo capaz, e se o sentido passa a servir (Pigozzi 2023) | não |
| T5. Curva de passagem com obstáculo ÚNICO para corpos com cérebro | ~40 linhas na ferramenta de análise + 2–4 h de CPU | C sem a censura da rampa | não (`genese-trackcal` só aceita genomas cegos) |
| T6. Corpos feitos à mão com pernas (2 a 4 voxels) + ritmo otimizado | código de 0,5–1 dia (`--fixed-grid`, mexe na expressão do corpo, atrás de opção) + GPU | **E**: há no espaço de voxels corpos muito melhores que os evoluídos? Assimétrico: o "sim" é decisivo; o "não" é ambíguo (o meu desenho pode ser ruim; EvoGym §5.3) | não |
| T7. Força do músculo 0,25–0,30 e osso mais duro | mudança de parâmetro físico; GPU | **F** | não; **mexe na física**, invalida comparações com tudo o que já existe |
| T8. A1 corrigido + energia fora do Pareto, no TR | código pequeno + GPU de campanha (~20–40 h) | **B** diretamente | não |

**Por que T3 e T4 vêm antes de T6–T8 [INFERÊNCIA]:** os dados atuais já mostram (§1.2) que existem, no nosso espaço e na nossa física, corpos que passam cercas de 20–30 cm. Antes de mudar a física (T7) ou a codificação (T6), vale medir se **um corpo bom que já temos** resolve o que os braços com cérebro não resolveram. Se resolve, o diagnóstico é "busca" (B), e a correção é na seleção, não na física.

---

## 4. As opções, em ordem

### Opção A — Diagnóstico com o que já existe (recomendada, AGORA)
- **O quê:** T1, T2 e T3 na análise da fase 2; mais as tabelas de composição de corpos dos 5 escolhidos de cada braço (o achado 3) e a correção do "teto de 19,4 cm" em todo texto que o cite.
- **Custo:** 0 GPU; minutos de CPU além da análise já em curso; scripts de análise (fora do núcleo).
- **Risco:** baixo. O único risco é de leitura: T3 é uma comparação entre campanhas (os campeões da planície vêm de outra evolução, com 1.500 gerações e outra regra de velocidade). Serve como **controle positivo de capacidade**, não como braço pareado.
- **Responde:** "o cérebro ou a visão sobem a curva de passagem no mesmo corpo?"; "o limite é velocidade ou obstáculo?"; "um corpo melhor, sem cérebro e sem treino de obstáculo, já chega onde os braços chegaram?".

### Opção B — Corpo fixo com corpos bons, cego × cérebro (recomendada, em seguida)
- **O quê:** `--fixed-body` (o CF, que é de um corpo só e por isso **não tem o problema dos zumbis**) com os corpos dos campeões RE_lim_s13 id 6597 e E2_lim_s10 id 9966.
  - Braços: CF-cego (só o ritmo) e CF-cérebro (`--brain media`, sem máscara), mesma linha do CF de 27/11, 300 gerações (ou 400, igual ao CF; +33%).
  - Os dois genomas já andam em ±x na rotação 0 (`cal_rot.csv`: dx = +35,2 e −29,4 m) e a pista espelhada conta |dx|, então **não precisam de rotação** [VERIFICADO]. A configuração do corpo é igual à do TR (grade 10, piso 0,10, sem queda radial, força 0,20; `config.txt`) [VERIFICADO], e a expressão dá os mesmos 190/143 e 244/194 voxels/músculo [VERIFICADO: `terreno_cpu forma` com o config do TR_s13].
  - Medida: a mesma da régua (5 escolhidos, banco 100–119, CPU double) e as lesões do cérebro (δ = 0, visão plana).
- **Custo:** 4 rodadas; 190–244 voxels ≈ 40–45 s/geração em par (I3_s13: 38,9; corpo de 254 voxels) [VERIFICADO: `log.csv`] → **~8 h de GPU para 300 gerações, ~11 h para 400**. Código: nenhum (só as linhas da fila e o md5 do executável congelado de `runs/bin_sentidos_cf` ou `runs/bin_incremental`). Análise: ~2 h de CPU.
- **Risco:** médio-baixo.
  - Os campeões da planície podem ser frágeis na pista (inválidas): a régua já tem o critério de validade.
  - n = 2 corpos: descritivo, como o CF.
  - A pergunta "a visão passa a servir?" pode dar não de novo. Isso também é resultado: tira a desculpa "o corpo não deixava".
- **Responde:** (i) quanto um corpo capaz vale em metros no banco da régua, com e sem cérebro (a "parte do corpo" e a "parte do cérebro" na mesma tabela); (ii) se a lesão da visão passa a derrubar a nota quando o corpo consegue agir (a hipótese da Pigozzi 2023); (iii) dá **bichos melhores para o site e o vídeo** (rápidos e que passam obstáculos).

### Opção C — Refazer a busca de corpos (férias e artigo)
- **O quê, em ordem:**
  1. **Corrigir o A1** (corpo inviável nunca dominado; matou o T1_s12 com 19/25 sem corpo na geração 30) e **tirar a energia do Pareto** (ou transformá-la em restrição/limiar, ou num objetivo só de desempate). Base: §1.4 e Auerbach & Bongard 2014.
  2. **Mais população e mais gerações:** μ = 50 (λ = 50) e ≥ 1.500 gerações (Cheney 2018: 5.000; Cheney 2013: 1.000 com 30). Custa GPU, mas a GPU está livre de dezembro a fevereiro.
  3. **Nota mais robusta** para corpos: 2 pistas por geração, ou a reavaliação dos sobreviventes (já existe), contra a confiabilidade de 0,19 de uma simulação.
  4. **Currículo de dificuldade automático** (Rudin 2022, §3.1, já citado no plano incremental): o corpo só enfrenta a parte alta da rampa quando vence a parte baixa. A rampa atual nunca mostra obstáculos altos a quem é lento (§1.1).
  5. Só então: **avaliação de cada corpo após um ajuste curto do ritmo** (o "laço interno" de EvoGym, Gupta e Strgar), **grade 12–14³** (pernas de 1 voxel = 10 cm de largura), **membros explícitos** (grafo à la Sims com pele de voxel) e a varredura da força do músculo.
- **Custo:** 1 a 3 semanas de código (o item 5 é o mais caro) e dias de GPU por campanha com ≥ 5 sementes.
- **Risco:** alto para dezembro; adequado para as férias. É a parte que pode virar artigo: "por que a coevolução em terreno simplifica o corpo, e como evitar".
- **Responde:** se, com a busca corrigida, aparecem corpos com membros que vencem obstáculos altos, e se aí os sentidos passam a importar.

---

## 5. O que cabe até dezembro sem prejudicar o site, o README e o vídeo

**Exigências da disciplina** (PROJETO_TECNICO §0): código muito bem comentado, `README.md` com instalação, vídeo de um aluno. O site não é exigido, mas é a vitrine. A data da apresentação continua indefinida.

| bloco | quando | quem | conflita com a entrega? |
|---|---|---|---|
| Fase 2 deste trabalho (régua do incremental, relatório) | 02/12 | Auditor (CPU) | não |
| Opção A | 02/12 | Auditor/orquestrador (CPU) | não |
| Opção B | lançar quando a GPU estiver livre (depois dos C2); resultado ~1 dia depois | orquestrador (só filas; 0 código) | não, se ninguém parar a entrega para acompanhar |
| **Entrega: README, revisão dos comentários, roteiro e gravação do vídeo** | **a partir de agora, em paralelo** | orquestrador e Felipe | é a prioridade |
| Site: campeões do terreno e do cérebro (exige recompilar o WASM com o cérebro, risco R4 do relatório de sentidos), página "Ciência" atualizada | depois da B | orquestrador | médio |
| Opção C | férias | — | sim, se começar antes da entrega |

**O que eu NÃO faria antes da apresentação [INFERÊNCIA]:**
- mudar a física (força do músculo, osso): invalida as comparações com tudo o que já foi medido e exige refazer portões e o WASM;
- rodar o T1_s13 com o A1 aberto: o T1_s12 morreu do A1 na geração 30; o mesmo deve acontecer;
- as extensões +100 da campanha incremental: com 2/3 das vagas em zumbis e a s12 sem andador, mais 100 gerações não mudam a leitura.

---

## 6. Perguntas abertas

1. **Felipe:** a história da apresentação pode ser "o cérebro aprendeu a andar melhor; os sentidos não ajudaram **porque o corpo não deixava** — e eis o controle que mostra isso" (com a opção B)? Ou prefere encerrar a ciência agora e apresentar o incremental como está?
2. **Felipe:** a opção B usa corpos de outra campanha (planície). Aceita como "controle positivo de capacidade", declarado, ou só aceita corpos vindos do próprio terreno?
3. **Orquestrador:** o T1_s13 ainda está na ordem do agendador? Se sim, recomendo tirá-lo (A1).
4. **Todos:** a energia de manutenção como 3º objetivo foi uma decisão de 06/11 para "preservar variabilidade". No terreno ela produziu o oposto (corpos de osso, zumbis). Mantemos nas próximas campanhas?
5. **Todos:** a frase "nenhum bicho passa de 19,4 cm" e "teto físico de 12–15 cm" aparecem em documentos (AUDITORIA_INCREMENTAL §1 e §4, PLANO_INCREMENTAL §0 e §7 R2, RELATORIO_SENTIDOS §9). Proponho uma errata no DIARIO apontando para a §1.1 deste arquivo.

---

## 7. Atualização da fase 2 (números da régua)

> Preenchida em 03/12 (relatório completo: `docs/RELATORIO_INCREMENTAL_2026-12-03.md`). CPU double, banco 100–119, os 5 escolhidos.

| comparação | s12 | s13 | s14 | veredito da régua |
|---|---|---|---|---|
| P1 I3 − C3 (sentidos locais) | −6,8% | +15,8% | +16,5% | NÃO APARECE (lesão "sentidos zerados" −13/−35/−12%) |
| P2 I4 − C4 (visão) | −0,3% | +15,2% | +16,1% | NÃO APARECE (visão plana −2/−5/+4%) |
| P3 I4 − F (um por vez × tudo junto) | +12,4% | −9,0% | +1,8% | sem diferença detectável |
| P0 I2 − C2 (cérebro sem sentidos × só ritmo) | −4,8% | +21,0% | +63,8% | NÃO APARECE (só por s12) |

O que confirma e o que corrige este rascunho:
- **Confirmado (§1.4):** nos s13 e s14 os 5 escolhidos de todos os braços são o andador (254/180/32 e 476/336/46; F_s13 289/198/46); no s12 são **todos 105/2/103** (2 músculos) em I3, C4, I4 e F: s12 não informativa.
- **Confirmado (§1.3):** o ganho dos sentidos vem mais da velocidade na plana (s13: 7,8 → 12,8–15,0 m) do que da retenção nos obstáculos (R cai de 0,81 para 0,56–0,61).
- **Corrigido (§1.6 e texto do grupo):** o controle positivo (campeões da planície cegos, 5,19 m; o melhor 7,26 m) fica **abaixo** dos braços do s13 (I4 8,29; F 9,11) e perto dos do s14 (I4 7,59; F 7,46). "Um corpo bom cego chega perto de onde o cérebro chegou" vale para o s14, não para o s13.
- **Diagnóstico de estabilização:** a etapa 2 (I2) ainda subia na g299 em 2 de 3 sementes; as etapas 3 e 4, não.
- **Recomendação mantida:** opção B (CFB) e Natureza são o próximo dado; as extensões +100 não mudariam a leitura (P1/P2 falham pela lesão, não pelo tamanho).

---

## Fontes

- Auerbach, J. E.; Bongard, J. C. (2014). Environmental influence on the evolution of morphological complexity in machines. *PLoS Comput Biol* 10(1): e1003399 — https://meclab.w3.uvm.edu/papers/2014_CompBio_Auerbach.pdf
- Bhatia, J. et al. (2021). Evolution Gym. NeurIPS — https://arxiv.org/pdf/2201.09863
- Cheney, N.; MacCurdy, R.; Clune, J.; Lipson, H. (2013). Unshackling evolution. GECCO — https://www.uvm.edu/neurobotics/pubs/pdf/2013_CheneyMacCurdyCluneLipson_UnshacklingEvolution_GECCO.pdf
- Cheney, N.; Bongard, J.; SunSpiral, V.; Lipson, H. (2018). Scalable co-optimization of morphology and control in embodied machines. *J R Soc Interface* — https://arxiv.org/pdf/1706.06133
- Gupta, A.; Savarese, S.; Ganguli, S.; Fei-Fei, L. (2021). Embodied intelligence via learning and evolution. *Nat Commun* — https://arxiv.org/pdf/2102.02202
- Pigozzi, F.; Woodman, S.; Medvet, E.; Kramer-Bottiglio, R.; Bongard, J. (2023). Morphology choice affects the evolution of affordance detection in robots. GECCO — https://par.nsf.gov/servlets/purl/10492894
- Sims, K. (1994). Evolving virtual creatures. SIGGRAPH — https://www.karlsims.com/papers/siggraph94.pdf
- Strgar, L.; Matthews, D.; Hummer, T.; Kriegman, S. (2024). Evolution and learning in differentiable robots. RSS — https://arxiv.org/pdf/2405.14712
- Mertan, A.; Cheney, N. (2024) e Rudin, N. et al. (2022): ver `docs/PLANO_INCREMENTAL_2026-11-29.md`, Fontes.
