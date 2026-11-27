# Terreno TR × TR0: a régua aplicada à semente 12 (O Auditor, 2026-11-26)

> Régua: `docs/AUDITORIA_TERRENO_2_2026-11-25.md` §6, lida de forma **descritiva**. O Felipe decidiu rodar 3 sementes
> (12, 13 e 14) e não afirmar efeito (DIARIO, 25/11).
>
> Rodadas: `runs/TR_s12` e `runs/TR0_s12` (540 gerações; executável congelado `runs/bin_terreno/`, md5 em `experiments/terreno.md5`).
> As sementes 13 e 14 ainda rodam na GPU; as colunas delas ficam vazias na §2.
>
> Rótulos: **[VERIFICADO: fonte]**, **[INFERÊNCIA]** e **[NÃO VERIFICADO]**.
>
> O que eu não fiz: não usei a GPU, não mexi no núcleo e não fiz commit. Toda simulação desta análise rodou na CPU, em double, com `nice 10` e 3 threads.

---

## 0. Em poucas linhas

- **Verificação de manipulação (descritiva, n = 1).** No banco de 20 pistas inéditas, os 5 melhores do TR andam **3,27 m** e os do TR0 **1,36 m**: D = **+1,91 m**. O treino com obstáculos deu habilidade em obstáculos. [VERIFICADO: `runs/terreno_analise/s12/TR_estagio2.csv` e `TR0_banco.csv`]
- **Especialização nos dois sentidos (matriz 2 × 2).** Na pista plana, o TR anda **3,51 m** e o TR0 **16,77 m**. Nos obstáculos o TR0 para quase sempre no 1º obstáculo: vence 0,09 obstáculo por pista, contra 1,71 do TR. [VERIFICADO: mesmos CSVs e `TR_plana.csv`]
- **Primária (ramificação, mediana dos 5).** TR **0,324** e TR0 **0,476**, ou seja, na direção **contrária** à hipótese. Em todas as silhuetas até o corte os valores são parecidos: 0,240 e 0,261. [VERIFICADO: `TR_forma.csv` e `TR0_forma.csv`]
  - Ressalva (§4, A2): a ramificação alta do TR0 vem de formas em "L" ou em escada, e não de pernas [INFERÊNCIA a partir das projeções].
- **A diferença mais nítida é de material, não de forma.**
  - A população do TR virou **osso**: mediana de 86% de osso e 9% de músculo por silhueta; 78% das silhuetas têm ≥ 50% de osso.
  - O TR0 **não tem osso**: mediana de 0%, com 16% de músculo.
  - [VERIFICADO: `*_forma.csv`]
- **Frase honesta.** Na semente 12, o treino na pista com obstáculos produziu bichos que vencem mais obstáculos, ao preço de andar pouco no plano. **Não** produziu corpos mais ramificados. A marca do terreno aparece no material (osso), não na forma. É **um caso, não um efeito**.
  - Com 3 sementes, nenhum teste chega a p < 0,05: o Wilcoxon pareado unilateral exato tem p mínimo de 1/8 = 0,125, e o Mann-Whitney 3 × 3 bilateral tem p mínimo de 0,10 [INFERÊNCIA: contagem das permutações].
- **Achado de código (A1, ALTO).** Um corpo **inviável** (abaixo do piso de tamanho ou sem músculo) recebe energia 0 e, por isso, **nunca é dominado** no Pareto do AFPO.
  - No TR_s12, até **15 dos 25** lugares da população foram ocupados por corpos mortos (geração 340).
  - No TR0_s12 isso não aconteceu nenhuma vez.
  - É uma diferença entre os braços que não foi planejada. As sementes 13 e 14 usam o mesmo executável e trazem o mesmo defeito, o que mantém a comparabilidade. Corrigir só depois da campanha.
- **Para o site (§6):**
  - TR: id **6174** (o recordista, 6,91 m no banco em CPU double), **8962** e **7629**;
  - TR0: **13024**, **12754** e **12862**;
  - pista sugerida: **5**.
  - O manifesto `experiments/site_campeoes_terreno.json` já está atualizado.
  - O WASM (Node) reproduz as notas da pista 5 dos 6 bichos [VERIFICADO].

---

## 1. Como foi medido

### 1.1 Ferramentas novas (versionáveis)

- **`analysis/terreno_cpu.cpp`:** avaliador **só de CPU**. É necessário porque o `genese-gpu-check --track-seeds` simula sempre nos dois avaliadores, e a GPU está ocupada.
  - Faz a **mesma conta da CPU** que o `gpu-check`:
    - config pelo leitor único `run_config.hpp`, com piso desligado para genomas de arquivo;
    - pista `trackOf`;
    - simulação igual à de `Evolution::evaluateOne`.
  - Acrescenta:
    - as réplicas S2-f (frequência × (1 + `freqPerturbation(k)`));
    - os pés no chão;
    - o maior degrau e a maior cerca vencidos;
    - um modo `forma`, que dá composição, energia, ramificação, altura ÷ comprimento, silhueta e ocupação sem simular.
  - É ligado contra `build-cuda-coder/libgenese_core.a`, o build do executável congelado. O `genese-gpu-check` de lá tem o mesmo md5 do de `runs/bin_terreno`, e `core/`, `gpu/` e `apps/` não mudaram desde o congelamento (`git diff acefb80 HEAD`, vazio) [VERIFICADO].
- **`analysis/terreno_campanha.py`:**
  - `simular --semente S` roda toda a régua de uma semente. É retomável e grava em `runs/terreno_analise/sS/`.
  - `relatorio --sementes 12 13 14` imprime a tabela da §2, uma coluna por semente, sem simular.
  - `site --semente S` roda os 3 + 3 bichos nas pistas pequenas do site.
- **`experiments/terreno_analise.sh S`:**
  1. confere o md5 do congelado e se `build-cuda-coder` é o mesmo;
  2. compila a ferramenta;
  3. confere que o TrackSpec das duas rodadas é a calibrada espelhada (`terreno_cpu spec`);
  4. roda `simular` com `nice 10`.

### 1.2 Conferência da ferramenta

- **Reprodução do piloto.** Os 5 escolhidos da geração 99 do `TR_p11` (ids 2699, 2494, 2618, 2667 e 2515) nas pistas 0 a 9 do banco deram **2,147; 2,284; 1,681; 1,374; 1,320 → média 1,7612**. São os números do `runs/TR_p11.criterio.txt`, que o `gpu-check` tinha produzido [VERIFICADO: saída do `terreno_cpu` × `TR_p11.criterio.txt`, 3 casas em cada corpo e 4 na média].
- **Corpo e energia.** O modo `forma` reproduz o hash da silhueta do `lineage.csv` e os voxels, músculos, osso e energia gravados nas populações em **todos os 1.163 + 836 indivíduos viáveis** (0 diferenças). Antes do filtro, as 37 diferenças eram todas de corpos que o treino marcou como inviáveis, com 0 voxels (ver A1) [VERIFICADO].
- **WASM.** Os 6 bichos do site na pista 5, rodados no `genese-live.wasm` via `analysis/varrer_pistas.mjs`, deram 6,78; 3,65; 1,95; 1,47; 1,48 e 1,39 m, iguais aos da CPU nativa (`*_site_pistas.csv`) [VERIFICADO].

### 1.3 O procedimento (a régua §6) e os dois desvios declarados

- **Corte em 2B:**
  - g_2B é a 1ª geração com `evaluations` ≥ 26.000 no `log.csv`: **507** (TR) e **498** (TR0) [VERIFICADO].
  - As populações salvas até lá vão de g000 a g500 (TR) e de g000 a g490 (TR0).
- **Candidatos:**
  - todas as silhuetas distintas dos corpos **viáveis** dessas populações: **677** no TR (1.163 indivíduos) e **405** no TR0 (836 indivíduos);
  - o representante de cada silhueta é o indivíduo de maior `rawMean` (média bruta, em metros, nas pistas que ele viu); no empate, o de mais avaliações e depois o de menor id;
  - é a mesma ideia do `--dedupe-silhouette` da S3 do E2 ("maior nota registrada"); no modo pista, a nota registrada é um percentil, por isso uso o `rawMean`.
- **Estágio 1 (K = 1):**
  - TR na **pista 20** do banco;
  - TR0 na pista plana espelhada, avaliação exata (k = 0).
- **Estágio 2:** os 15 melhores do estágio 1.
  - TR nas **20 pistas do banco (0 a 19)**.
  - TR0 na pista plana com **k = 1 a 10** (S2-f).
  - Os 5 melhores pela média são "os 5 melhores de silhuetas distintas".
- **Desvio 1, declarado.** A régua diz "estágio 1 na pista 0 do banco"; usei a pista 20, de fora do estágio 2, como o piloto de ida-ou-não fez (pista 10 e depois 0 a 9).
  - **Motivo:** com a pista 0 nos dois estágios, a sorte que escolheu o corpo entra na média e infla o TR na verificação de manipulação.
  - O efeito é real nos dados: o 1º do estágio 1 (id 9533, 6,16 m) cai para **1,28 m** no banco; o 2º (13375, 4,51 m) cai para **1,00 m** [VERIFICADO: `TR_estagio1.csv` e `TR_estagio2.csv`].
- **Desvio 2, declarado.** Pelo mesmo motivo, as réplicas na plana são k = 1 a 10, sem a exata k = 0, que serviu para escolher no TR0.
- **Os 5 de cada braço também foram simulados:**
  - no banco do outro braço: TR0 no banco com a TrackSpec calibrada espelhada, que é a do `config.txt` do TR [VERIFICADO: `terreno_cpu spec`];
  - na plana do outro braço: TR na pista plana espelhada da rodada, cujo `config.txt` só difere do TR0 em `name` e `trackFlat` [VERIFICADO: `diff`];
  - no banco com `wallFrictionScale = 0,5` (S7), nos dois braços.
- **Custo:**
  - 1.882 simulações (TR 1.127, TR0 755) em **1 h 53 min** de relógio e 3,6 h de CPU, com a GPU ocupada pelas sementes 13 e 14 [VERIFICADO: `runs/terreno_analise/s12_tempo.txt`];
  - mais 150 simulações para o site e para o recordista.

---

## 2. Tabela da régua (descritiva; n = 1 por braço por semente)

Gerada por `python3 analysis/terreno_campanha.py relatorio --sementes 12`. Os números das colunas s13 e s14 entram com `--sementes 12 13 14`.

**Corte e candidatos**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| g_2B (corte) | 507 | 498 | | | | |
| indivíduos / silhuetas viáveis até o corte | 1163 / 677 | 836 / 405 | | | | |

**Manipulação e matriz 2 × 2**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| **manipulação**: média dos 5 no banco (20 pistas) [m] | **3,273** | **1,362** | | | | |
| D = TR − TR0 no banco [m] | **+1,911** | | | | | |
| matriz 2 × 2: média dos 5 na pista plana (K = 10) [m] | 3,509 | 16,774 | | | | |

**Forma (primária e secundárias)**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| **PRIMÁRIA**: ramificação (mediana dos 5) | **0,324** | **0,476** | | | | |
| ramificação, mediana de todas as silhuetas até o corte | 0,240 | 0,261 | | | | |
| S1: pés no chão na plana (mediana dos 5) | 1,43 | 6,64 | | | | |
| S2: altura ÷ comprimento (mediana dos 5) | 1,00 | 1,00 | | | | |
| S4: famílias de silhueta (r = 50) até o corte | 120 | 71 | | | | |

**Composição e energia (S3)**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| voxels (mediana dos 5) | 216 | 225 | | | | |
| fração de músculo (mediana dos 5) | 0,43 | 0,21 | | | | |
| fração de osso (mediana dos 5) | 0,43 | 0,00 | | | | |
| energia de manutenção (mediana dos 5) | 0,1533 | 0,1093 | | | | |
| voxels / músculo / osso, medianas de todas as silhuetas | 143 / 0,09 / 0,86 | 245 / 0,16 / 0,00 | | | | |
| energia, mediana de todas as silhuetas | 0,0435 | 0,1422 | | | | |

**Obstáculos e robustez**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| S7: banco com parede × 0,5 ÷ banco (mediana dos 5) | 0,85 | 1,13 | | | | |
| obstáculos vencidos por pista do banco (média dos 5) | 1,71 | 0,09 | | | | |
| maior degrau vencido no banco [cm] (máx. dos 5) | 12,6 | 11,4 | | | | |
| maior cerca vencida no banco [cm] (máx. dos 5) | 12,1 | 8,0 | | | | |
| razão de generalização banco ÷ média bruta do treino (mediana dos 5) | 0,86 | 0,08* | | | | |

**Inválidas no treino e na análise**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| treino: inválidas até o corte (GPU float) | 2,35% (611) | 0,99% (257) | | | | |
| treino: voxel invertido / NaN / explosão / CM / outro | 610 / 0 / 1 / 0 / 0 | 257 / 0 / 0 / 0 / 0 | | | | |
| treino: corpos inviáveis gerados (`inv_sem_corpo`) | **432** | **3** | | | | |
| treino: picos > 25 m/s | 7,6% | 3,8% | | | | |
| análise CPU: inválidas / simulações | 55 / 1127 | 2 / 755 | | | | |

**Operadores e recordes**

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| genocídios até o corte | 7 | 4 | | | | |
| fração das gerações com a mutação variável no teto (4,0) | 0,57 | 0,37 | | | | |
| recorde de validação no corte (GPU float, 5 pistas) [m] | 9,27 | 19,56 | | | | |

\* No TR0, o "treino" foi na pista plana, então a razão compara mundos diferentes. Só tem sentido no TR.

**Fontes** (todas [VERIFICADO]):
- `runs/terreno_analise/s12/*.csv` e `resumo.json`;
- o `log.csv` de cada rodada, na linha g_2B, para as inválidas do treino, os genocídios e a mutação;
- o `audit.csv`, para os recordes.

**`inv_sem_corpo`:** contador acumulado do treino, na linha do corte do `log.csv`.

**Os 5 de cada braço** (id, população de origem; banco / plana em m; ramificação; voxels; músculo / osso; inválidas no banco):

| | TR_s12 | TR0_s12 |
|---|---|---|
| 1 | 5715 (g220): 4,22 / 2,04; 0,379; 224 vox; 0,12 / 0,43; 1/20 | 13024 (g480): 1,35 / 17,53; 0,485; 225; 0,21 / 0; 0/20 |
| 2 | 8962 (g330): 3,07 / 5,31; 0,218; 133; 0,17 / 0,83; 0/20 | 12754 (g490): 1,39 / 17,01; 0,463; 249; 0,22 / 0; 0/20 |
| 3 | 12162 (g450): 3,06 / 2,84; 0,207; 178; 0,89 / 0,05; **6/20** | 12862 (g480): 1,32 / 16,92; 0,476; 243; 0,21 / 0; 0/20 |
| 4 | 7629 (g280): 3,04 / 2,53; 0,352; 276; 0,43 / 0,51; 0/20 | 13156 (g490): 1,37 / 16,70; 0,374; 206; 0,26 / 0; 0/20 |
| 5 | 2179 (g80): 2,98 / 4,83; 0,324; 216; 0,76 / 0,24; 0/20 | 12221 (g490): 1,38 / 15,71; 0,494; 221; 0,19 / 0; 0/20 |

**Evolução da média bruta** (blocos de 50 gerações; cada célula traz "melhor da geração / mediana da população"):
- "melhor da geração" é a média do `best_raw_mean` (GPU float, com a maldição do vencedor);
- "mediana da população" é a média da mediana do `raw_mean` do `lineage.csv`;
- [VERIFICADO: `log.csv` e `lineage.csv`].

| gerações | TR | TR0 |
|---|---|---|
| 0–49 | 3,04 / 1,04 | 8,60 / 3,35 |
| 50–99 | 3,17 / 1,28 | 11,47 / 7,57 |
| 100–149 | 2,83 / 1,22 | 12,72 / 6,45 |
| 150–199 | 4,22 / 1,43 | 14,50 / 10,39 |
| 200–249 | 5,98 / 1,67 | 15,09 / 10,13 |
| 250–299 | 3,43 / 1,59 | 15,11 / 9,26 |
| 300–349 | 3,98 / **1,03** | 16,27 / 12,82 |
| 350–399 | 3,34 / 1,33 | 16,35 / 11,99 |
| 400–449 | 3,11 / 1,47 | 16,38 / 8,37 |
| 450–499 | 3,58 / 1,69 | 18,95 / 11,36 |
| 500–539 | 3,54 / 1,72 | 19,80 / 10,06 |

Recordes aceitos: TR 10, o último na geração 227 (id 6174, 9,27 m); TR0 40, o último na geração 510 (19,87 m).

---

## 3. Leitura descritiva (semente 12; nada aqui é "efeito")

1. **O treino na pista funcionou como treino.**
   - Os 5 do TR vencem 1,7 obstáculo por pista inédita; os do TR0, 0,09.
   - O TR0 anda até o 1º obstáculo (que fica a 1,5 m da largada) e para: a média de 1,36 m no banco é, na prática, "a distância até o 1º obstáculo".
   - No piloto (semente 11, geração 99, 10 pistas), a diferença era de só 0,2 m (1,76 × 1,56). Em 2B, na semente 12, ela abriu para 1,9 m.
   - A comparação entre piloto e campanha mistura semente, duração e procedimento (10 contra 20 pistas): é uma pista, não uma medida [INFERÊNCIA].
2. **A especialização é cruzada e forte.**
   - O TR0 anda 4,8 vezes mais que o TR no plano.
   - O TR anda 2,4 vezes mais que o TR0 nos obstáculos.
   - O TR anda quase o mesmo no plano (3,5 m) e nos obstáculos (3,3 m): os bichos dele são **lentos em qualquer chão**, mas não param no obstáculo.
3. **A forma não foi na direção da hipótese.**
   - A ramificação dos 5 do TR é **menor** (0,32 contra 0,48).
   - Na população toda, os dois braços ficam perto (0,24 contra 0,26).
   - Os 5 do TR são "placas": 10 de comprimento, 7 a 10 de altura e 3 a 6 de espessura.
   - Os do TR0 ocupam a grade toda (4 dos 5 têm caixa de 10 × 10 × 10; o outro, 10 × 10 × 8). Nas projeções dos 2 primeiros, o perfil é em "L" ou em escada. É isso que eleva a "ramificação" deles (§4, A2).
   - Se as sementes 13 e 14 repetirem esse quadro, a descrição honesta será a leitura (d) da régua sem o teste: "nesta configuração o terreno não produziu corpos mais ramificados".
4. **O sinal mais claro é o material.**
   - O TR encheu a população de osso: em 78% das silhuetas, o osso é pelo menos metade do corpo.
   - A energia mediana por silhueta é 0,044 no TR e 0,142 no TR0.
   - Isso é o que a régua previa como **mecanismo alternativo** (S3): se a nota na pista discrimina pouco, o objetivo de energia do AFPO (o osso custa 0,2; o músculo, 1) passa a mandar. O resultado é uma população barata, que quase não anda (a mediana do estágio 1 do TR é 1,00 m).
   - Ou seja, o "efeito do terreno" sobre o corpo pode ser, em boa parte, **efeito do objetivo de energia, quando a nota fica ruidosa** [INFERÊNCIA; a régua não tem o braço que separaria isso, que seria o TR sem custo de material].
   - Os 5 melhores do TR, ao contrário da população, têm bastante músculo (mediana de 43%).
5. **Robustez à parede (S7): 0,85.** O desempenho no banco cai 15% com a parede menos aderente, longe do limiar de 0,5 da régua. Por esse critério, a habilidade do TR **não** depende de "agarrar" a parede. O 5715 até melhora com a parede lisa (4,22 → 5,06 m).
6. **A evolução do TR estagna.**
   - A mediana da população fica entre 1,0 e 1,7 m em todos os blocos de 50 gerações, sem tendência clara.
   - O recorde de validação não muda desde a geração 227.
   - O TR0 sobe de 3,4 para ~8 a 13 m (mediana) e de 8,6 para 19,8 m (melhor).
   - O pior bloco do TR (300–349, mediana de 1,03) coincide com a invasão de corpos mortos (A1).
7. **Caos.** Na plana, os corpos do TR são muito sensíveis a uma perturbação de 10⁻⁸ na frequência: o 5715 vai de 0,16 a 4,40 m (média 2,04, desvio 1,65). Os do TR0 são estáveis: 14,4 a 18,7 m, com desvio de 0,4 a 1,3 m [VERIFICADO: `TR_plana.csv` e `TR0_estagio2.csv`].

---

## 4. Achados de auditoria (do mais grave ao menos grave)

### A1. ALTO — Corpos inviáveis sobrevivem no Pareto porque têm energia 0 (só no TR)

- **O que é:**
  - No AFPO, o objetivo "distância" de um corpo morto vale −1 (`objOf`, `core/evo/neat.cpp:667-669`).
  - A energia dele, porém, continua sendo `energyOf`, que dá **0** para 0 voxels (`neat.cpp:572-578`; o corpo abaixo do piso sai vazio da expressão).
  - Nenhum corpo vivo tem energia 0, então **nenhum vivo domina um morto**.
  - Entre mortos da mesma idade (uma síntese inviável e as mutações de ritmo dela, que continuam mortas), ninguém domina ninguém: vários sobrevivem juntos.
- **Evidência** [VERIFICADO: populações salvas e `log.csv`]:
  - No TR_s12, 38 dos 1.350 lugares das populações salvas estão ocupados por mortos (0 voxels, energia 0, quase todos de origem "síntese" ou "mutação (ritmo)").
  - O pico é na geração 340, com **15 de 25**. Outras 10 populações têm de 1 a 4 (gerações 130, 160, 300 a 330, 350 a 370 e 530).
  - No TR0_s12: **0**.
  - Corpos inviáveis gerados até o corte (`inv_sem_corpo`): TR **432** × TR0 **3**.
- **Por que só no TR** [INFERÊNCIA]: a população do TR é de corpos pequenos, perto do piso (100 voxels), e com pouco músculo. O consenso da síntese cai abaixo do piso ou sem músculo com facilidade.
- **Impacto:**
  - Na semente 12, o TR teve, em algumas janelas, uma população efetiva bem menor que a do TR0. Isso é uma diferença entre os braços que não estava no desenho.
  - Não invalida a análise (os mortos ficam fora dos candidatos; ver o filtro em `terreno_campanha.py`), mas é uma ressalva obrigatória a qualquer comparação TR × TR0.
  - O efeito não é medido: não sei quanto ele custou ao TR.
- **Recomendação:**
  - **Não** mexer agora: as sementes 13 e 14 usam o mesmo executável congelado. Mudar no meio quebra a comparabilidade entre as 3 sementes.
  - Depois da campanha, um morto deve receber a pior energia possível (ou sair do Pareto). É uma linha no `objOf`, mais um teste e o portão de identidade, que não deve mudar porque o portão é Legacy.
  - Custo: ~1 h. Risco: baixo.
  - Registrar no DIARIO como limitação do experimento.

### A2. MÉDIO — A métrica primária não mede "pernas"

- **O que é:**
  - Ramificação = 1 − V/V_casco mede **concavidade**.
  - Os 5 do TR0 ocupam 10 × 10 × 10, com perfil em "L" ou em escada nas projeções lateral e de cima. Por isso têm ramificação alta sem ter nada parecido com membros [INFERÊNCIA: projeções feitas a partir de `ocupacao_hex`; não vi os bichos andando].
  - "Pés no chão" de 6,6 no TR0 também não são pés: com corpos moles e o ritmo ondulando, a base forma várias manchas de contato separadas [INFERÊNCIA].
- **Impacto:** se as 3 sementes repetirem 0,32 × 0,48, a frase "o terreno produziu menos ramificação" é verdadeira para a métrica e enganosa para a pergunta ("tem pernas?").
- **Recomendação:**
  - Antes de qualquer frase sobre forma: a nota cega "parece bicho?" (S5) e retratos dos 5 de cada braço lado a lado.
  - Custo: 1 a 2 h de pessoa. A ferramenta de retrato já existe no site (`shared/miniatura.js`).

### A3. MÉDIO — Os desvios da régua (estágio 1 na pista 20; plana k = 1 a 10)

- Já estão declarados na §1.3 e no cabeçalho do script.
- A justificativa vem dos dados: os dois melhores do estágio 1 do TR perdem 79% e 78% no banco.
- Se quiser a régua literal, troque `PISTA_ESTAGIO1 = 0` e `K_PLANA = (0, 9)` no script. Custa ~2 h de CPU por semente e não deve mudar a direção [INFERÊNCIA].

### A4. MÉDIO — As populações salvas a cada 10 gerações não guardam o melhor bicho do TR

- **O que é:** o recordista do TR (id 6174, geração 227, recorde de validação de 9,27 m) não aparece em nenhuma população salva.
- **Evidência:** em CPU double, nas mesmas 20 pistas do banco, ele anda **6,91 m**, sem inválidas e vencendo 4,1 obstáculos por pista. O 1º dos 5 da régua anda 4,22 m [VERIFICADO: `rec6174_banco.csv`].
- **Por que a primária não muda:** a silhueta dele (`cbc4a5fe…`) é a mesma do 5715, o 1º da régua. A ramificação, que só depende da silhueta, é a mesma.
- **O que muda:** a verificação de manipulação está **conservadora** (com ele, D aumentaria).
- **Recomendação:**
  - manter a régua (ela fala em "populações salvas");
  - relatar o recordista numa linha descritiva, como aqui;
  - no futuro, `--save-pop-at` mais denso ou salvar também os recordistas.

### A5. BAIXO-MÉDIO — Inválidas no TR acima da meta, inclusive em CPU double

- **No treino** (GPU float): 2,35%, contra a meta de < 2%. Quase tudo é voxel invertido (610 de 611).
- **Na análise** (CPU): 55 de 1.127 (4,9%), sendo 52 voxel invertido, **2 NaN** e 1 explosão numérica [VERIFICADO: CSVs].
  - Um NaN em double é falha do solver, não do detector. O caso do estágio 1 é o id 292, na pista 20.
  - Vale guardar os ids para os bloopers e para um teste.
- **O id 12162**, o 3º do TR, é frágil: 6 inválidas em 20 pistas e 3 em 10 na plana. Ficou fora da escolha do site.

### A6. BAIXO — O recorde de validação superestima

| | recorde (GPU float, 5 pistas) | CPU double |
|---|---|---|
| TR | 9,27 m | 6,91 m (20 pistas inéditas), −25% |
| TR0 (id 12754) | 19,56 m | 17,01 m (K = 10 na plana), −13% |

- É a maldição do vencedor de sempre.
- **O site não deve mostrar 9,27 m como "a nota" do TR.** Por isso troquei a regra "recorde" do manifesto pela lista (§6).

### A7. BAIXO — Texto do site errado para os bichos do terreno

- Na prova "pista com obstáculos", a legenda diz "Estes campeões foram treinados na planície" (`web/corrida/corrida.js:195`). Com a pré-seleção "Terreno", isso é falso para metade dos bichos.
- **Não alterei.** É uma frase condicional ao preset (custo: minutos).

---

## 5. Em linguagem simples (para o Felipe e para a apresentação)

- **A pergunta:** se um bicho evolui numa pista cheia de degraus, cercas e buracos, ele ganha pernas?
- **O experimento:** a mesma evolução, com o mesmo programa e o mesmo número de tentativas, duas vezes. Uma na pista com obstáculos (TR) e outra numa pista lisa (TR0). Depois, os 5 melhores de cada uma correm em 20 pistas que nenhum deles viu.
- **O que aconteceu (uma semente só):**
  - Os bichos da pista com obstáculos **aprenderam obstáculos**: andam 3,3 m nas pistas novas e passam, em média, quase 2 obstáculos.
  - Os bichos da pista lisa andam 1,4 m e **param no primeiro obstáculo**.
  - Na pista lisa a história se inverte: os da pista lisa andam **16,8 m** em 20 segundos, e os dos obstáculos só 3,5 m.
  - Cada um ficou bom no seu mundo e ruim no do outro: é a especialização.
- **Pernas? Não.**
  - Os bichos dos obstáculos viraram **placas duras de osso**: lentas, mas que não quebram nem atolam no obstáculo.
  - Os da pista lisa são blocos moles em forma de "L", rápidos.
  - O número que media "pernas" (a ramificação) deu até maior para os da pista lisa, porque o "L" conta como forma recortada.
- **Por que tanto osso?** O algoritmo também premia gastar pouca energia, e o osso é barato. Na pista com obstáculos, a nota é muito "sorteada" (cada geração tem uma pista diferente), e o critério barato passa a mandar. Esta é a explicação mais provável, mas não foi testada.
- **Um defeito que achamos:** o algoritmo deixava sobreviver bichos "mortos" (sem corpo), porque eles gastam energia zero. Isso aconteceu quase só na pista com obstáculos. Vamos corrigir depois da campanha, para não misturar versões.
- **Frase para o slide:** "Treinar em obstáculos ensinou a passar obstáculos, mas não criou pernas: o terreno mudou o material (mais osso), não a forma. Uma semente; mais duas a caminho."

---

## 6. Bichos para o site

- **Regra:**
  - **TR:** entre os 5 da régua, os que não são frágeis (≤ 10% de inválidas no banco e na plana), ordenados pela média no banco. Mais o **recordista** 6174, medido do mesmo jeito em CPU double e declarado como "fora das populações salvas".
  - **TR0:** os 3 melhores na plana entre os 5 da régua.
  - O 5715 (o 1º da régua) ficou de fora para não repetir a silhueta do 6174.
- **Pista sugerida: 5** (calibrada, espelhada).
  - **Regra declarada (editorial):** entre as pistas 1 a 20 que o WASM gera, é a que tem a diferença entre as médias TR − TR0 destes 6 bichos mais próxima da **mediana** das 20 (2,76 m; a pista 5 dá 2,68 m), sem desclassificados.
  - **Não** é a pista mais favorável ao TR: a 15 daria 5,87 m.
  - Tabela completa em `runs/terreno_analise/s12_site.txt` e em `rec6174_site_pistas.csv`.

| braço | rodada | id | origem (geração) | banco, 20 pistas [m] | plana, K = 10 [m] | pista 5 [m] | voxels |
|---|---|---|---|---|---|---|---|
| TR | TR_s12 | **6174** | best.jsonl (227), recordista | 6,909 | 8,895 | 6,781 | 224 |
| TR | TR_s12 | **8962** | population_g330 | 3,067 | 5,305 | 3,649 | 133 |
| TR | TR_s12 | **7629** | population_g280 | 3,042 | 2,526 | 1,947 | 276 |
| TR0 | TR0_s12 | **13024** | population_g480 | 1,348 | 17,527 | 1,469 | 225 |
| TR0 | TR0_s12 | **12754** | population_g490 | 1,388 | 17,008 | 1,481 | 249 |
| TR0 | TR0_s12 | **12862** | population_g480 | 1,324 | 16,918 | 1,393 | 243 |

Todos [VERIFICADO: CSVs de `runs/terreno_analise/s12/`; a pista 5 também pelo WASM].

**O que mudei para isso funcionar:**
- `experiments/site_campeoes_terreno.json`: os grupos passaram de `"fonte": "recorde"` (um por rodada, e o recorde é inflado, ver A6) para `"fonte": "lista"`, com os 6 bichos, as notas e a fonte de cada uma. A `pista_sugerida` ficou em 5.
- `analysis/exportar_site.py`: modo `"lista"` (vários bichos por rodada; a chave é `rodada_idN`, que é única).
  - Compatível com o resto: o `web/data/campeoes.json` regenerado sai **byte a byte igual** ao versionado [VERIFICADO: `cmp`].
- `web/corrida/corrida.js:74`: `noteOf` cai para `nota_banco` quando não há `nota_n0` nem `nota_validacao`. Sem isso, o seletor mostraria "0,00 m".
- **Não gerei** o `web/data/campeoes_terreno.json` (só um arquivo de teste fora do repositório).
  - Comando: `python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_terreno.json --saida web/data/campeoes_terreno.json`.
  - Fica a seu critério gerar agora ou depois das sementes 13 e 14.

---

## 7. Sementes 13 e 14 e a tabela final

1. Quando `runs/TR_s13/population.jsonl` e `runs/TR0_s13/population.jsonl` existirem:

   ```
   nohup experiments/terreno_analise.sh 13 3 > runs/terreno_analise_s13.out 2>&1 &
   ```

   - ~2 h com a GPU ocupada; menos com a máquina livre.
   - O script se recusa a rodar se a rodada não terminou ou se o md5 do congelado mudou.
2. O mesmo para a semente 14.
3. A tabela final:

   ```
   python3 analysis/terreno_campanha.py relatorio --sementes 12 13 14 --json runs/terreno_analise/resumo_12_14.json
   ```

   - Copie as colunas nesta §2.
4. Os bichos do site:

   ```
   nice -n 10 python3 analysis/terreno_campanha.py site --semente 13
   ```

   - O mesmo para a 14.
   - Acrescente os bichos ao manifesto com a mesma regra.
   - A `pista_sugerida` deve ser recalculada sobre o conjunto final.
5. **Leitura com 3 sementes** (declarada agora, antes dos dados):
   - relatar, por medida, **em quantas das 3 sementes TR > TR0**, mais as diferenças por semente;
   - **sem p-valor**: com n = 3 nenhum teste exato chega a 0,05 (§0);
   - "3 de 3" é um padrão consistente, não um efeito demonstrado.

---

## 8. Perguntas abertas

1. **Felipe:** a pergunta da apresentação continua sendo "o terreno cria pernas?". A semente 12 diz "não; cria osso". Isso já é uma boa história, e honesta.
   - Para testar o mecanismo (energia × terreno), o braço que falta é o **TR sem custo de material**.
   - Vale 1 rodada (~7 h de GPU) depois das sementes 13 e 14?
2. **Orquestrador:** corrigir o A1 (morto com energia 0) só depois da campanha, de acordo? E registrar no DIARIO como limitação?
3. **Felipe:** a nota S5 ("parece bicho?") entra antes de dezembro?
   - Ela é a única medida que responde "pernas" de verdade; a ramificação não responde (A2).
4. **Orquestrador:** o site deve mostrar o recordista 6174, que está fora da régua, mas é o bicho mais impressionante do TR? Eu incluí, com a origem declarada.
5. **Felipe:** o TR é lento em qualquer chão (3,5 m no plano). Para uma "corrida com obstáculos" vistosa no site, talvez valha uma pista mais fácil só para a demonstração.
   - Seria uma escolha editorial e declarada, sem mexer no experimento.


## Apêndice (27/11): saída bruta da análise automática das sementes 12, 13 e 14

> Copiada sem edição de `runs/terreno_analise_seguinte.out` (gerada em 26/11, 19:08, por `analysis/terreno_campanha.py relatorio --sementes 12 13 14`). A leitura conjunta das 3 sementes ainda não foi auditada (o Auditor foi interrompido); a leitura preliminar está no DIARIO de 27/11.

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| g_2B (corte) | 507 | 498 | 508 | 501 | 536 | 501 |
| indivíduos / silhuetas até o corte | 1163 / 677 | 836 / 405 | 1174 / 674 | 893 / 526 | 1066 / 529 | 859 / 461 |
| **manipulação**: média no banco (20 pistas) dos 5 [m] | 3,273 | 1,362 | 3,978 | 6,317 | 3,371 | 1,254 |
|   média na pista plana (K = 10) dos 5 [m] | 3,509 | 16,774 | 6,195 | 26,413 | 6,594 | 16,875 |
| **PRIMÁRIA**: ramificação (mediana dos 5) | 0,324 | 0,476 | 0,110 | 0,284 | 0,118 | 0,319 |
|   ramificação, mediana de todas as silhuetas até o corte | 0,240 | 0,261 | 0,229 | 0,234 | 0,203 | 0,253 |
| S1 pés no chão na plana (mediana dos 5) | 1,43 | 6,64 | 5,24 | 1,06 | 1,79 | 2,91 |
| S2 altura ÷ comprimento (mediana dos 5) | 1,00 | 1,00 | 1,00 | 1,25 | 0,70 | 0,90 |
| S3 voxels (mediana dos 5) | 216 | 225 | 677 | 122 | 500 | 203 |
| S3 fração de músculo (mediana dos 5) | 0,43 | 0,21 | 0,82 | 1,00 | 0,87 | 0,23 |
| S3 fração de osso (mediana dos 5) | 0,43 | 0,00 | 0,00 | 0,00 | 0,08 | 0,00 |
| S3 energia de manutenção (mediana dos 5) | 0,1533 | 0,1093 | 0,5665 | 0,1220 | 0,4611 | 0,1040 |
| S3 voxels / músculo / osso, medianas de todas as silhuetas | 143 / 0,09 / 0,86 | 245 / 0,16 / 0,00 | 147 / 0,34 / 0,00 | 137 / 0,89 / 0,00 | 168 / 0,11 / 0,14 | 150 / 0,38 / 0,02 |
| S4 famílias de silhueta (r = 50) até o corte | 120 | 71 | 208 | 76 | 151 | 93 |
| S7 banco com parede × 0,5 ÷ banco (mediana dos 5) | 0,85 | 1,13 | 1,09 | 1,11 | 1,28 | 1,25 |
| obstáculos vencidos no banco (média dos 5) | 1,71 | 0,09 | 2,45 | 3,49 | 1,61 | 0,16 |
| maior degrau vencido no banco [cm] (máx. dos 5) | 12,6 | 11,4 | 12,6 | 15,5 | 11,8 | 10,5 |
| maior cerca vencida no banco [cm] (máx. dos 5) | 12,1 | 8,0 | 13,1 | 13,5 | 11,2 | 8,9 |
| razão de generalização banco ÷ treino (mediana dos 5) | 0,86 | 0,08 | 0,60 | 0,24 | 0,66 | 0,07 |
| treino: inválidas / simulações até o corte [%] | 2,35 | 0,99 | 1,95 | 3,22 | 3,04 | 0,74 |
| treino: inválidas por voxel invertido | 610 | 257 | 506 | 838 | 790 | 193 |
| treino: NaN / explosão / centro de massa / outro | 0 / 1 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 1 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 1 / 0 / 0 | 0 / 0 / 0 / 0 |
| treino: picos > 25 m/s [%] | 7,6 | 3,8 | 8,3 | 3,8 | 5,5 | 1,7 |
| análise CPU: inválidas / simulações | 55 / 1127 | 2 / 755 | 40 / 1124 | 26 / 876 | 18 / 979 | 4 / 811 |
| genocídios até o corte | 7 | 4 | 8 | 3 | 9 | 4 |
| fração das gerações com a mutação no teto (4,0) | 0,57 | 0,37 | 0,61 | 0,32 | 0,64 | 0,43 |
| recorde de validação no corte [m] (GPU float, 5 pistas) | 9,27 | 19,56 | 6,87 | 29,30 | 6,79 | 20,17 |

semente 12: D (manipulação) = 1,911 m; primária TR 0,324 × TR0 0,476; matriz: TR banco 3,273 plana 3,509; TR0 banco 1,362 plana 16,774
  TR os 5: id 5715 (pop g220): banco 4,220, plana 2,041, ramif 0,379, 224 vox, músc 0,12, osso 0,43, pés 1,53, parede05 5,063, treino 6,976 (n 11), inv banco 1/20, inv plana 0/10; id 8962 (pop g330): banco 3,066, plana 5,305, ramif 0,218, 133 vox, músc 0,17, osso 0,83, pés 1,31, parede05 2,236, treino 3,385 (n 2), inv banco 0/20, inv plana 0/10; id 12162 (pop g450): banco 3,058, plana 2,841, ramif 0,207, 178 vox, músc 0,89, osso 0,05, pés 0,45, parede05 1,816, treino 6,684 (n 5), inv banco 6/20, inv plana 3/10; id 7629 (pop g280): banco 3,042, plana 2,525, ramif 0,352, 276 vox, músc 0,43, osso 0,51, pés 1,43, parede05 2,579, treino 2,594 (n 1), inv banco 0/20, inv plana 0/10; id 2179 (pop g80): banco 2,981, plana 4,832, ramif 0,324, 216 vox, músc 0,76, osso 0,24, pés 3,21, parede05 3,477, treino 3,472 (n 1), inv banco 0/20, inv plana 0/10
  TR motivos CPU: {'voxel invertido': 52, 'NaN/inf na simulação': 2, 'explosão numérica': 1}; estágio 1: mediana 1,000 m, inválidas 24/677
  TR evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):
    0–49: 3,04 / 1,04 · 50–99: 3,17 / 1,28 · 100–149: 2,83 / 1,22 · 150–199: 4,22 / 1,43 · 200–249: 5,98 / 1,67 · 250–299: 3,43 / 1,59 · 300–349: 3,98 / 1,03 · 350–399: 3,34 / 1,33 · 400–449: 3,11 / 1,47 · 450–499: 3,58 / 1,69 · 500–539: 3,54 / 1,72
  TR recordes aceitos: 10; no corte 9,267 (id 6174); final 9,267
  TR0 os 5: id 13024 (pop g480): banco 1,348, plana 17,527, ramif 0,485, 225 vox, músc 0,21, osso 0,00, pés 6,60, parede05 1,394, treino 16,272 (n 2), inv banco 0/20, inv plana 0/10; id 12754 (pop g490): banco 1,388, plana 17,008, ramif 0,463, 249 vox, músc 0,22, osso 0,00, pés 7,11, parede05 1,970, treino 19,562 (n 22), inv banco 0/20, inv plana 0/10; id 12862 (pop g480): banco 1,324, plana 16,918, ramif 0,476, 243 vox, músc 0,21, osso 0,00, pés 7,38, parede05 1,345, treino 17,787 (n 8), inv banco 0/20, inv plana 0/10; id 13156 (pop g490): banco 1,370, plana 16,702, ramif 0,374, 206 vox, músc 0,26, osso 0,00, pés 6,31, parede05 1,547, treino 18,183 (n 7), inv banco 0/20, inv plana 0/10; id 12221 (pop g490): banco 1,381, plana 15,714, ramif 0,494, 221 vox, músc 0,19, osso 0,00, pés 6,64, parede05 1,686, treino 16,342 (n 42), inv banco 0/20, inv plana 0/10
  TR0 motivos CPU: {'voxel invertido': 2}; estágio 1: mediana 5,079 m, inválidas 2/405
  TR0 evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):
    0–49: 8,60 / 3,35 · 50–99: 11,47 / 7,57 · 100–149: 12,72 / 6,45 · 150–199: 14,50 / 10,39 · 200–249: 15,09 / 10,13 · 250–299: 15,11 / 9,26 · 300–349: 16,27 / 12,82 · 350–399: 16,35 / 11,99 · 400–449: 16,38 / 8,37 · 450–499: 18,95 / 11,36 · 500–539: 19,80 / 10,06
  TR0 recordes aceitos: 40; no corte 19,562 (id 12754); final 19,874
semente 13: D (manipulação) = -2,339 m; primária TR 0,110 × TR0 0,284; matriz: TR banco 3,978 plana 6,195; TR0 banco 6,317 plana 26,413
  TR os 5: id 11986 (pop g440): banco 4,538, plana 8,996, ramif 0,143, 499 vox, músc 0,86, osso 0,09, pés 5,24, parede05 4,927, treino 7,615 (n 3), inv banco 2/20, inv plana 0/10; id 12297 (pop g450): banco 4,267, plana 8,888, ramif 0,110, 677 vox, músc 0,75, osso 0,00, pés 6,68, parede05 4,981, treino 7,158 (n 2), inv banco 3/20, inv plana 0/10; id 7173 (pop g270): banco 4,114, plana 6,051, ramif 0,000, 1000 vox, músc 0,63, osso 0,00, pés 0,94, parede05 5,174, treino 5,376 (n 9), inv banco 1/20, inv plana 0/10; id 12300 (pop g450): banco 3,571, plana 6,783, ramif 0,138, 406 vox, músc 0,83, osso 0,00, pés 2,58, parede05 3,348, treino 5,849 (n 2), inv banco 1/20, inv plana 0/10; id 12048 (pop g440): banco 3,402, plana 0,256, ramif 0,103, 696 vox, músc 0,82, osso 0,09, pés 7,28, parede05 2,951, treino 9,364 (n 1), inv banco 1/20, inv plana 0/10
  TR motivos CPU: {'voxel invertido': 34, 'NaN/inf na simulação': 4, 'explosão numérica': 2}; estágio 1: mediana 0,941 m, inválidas 12/674
  TR evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):
    0–49: 2,44 / 0,83 · 50–99: 3,17 / 0,97 · 100–149: 4,83 / 1,28 · 150–199: 3,90 / 1,27 · 200–249: 4,07 / 1,50 · 250–299: 4,60 / 1,64 · 300–349: 3,83 / 1,37 · 350–399: 3,11 / 1,21 · 400–449: 4,19 / 1,41 · 450–499: 4,96 / 1,39 · 500–539: 4,84 / 1,23
  TR recordes aceitos: 7; no corte 6,874 (id 12654); final 6,874
  TR0 os 5: id 12064 (pop g500): banco 7,123, plana 29,017, ramif 0,161, 236 vox, músc 0,89, osso 0,00, pés 1,35, parede05 4,816, treino 29,304 (n 56), inv banco 3/20, inv plana 0/10; id 13563 (pop g500): banco 7,770, plana 27,137, ramif 0,159, 242 vox, músc 0,88, osso 0,00, pés 1,39, parede05 8,295, treino 27,164 (n 1), inv banco 1/20, inv plana 0/10; id 13156 (pop g500): banco 4,821, plana 25,801, ramif 0,291, 120 vox, músc 1,00, osso 0,00, pés 1,04, parede05 6,411, treino 25,018 (n 16), inv banco 2/20, inv plana 0/10; id 12071 (pop g480): banco 6,488, plana 25,186, ramif 0,284, 122 vox, músc 1,00, osso 0,00, pés 1,06, parede05 7,227, treino 24,993 (n 36), inv banco 0/20, inv plana 0/10; id 11873 (pop g440): banco 5,384, plana 24,925, ramif 0,295, 120 vox, músc 1,00, osso 0,00, pés 0,88, parede05 6,896, treino 22,626 (n 3), inv banco 0/20, inv plana 0/10
  TR0 motivos CPU: {'voxel invertido': 26}; estágio 1: mediana 10,511 m, inválidas 9/526
  TR0 evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):
    0–49: 9,76 / 2,44 · 50–99: 14,08 / 10,07 · 100–149: 15,05 / 10,12 · 150–199: 15,98 / 8,66 · 200–249: 17,85 / 10,88 · 250–299: 21,99 / 13,81 · 300–349: 23,39 / 15,24 · 350–399: 24,60 / 16,26 · 400–449: 26,08 / 17,45 · 450–499: 29,30 / 17,46 · 500–539: 29,56 / 22,90
  TR0 recordes aceitos: 38; no corte 29,304 (id 12064); final 29,578
semente 14: D (manipulação) = 2,117 m; primária TR 0,118 × TR0 0,319; matriz: TR banco 3,371 plana 6,594; TR0 banco 1,254 plana 16,875
  TR os 5: id 14494 (pop g530): banco 3,917, plana 8,033, ramif 0,110, 500 vox, músc 0,90, osso 0,09, pés 1,97, parede05 5,002, treino 5,901 (n 1), inv banco 0/20, inv plana 0/10; id 12858 (pop g470): banco 3,469, plana 6,828, ramif 0,171, 284 vox, músc 0,11, osso 0,00, pés 1,63, parede05 4,465, treino 4,799 (n 1), inv banco 0/20, inv plana 0/10; id 14474 (pop g530): banco 3,320, plana 6,304, ramif 0,118, 549 vox, músc 0,87, osso 0,13, pés 1,93, parede05 3,937, treino 3,687 (n 2), inv banco 0/20, inv plana 0/10; id 13659 (pop g500): banco 3,243, plana 7,955, ramif 0,101, 510 vox, músc 0,92, osso 0,08, pés 1,79, parede05 4,160, treino 5,232 (n 1), inv banco 0/20, inv plana 0/10; id 12019 (pop g440): banco 2,906, plana 3,850, ramif 0,322, 134 vox, músc 0,07, osso 0,00, pés 1,42, parede05 2,523, treino 4,579 (n 1), inv banco 0/20, inv plana 0/10
  TR motivos CPU: {'voxel invertido': 18}; estágio 1: mediana 0,993 m, inválidas 17/529
  TR evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):
    0–49: 2,79 / 0,99 · 50–99: 3,19 / 1,30 · 100–149: 2,83 / 0,92 · 150–199: 2,28 / 1,04 · 200–249: 2,86 / 1,34 · 250–299: 2,60 / 0,57 · 300–349: 2,99 / 0,75 · 350–399: 3,63 / 1,61 · 400–449: 4,43 / 1,56 · 450–499: 4,19 / 0,93 · 500–539: 4,70 / 1,58
  TR recordes aceitos: 9; no corte 6,786 (id 9771); final 6,786
  TR0 os 5: id 13038 (pop g500): banco 1,207, plana 20,030, ramif 0,284, 307 vox, músc 0,18, osso 0,00, pés 3,94, parede05 1,145, treino 20,166 (n 21), inv banco 0/20, inv plana 0/10; id 12925 (pop g500): banco 1,025, plana 17,943, ramif 0,210, 171 vox, músc 0,50, osso 0,00, pés 0,98, parede05 1,363, treino 18,421 (n 26), inv banco 0/20, inv plana 0/10; id 8365 (pop g500): banco 1,691, plana 17,267, ramif 0,343, 203 vox, músc 0,23, osso 0,00, pés 2,91, parede05 1,852, treino 17,295 (n 193), inv banco 0/20, inv plana 0/10; id 7912 (pop g300): banco 1,210, plana 14,725, ramif 0,337, 208 vox, músc 0,23, osso 0,00, pés 3,08, parede05 2,096, treino 16,637 (n 10), inv banco 0/20, inv plana 0/10; id 10230 (pop g400): banco 1,136, plana 14,409, ramif 0,319, 201 vox, músc 0,10, osso 0,00, pés 2,89, parede05 1,421, treino 13,472 (n 24), inv banco 0/20, inv plana 0/10
  TR0 motivos CPU: {'voxel invertido': 4}; estágio 1: mediana 4,212 m, inválidas 4/461
  TR0 evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):
    0–49: 8,21 / 3,30 · 50–99: 13,07 / 4,48 · 100–149: 14,96 / 7,03 · 150–199: 16,54 / 7,01 · 200–249: 17,04 / 5,82 · 250–299: 17,04 / 7,63 · 300–349: 17,35 / 10,58 · 350–399: 18,22 / 13,02 · 400–449: 18,39 / 6,85 · 450–499: 19,13 / 10,26 · 500–539: 20,17 / 9,50
  TR0 recordes aceitos: 30; no corte 20,166 (id 13038); final 20,166
