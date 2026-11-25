# Relatório: validação RE e experimento de forma SH_f8 (O Auditor, 2026-11-24)

> **Réguas** (escritas antes dos dados e aplicadas aqui sem mudança):
> - RE: `docs/AUDITORIA_VALIDACAO_RE_2026-11-22.md` §1 e a entrada do DIARIO "Régua da validação RE" (22/11).
> - SH_f8: a entrada do DIARIO "Régua do experimento de forma SH_f8 (escrita ANTES de lançar)" (22/11).
>
> **Rótulos:** **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. **Classes de teste:** PRIMÁRIA, SECUNDÁRIA, DESCRITIVA e EXPLORATÓRIA (esta última fora da régua).
>
> **Estatística:** Mann-Whitney exato bilateral (6 × 6, por enumeração das 924 divisões); δ de Cliff; Hodges-Lehmann (HL, braço tratado − controle) com IC de 95% por bootstrap percentil (10.000 reamostragens, semente 20261119).
>
> **Scripts versionados** (só leitura dos dados; nenhuma simulação):
> - `analysis/estat_comum.py`, `analysis/re_validacao.py`, `analysis/sh_forma.py`;
> - `analysis/forma_ocupacao.cpp`, que expressa os corpos das populações salvas para medir a casca, as paredes e as famílias;
> - `analysis/lg_distancias.py`, que trata da campanha longa.
>
> A reprodução está na §7.

---

## 0. Conclusões curtas

1. **RE: leitura (c) da régua.** A primária não deu diferença.
   - Inflação dos 5 melhores: RE 0,14 m contra LG 0,37 m (medianas); HL = −0,14 m [−0,81; +0,33], p = 0,39.
   - Não há perda demonstrada nem na distância (D_B: HL −0,79 m [−6,58; +4,21]) nem na diversidade (a SD foi até maior no RE: 13,6 contra 9,2, p = 0,13).
   - **O porquê** (a ação que a leitura (c) exige):
     - o mecanismo funciona como foi desenhado: 48% das simulações foram reavaliações, e a nota média se afasta da primeira;
     - mas **o problema que ele corrige quase não existia no ponto medido**: no controle, a inflação dos 5 melhores em g_B foi de 0,37 m (~1,5% da distância);
     - os "campeões-fantasma" apareceram em só 2 das 6 rodadas de controle.
   - **Isso é um erro de desenho da régua (meu)**, tratado na §2.5 como exploratório. Ali o RE encurta as "dinastias de fantasma": a maior sequência foi de 6 gerações no RE, contra 69 e 30 no controle. É só descritivo e não dá p.
2. **SH_f8: tratamento verificado e leitura FINAL "a queda só arredonda → descartar"** (D_B medida em 25/11; §3.4).
   - **Tratamento:** a queda tirou os corpos das paredes. A fração dos voxels na casca caiu de 0,56 para 0,07 (p = 0,002); os corpos que encostam nas duas paredes de algum eixo caíram de 100% para 2% (p = 0,009).
   - **Primária, ramificação:** 0,228 contra 0,211, com HL = +0,020 [−0,029; +0,132] e p = 0,59. **Igual.**
   - **A distância caiu pela régua (D_B, S2-f no B):** 12,5 m contra 24,6 m (medianas); U = 1, p = 0,0043, δ = −0,94, HL = −13,75 m [−19,10; −6,32]. **Perda demonstrada**: o IC está inteiro abaixo de 0. Os dois substitutos de 24/11 davam o mesmo (cerca de −13 m).
   - **A diversidade (SD) caiu:** 7,2 contra 9,2, p = 0,026, com o IC abaixo de 0.
3. **A régua do SH está fechada.** A D_B foi medida em 25/11 (`runs/SH_f8_s{12..17}/s2f_B_k10.csv`, 6 × 25, completos, as silhuetas = as da evolução). Só a nota subjetiva continua sem aplicar e, pela régua, não pode mudar a decisão.
4. **Para o terreno:**
   - **Reavaliação dos sobreviventes:** entra a reavaliação **pela pista** (já implementada na etapa 3). Ela se justifica pelo ambiente, que muda a cada geração, e não por este teste, que não mostrou perda nem ganho demonstrável. **Não entra** a perturbação de frequência por cima dela, e não se afirma no artigo que a reavaliação "corrige os fantasmas da GPU".
   - **Queda radial com k = 8: não entra.** Um k mais fraco seria um experimento novo, com régua própria (§4).
5. **Campanha longa:** está completa no próprio relatório, `docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md` §10.
   - O limiar chega a uma **mediana de 27,6 m** em 20 s; o melhor das 6 sementes faz **36,17 m**, estável (CV 0,000, n0 = 36,17 m, o número exato do site).
   - Da geração ~480 à 1.499, o ganho é de **+2,3 a +2,6 m (~9 a 11%)**, positivo nas 6 sementes. O provisório de K = 1 (+3,2 m, ~13%) superestimava o ganho.

---

## 1. Validade técnica (antes de qualquer número)

- **Configurações:** cada braço difere do controle **só** no tratamento.
  - RE: `reevalSurvivors=1`, `robustPerturb=freq` e `gens=260`;
  - SH: `centerFalloff=8.000` e `gens=500`;
  - os demais campos diferem só na proveniência (diff dos `config.txt`, semente 14).
  - O executável do SH e do RE é `3cd6e07f…`. O do controle é `922c2a63…`, e o portão ID2 provou a identidade com as opções desligadas (`runs/fase3_jobs.log`: "portão OK: experiments/portao_prefixo.sh ID2_lim_s6_g40 E2_lim_s6 40").
  - [VERIFICADO: `runs/*/config.txt`; `runs/fase3_jobs.log`]
- **Pareamento:**
  - a geração 0 do RE é idêntica à da LG_lim (o mesmo `log.csv` na linha 0 e a mesma `population_g000.jsonl`, conferidas nas sementes 12 e 15);
  - a do SH **não** é, porque a queda muda os corpos sorteados. A comparação do SH é, então, entre amostras independentes, como o teste supõe.
  - [VERIFICADO]
- **Cortes:**
  - todas as 6 RE chegaram a 12.999 avaliações (g_B = 250 a 252; a população usada é a g250);
  - SH: g_B = 475 a 477 (g470);
  - LG_lim: g_B = 477 a 480 (g470 ou g480).
  - Nenhuma rodada precisou ser refeita com `--gens 280`. [VERIFICADO: `log.csv`]
- **Os CSVs da reavaliação estão completos:**
  - 25 de 25 por rodada na S2-f e 15 de 15 no estágio 2 do S3;
  - nenhum id repetido e nenhum byte nulo.
  - [VERIFICADO: `analysis/lg_distancias.py`, bloco "Integridade", e a contagem por arquivo]
- **O corpo medido é o corpo que evoluiu:**
  - a ferramenta `forma_ocupacao.cpp` reexpressa os 25.550 genomas das populações até g_B das 24 rodadas;
  - a silhueta coincide com a do `lineage.csv` (escrita pela própria evolução na GPU) em **25.550 de 25.550**, e com a do `genese-reeval-f` em todos os ids em comum (no SH, 2.879 de 2.879);
  - logo, o reavaliador leu a queda de 8 (pelo `config.txt`) e simulou o mesmo corpo;
  - a expressão "sem a descida ao chão" que uso para a casca, quando descida depois, dá exatamente o corpo do `expressBody` (0 divergências).
  - [VERIFICADO]
- **As famílias de forma foram reimplementadas** (o `hamm_sl.cpp` de 22/11 se perdeu com o diretório temporário; a régua da campanha pedia que fosse para `analysis/`, e isso não tinha sido feito).
  - A reimplementação reproduz **exatamente** os números publicados: LG_lim em B, r = 10 → 5,88 e r = 50 → 2,17; LG_corr → 2,52 e 1,81 (RELATORIO_CAMPANHA_LONGA §4).
  - Regra: Hamming ≤ r, snapshots a cada 10 gerações na janela, bons = nota ≥ 50% da melhor.
  - [VERIFICADO]
- **Armadilha evitada (verificado nos dados):** no RE, a coluna `nota_registrada` do `s2f_B_k10.csv` é o campo `distance` da população, que é a **1ª avaliação**, e não a nota de seleção.
  - Exemplo: id 6326 da s14, 1ª = 23,34 m e média = 21,26 m.
  - A régua define "nota do algoritmo" = `fitness` da população (a média acumulada). O script lê a nota da população e junta pelo id.
  - Usar a coluna do CSV teria medido outra coisa.

---

## 2. Validação RE

### 2.1 PRIMÁRIA: inflação dos 5 melhores (nota do algoritmo − média S2-f)

| semente | 12 | 13 | 14 | 15 | 16 | 17 | mediana |
|---|---|---|---|---|---|---|---|
| RE_lim | 0,93 | −0,08 | 0,25 | 0,03 | 0,39 | 0,02 | **0,14** |
| LG_lim | 1,74 | 0,06 | 0,45 | 0,52 | 0,29 | 0,00 | **0,37** |

**U = 12, p = 0,394, δ = −0,33, HL = −0,14 m [−0,81; +0,33].** Não significativa; o IC inclui o zero. [VERIFICADO: `analysis/re_validacao.py`]

### 2.2 SECUNDÁRIAS

| Medida | RE (mediana) | LG (mediana) | U | p | HL [IC 95%] |
|---|---|---|---|---|---|
| S1: fração dos 5 com CV > 10% | 0,00 (1 em 30) | 0,00 (1 em 30) | 18 | 1,00 | 0,00 [−0,10; 0,00] |
| S2: D_B, maior média S2-f (m) | 23,90 | 24,56 | 14 | 0,59 | −0,79 [−6,58; +4,21] |
| S3: SD (filtro pela nota do algoritmo) | 13,57 | 9,20 | 8 | 0,13 | +3,47 [−1,68; +6,64] |
| S3: SD (sensibilidade com `first_fitness`) | 13,64 | 9,20 | 9 | 0,18 | +3,52 [−1,70; +6,66] |
| S3: famílias r = 10 | 8,10 | 5,88 | 13 | 0,48 | +2,35 [−2,42; +5,12] |
| S3: famílias r = 50 | 3,27 | 2,17 | 13 | 0,48 | +0,70 [−1,96; +1,99] |
| S4: mediana das 25 inflações (m) | 0,01 | 0,07 | 7 | 0,093 | −0,06 [−0,56; −0,003] |

- **D_B por semente:**
  - RE: 24,52 · **35,76** · 22,44 · 24,20 · 19,73 · 23,60;
  - LG: 23,29 · 23,16 · 24,19 · 27,67 · 24,93 · 34,33.
  - **Perda não demonstrada**, porque o IC inclui o zero. Mas o IC também admite uma perda de até 6,6 m: com n = 6, a não-inferioridade não é demonstrável, como a régua já dizia.
- **A SD não caiu; ficou até maior no RE.** Ressalva [INFERÊNCIA]: a janela de 6.500 a 12.999 avaliações corresponde às gerações ~125 a 250 no RE e ~240 a 477 na LG. Parte da diferença pode ser "fase mais jovem da evolução", e não efeito do mecanismo; o desenho por orçamento não separa as duas coisas.
- **A S4 está na direção esperada** e o IC do HL exclui o zero por pouco (p = 0,093). O efeito absoluto é minúsculo: 6 cm.

### 2.3 DESCRITIVAS (até g_B) [VERIFICADO: `log.csv`, `audit.csv`, `best.jsonl` + `confirmacao_cpu.csv`]

- **Fração das simulações que foram reavaliações:** 47,3 a 47,8%. **`mean_neval`** em g_B: 2,6 a 7,2. O nº de avaliações médio dos 5 melhores vai de 5 a 20.
- **O mecanismo age:** nos indivíduos com 5 ou mais avaliações, |média − 1ª| ÷ 1ª tem mediana de 0,2 a 1,6% e p90 de 4 a 10% por rodada.
- **Gerações em que o 1º da população tinha nota do algoritmo ≥ 1,5 × a nota da CPU** (K = 1, exata; é o que o `confirmar_cpu` mede):

| | s12 | s13 | s14 | s15 | s16 | s17 | total |
|---|---|---|---|---|---|---|---|
| RE | 0 | 0 | 2 | 1 | 1 | 11 | 15 de 1.508 (1,0%) |
| LG | 0 | 0 | 73 | 0 | 3 | 50 | 126 de 2.876 (4,4%) |

- **Maior sequência de gerações com o mesmo tipo de "fantasma" no topo:** RE 0 / 0 / 1 / 1 / 1 / 6; LG 0 / 0 / **69** / 0 / 3 / **30**.
- **Recordes** (soma das 6): RE com 169 aceitos e 83 rejeitados; LG com 189 aceitos e 101 rejeitados. **Genocídios:** RE de 1 a 2; LG de 2 a 5.

### 2.4 Leitura pela régua

- **A régua:**
  - (a) e (b) exigem "inflação menor (p ≤ 0,05)";
  - p = 0,39, então a leitura é a **(c): "não começar a campanha do terreno com esse mecanismo sem entender por quê (conferir `mean_neval`, a distribuição de |média − 1ª|, o caso id 8167)".**
- **O porquê, com a evidência:**
  1. **Não é defeito do mecanismo.** A `mean_neval` vai de 2,6 a 7,2, 48% das simulações foram reavaliações e as médias se afastam da 1ª nota (§2.3). [VERIFICADO]
  2. **Efeito de chão.** A inflação do controle no ponto medido já era pequena (mediana de 0,37 m em ~24 m). O caso id 8167 do E2 (21,05 → 1,75 m), que motivou o mecanismo, é raro: nas 6 LG_lim, só a s14 e a s17 tiveram fantasmas duradouros no topo (§2.3). [VERIFICADO]
  3. **O "top 5" contém recém-nascidos (nº de avaliações = 1)** nos dois braços: 4 dos 30 lugares no RE, como o id 6802 da s12, com 24,73 na GPU contra 20,78 na S2-f. A média acumulada não pode corrigir quem só foi avaliado uma vez. **É exatamente o que o mecanismo não promete corrigir.** [VERIFICADO]
- **Conclusão** [INFERÊNCIA]: o RE **não demonstrou** reduzir a inflação, e a régua, tal como escrita, **não tinha poder para demonstrar**. O resultado honesto é "efeito pequeno e indeterminado; nenhum custo demonstrado além da metade das gerações".

### 2.5 Sobre a régua (análise EXPLORATÓRIA; não muda a leitura acima)

- **Erro de desenho, meu:**
  - eu escolhi como primária uma medida tirada de **um** instantâneo por rodada (g_B), sobre um fenômeno **episódico** (dinastias de fantasma de dezenas de gerações em 2 de 6 rodadas);
  - e escolhi um "top 5" que inclui indivíduos com uma avaliação só.
  - Eu deveria ter estimado o efeito esperado a partir dos `confirmacao_cpu.csv` das LG, que já existiam em 22/11, antes de fixar o n.
- **Medidas que teriam olhado para o fenômeno certo:**
  - a fração das gerações com fantasma no topo: RE 0,004 contra LG 0,003 (medianas), p = 0,91, HL ≈ 0;
  - a duração da maior dinastia: RE ≤ 6 gerações contra 69 e 30 nas duas LG que tiveram dinastia.
- **Mesmo com a medida certa, n = 6 e um evento presente em 2 rodadas não dão um teste conclusivo.** Para o artigo, uma afirmação sobre o mecanismo exige mais sementes, um ambiente com mais caos ou a injeção controlada de fantasmas [INFERÊNCIA].

### 2.6 Medição exploratória que a régua previa e não foi feita

A régua previa, como EXPLORATÓRIA, a LG_lim na geração 250 (mesmo nº de gerações, metade das simulações). Ela exige a S2-f da g250 da LG_lim, que não existe. Comando (1.500 simulações, ~50 min com 2 threads livres):

```bash
nice -n 19 runs/bin_reeval/genese-reeval-f runs/LG_lim_s{12..17} --gens 250 --k 10 --perturb freq --out s2f_g250_k10.csv --threads 2
```

**Prioridade baixa.** Não muda a leitura (c).

---

## 3. Experimento de forma SH_f8

### 3.1 Verificação do tratamento (os bons dos snapshots da janela; média por rodada)

| Medida | SH_f8 (mediana) | LG_lim (mediana) | U | p | HL [IC 95%] |
|---|---|---|---|---|---|
| Casca, nas coordenadas da CPPN (antes da descida ao chão) | **0,074** | 0,559 | 0 | 0,0022 | −0,480 [−0,605; −0,366] |
| Casca depois da descida (sensibilidade) | 0,103 | 0,517 | 2 | 0,0087 | −0,415 [−0,538; −0,142] |
| Encosta nas 2 paredes de algum eixo | **0,019** | 1,000 | 2 | 0,0087 | −0,954 [−0,992; −0,305] |
| Enche a caixa nos 3 eixos (descritiva) | 0,000 | 0,001 | 10,5 | 0,18 | — |

- **O tratamento funcionou: SH_f8 < controle nas duas medidas.** [VERIFICADO]
- **Exceção:** na SH_f8_s15, 98% dos bons atravessam a grade de ponta a ponta num eixo. São corpos longos e finos (106 a 148 voxels), com a maior ramificação do experimento (0,38 a 0,43).
- **Definição usada para a casca:** medida antes da descida, porque a queda age nas coordenadas da CPPN e, depois da descida, todo corpo toca a camada y = 0. "Encosta nas duas paredes" é a mesma coisa antes e depois (= extensão N em algum eixo). **Declaro que esta operacionalização foi escolhida por mim agora; a régua não a especificava.** A versão "depois da descida" dá a mesma conclusão.

### 3.2 PRIMÁRIA: ramificação dos 5 melhores corpos distintos até g_B (S3 em dois estágios)

| semente | 12 | 13 | 14 | 15 | 16 | 17 | mediana |
|---|---|---|---|---|---|---|---|
| SH_f8 | 0,188 | 0,244 | 0,239 | 0,400 | 0,217 | 0,206 | **0,228** |
| LG_lim | 0,179 | 0,267 | 0,107 | 0,223 | 0,199 | 0,268 | **0,211** |

**U = 14, p = 0,59, δ = +0,22, HL = +0,020 [−0,029; +0,132].** Não significativa. O IC admite desde "nada" até "+0,13". **Leitura: ramificação igual.**

### 3.3 SECUNDÁRIAS

| Medida | SH_f8 | LG_lim | U | p | HL [IC 95%] |
|---|---|---|---|---|---|
| Famílias r = 50 (janela B) | 2,44 | 2,17 | 13,5 | 0,51 | +0,23 [−1,67; +1,46] |
| SD (janela B) | **7,17** | 9,20 | 4 | **0,026** | **−2,07 [−7,07; −0,53]** |
| Pés no chão (CPU) dos 5 melhores | 1,61 | 1,52 | 15 | 0,70 | −0,36 [−5,22; +0,84] |
| **D_B (S2-f no B), SECUNDÁRIA** | **12,51** | **24,56** | **1** | **0,0043** | **−13,75 [−19,10; −6,32]** |
| *Exploratória: mediana das 25 médias S2-f* | 3,30 | 18,93 | 0 | 0,0022 | −15,73 [−22,44; −9,64] |
| *Substituto 1: maior média K = 10 do S3 (15 melhores silhuetas até g_B)* | 12,76 | 24,43 | 1 | 0,0043 | −13,11 [−17,96; −6,36] |
| *Substituto 2: maior nota da GPU na população g_B* | 14,83 | 24,77 | 3 | 0,015 | −10,18 [−15,51; −5,25] |
| *Descritiva: média K = 10 dos 5 melhores* | 11,54 | 23,29 | 0 | 0,0022 | −13,19 [−18,37; −6,51] |

- **SD:** o SH tem menos silhuetas distintas entre os bons. **Perda de diversidade demonstrada** (o IC está inteiro abaixo de 0).
- **Famílias de 50 células:** iguais.
- **Pés:** iguais. A LG_lim_s16 é um caso à parte: corpos de ~525 voxels com 10 "pés", que enchem a caixa.
- **Exploratório:** os melhores do SH são caóticos em 2 rodadas.
  - CV > 10% em 4 dos 5 na s13 e em 5 dos 5 na s17;
  - no controle, 1 em 30.
  - Os corpos arredondados e pequenos andam pouco e de forma instável [INFERÊNCIA a partir dos CVs].

### 3.4 A D_B do SH_f8 (medida em 25/11; o texto abaixo do bloco de comando é o de 24/11, mantido como registro)

**Resultado** [VERIFICADO: `analysis/sh_forma.py`; arquivos com 25 linhas, 25 ids distintos e nenhum byte nulo em cada uma das 6 rodadas; população g470 nas 6; silhuetas iguais às do `lineage.csv` em 150 de 150].

| semente | 12 | 13 | 14 | 15 | 16 | 17 | mediana |
|---|---|---|---|---|---|---|---|
| SH_f8 | 16,20 | 5,28 | 9,99 | 23,28 | 15,03 | 6,39 | **12,51** |
| LG_lim | 23,29 | 23,16 | 24,19 | 27,67 | 24,93 | 34,33 | **24,56** |

**U = 1, p = 0,0043, δ = −0,94, HL = −13,75 m [−19,10; −6,32]. Perda de distância demonstrada.** Só a SH_f8_s15 (23,28) passa uma rodada do controle (a s13, 23,16).

- **Os melhores do SH são instáveis em 2 sementes:**
  - s13: id 6991, CV 0,37, n0 = 2,47 m contra uma média de 5,28;
  - s17: id 10321, CV 0,33, n0 = 9,32 m contra uma média de 6,39.
  - No controle, todos os melhores têm CV ≤ 0,011.
- **Exploratório:**
  - na SH_f8_s14, 36% das avaliações da S2-f deram inválido na CPU (mediana das 25 médias: 0,001 m), contra ≤ 4% nas demais;
  - a inflação mediana da população (GPU − S2-f) é de 2,1 / 1,8 / 0,0 / 0,1 / 0,35 / 7,6 m no SH, contra 0,0 a 1,0 m no controle;
  - os corpos da queda parecem mais frágeis e mais caóticos [INFERÊNCIA; não investigado].

**Registro de 24/11 (antes da medida):**

- **Falta:** `s2f_B_k10.csv` nas 6 SH_f8 (S2-f, K = 10, frequência, população g470).
- **O comando:** 1.500 simulações, ~1,6 h de CPU (~50 min com 2 threads livres). O reavaliador congelado lê a queda pelo `config.txt` (`centerFalloff=8.000`), e as silhuetas conferidas na §1 mostram que ele simula o corpo certo:

```bash
nice -n 19 runs/bin_reeval/genese-reeval-f runs/SH_f8_s{12..17} --k 10 --perturb freq --out s2f_B_k10.csv --threads 2
python3 analysis/sh_forma.py --occ <DIR>   # passa a mostrar a D_B do SH
```

- **Por que é improvável mudar** [INFERÊNCIA]:
  - para a D_B do SH alcançar a do controle, algum indivíduo da g470 precisaria ter uma média na CPU ~10 m acima da própria nota da GPU (o substituto 2: 14,8 contra 24,8 m);
  - a medição de 19/11 não achou viés sistemático do float (diferença média GPU − CPU de −0,52 m em 16 genomas);
  - e o melhor de **todas** as silhuetas até g_B na CPU com K = 10 fica em 12,8 m contra 24,4 m.
- **Mesmo assim, rodar:** a régua pede essa medida, e são 50 minutos.

### 3.5 Leitura pela régua

- A régua: "**ramificação igual e distância cai → a queda só arredonda (descartar)**; ramificação **ou** nota subjetiva sobe **sem perda de distância** → adotar no terreno".
  - Ramificação: igual (§3.2).
  - Distância: **cai**. D_B: HL −13,75 m [−19,10; −6,32], p = 0,0043; perda demonstrada.
  - **Leitura FINAL: a queda de k = 8 "só arredonda"; descartar.** Além disso, ela custa diversidade (SD, IC abaixo de 0).
  - A nota subjetiva **não pode** levar a "adotar", porque a régua exige "sem perda de distância". Ela fica como informação, não como decisão.
- **Isso confirma a previsão do DIARIO de 10/11**, feita na galeria sem física: "o falloff forte não cria estrutura, só arredonda o envelope (troca o cubo por uma bola)". Com a seleção, a casca caiu ainda mais (de 0,56 para 0,07) do que na galeria (de 0,48 para 0,27).

### 3.6 Protocolo da nota subjetiva ("parece bicho?"), PREPARADO, não aplicado

**Os 60 corpos.** São os 5 de maior média K = 10 do estágio 2 do S3 (`s3_f_k10.csv`), um por silhueta, em cada uma das 12 rodadas: os mesmos 5 da primária. A lista completa (rodada, id, população em que o id aparece, média K = 10, CV, silhueta, voxels, ramificação e pés) sai na última seção de `python3 analysis/sh_forma.py --occ <DIR>`. Os ids, por rodada:

| Rodada | ids (população de origem) |
|---|---|
| SH_f8_s12 | 11722 (g440), 11128 (g410), 6638 (g250), 8219 (g310), 9727 (g360) |
| SH_f8_s13 | 5458 (g200), 6808 (g250), 392 (g20), 12308 (g450), 6388 (g240) |
| SH_f8_s14 | 10839 (g400), 12504 (g460), 12014 (g450), 4983 (g190), 9454 (g350) |
| SH_f8_s15 | 11287 (g420), 12803 (g470), 12582 (g470), 10705 (g400), 12739 (g470) |
| SH_f8_s16 | 12289 (g460), 12661 (g470), 12161 (g450), 5815 (g220), 10563 (g390) |
| SH_f8_s17 | 7072 (g260), 3537 (g130), 10321 (g380), 2804 (g110), 8112 (g300) |
| LG_lim_s12 | 12750 (g470), 11498 (g430), 10978 (g410), 10040 (g370), 10166 (g380) |
| LG_lim_s13 | 12963 (g480), 11952 (g450), 9062 (g340), 9493 (g350), 13001 (g480) |
| LG_lim_s14 | 12805 (g470), 12703 (g470), 12523 (g460), 11422 (g420), 11284 (g420) |
| LG_lim_s15 | 10248 (g380), 11827 (g440), 10942 (g410), 10785 (g400), 12347 (g460) |
| LG_lim_s16 | 11103 (g410), 9247 (g350), 11198 (g420), 12101 (g450), 8802 (g330) |
| LG_lim_s17 | 10486 (g390), 10715 (g400), 12205 (g450), 9445 (g350), 10543 (g390) |

**Procedimento** (o orquestrador executa e guarda a chave):
1. **Genoma:** pegar a linha do id na `population_gXXX.jsonl` indicada. No SH, o genoma já traz `"falloff":8`.
2. **Retrato:**
   - o corpo em repouso (t = 0,5 s), com a mesma câmera, a mesma luz e a mesma distância relativa ao tamanho da grade;
   - **pele de cor única** (sem a cor do material), o mesmo fundo, sem chão quadriculado nem texto;
   - opcional: uma 2ª vista (de cima), sempre na mesma ordem.
3. **Embaralhar:** a permutação dos 60 é gerada pelo orquestrador com uma semente **que não vai em nenhum documento** até as notas serem entregues. Os arquivos ganham o nome `retrato_01.png` a `retrato_60.png`.
4. **Avaliação:** o Felipe e mais um integrante dão, cada um sozinho, uma nota de 1 a 5 para "parece um bicho?", com uma régua verbal escrita antes:
   - 1 = bloco ou bola;
   - 3 = tem uma parte que lembra membro ou cabeça;
   - 5 = lembra um animal.
   - **Não abrir o visualizador nos ids da lista antes de dar as notas.**
5. **Análise:**
   - a média das notas dos 2 avaliadores para cada retrato, e a média por rodada (5 retratos);
   - Mann-Whitney exato, SH × LG, com o HL e o IC;
   - a concordância entre os avaliadores (Spearman e κ ponderado), reportada sempre.
6. **Limitação declarada:** o cegamento é imperfeito. Os corpos do SH são visivelmente mais "redondos", e é esse o próprio tratamento. Por isso a nota subjetiva mede "o arredondamento parece mais bicho?", e não pode ser lida como cega à condição.

---

## 4. O que isso decide para o terreno

| Decisão | Recomendação | Base |
|---|---|---|
| Reavaliar os sobreviventes | **Sim, pela pista** (como na etapa 3: os pais refazem a pista da geração; nota = média) | É necessária pelo ambiente, que muda a cada geração. O RE não mostrou perda demonstrável de distância (HL −0,79 [−6,58; +4,21]) nem de diversidade (a SD foi maior). [VERIFICADO + INFERÊNCIA] |
| Perturbação de frequência por cima da pista | **Não** | Nenhum benefício demonstrado (leitura (c)). Na pista, a variação entre pistas é a fonte de ruído dominante [INFERÊNCIA] |
| Afirmar "a reavaliação corrige os fantasmas da GPU" | **Não** (no máximo, uma descrição: "as dinastias de fantasma ficaram mais curtas") | §2.4 e §2.5 |
| `--robust-perturb freq` na auditoria do recorde | Irrelevante no terreno, porque o recorde lá é a média nas 3 pistas de validação | DIARIO, 23/11, etapa 3 |
| Queda radial k = 8 | **Não** (régua fechada) | §3.4 e §3.5 |
| Queda radial mais fraca (k = 2 a 4) | Só como experimento novo, com régua própria, e **depois** de decidir se a forma é prioridade antes do terreno | Não testada; a galeria (10/11) sugere que só um k forte muda a casca |

**Atenção ao custo:** a reavaliação gasta ~48% das simulações. No terreno, isso significa ~metade das gerações para o mesmo orçamento de GPU. Não é um custo novo (o desenho da etapa 3 já o tinha), mas precisa entrar no cálculo de quantas gerações cabem até a apresentação.

---

## 5. Em linguagem simples (para o Felipe)

**A reavaliação (RE).**
- A ideia era resolver o "sortudo": o bicho que tirou uma nota alta por acaso numa única prova e ficou no topo sem merecer. A solução foi refazer a prova dos sobreviventes a cada geração e usar a média.
- O teste não conseguiu mostrar que isso ajuda. Mas também não mostrou que atrapalha: os bichos andaram mais ou menos o mesmo e a variedade de formas não caiu.
- O motivo é que, no momento em que medimos, quase não havia sortudos para corrigir: no grupo sem a reavaliação, os 5 melhores estavam, em média, só ~40 cm acima da nota "de verdade", em ~24 m.
- Os sortudos de verdade aparecem raramente e em surtos: em 2 das 6 rodadas, um sortudo ficou no topo por 30 e por 69 gerações seguidas. Com a reavaliação, o surto mais longo durou 6.
- Isso sugere que ela ajuda quando o problema aparece, mas 6 rodadas são pouco para provar.
- A falha foi minha, ao escolher o que medir: medi a "febre" num único dia, quando a doença aparece em surtos.
- **Para o terreno, nada muda:** lá, refazer a prova é obrigatório, porque a pista muda a cada geração.

**A queda radial (SH_f8).**
- A ideia era tirar os bichos das paredes da "forma de bolo" para ver se surgiam pernas e braços.
- Funcionou no que prometia: os bichos saíram das paredes (de 100% encostando para 2%).
- Mas não ficaram mais "galhudos": a ramificação foi a mesma. Viraram bolas em vez de caixas, e andam cerca de **metade**: a prova oficial (10 vezes na CPU) deu ~12,5 m contra ~24,6 m.
- A variedade de formas também caiu um pouco.
- A regra que escrevemos antes diz que, nesse caso, a queda "só arredonda" e deve ser descartada.
- A conta de confirmação foi feita em 25/11 e fechou a questão: a perda de distância está demonstrada (a diferença fica entre 6 e 19 m, com 95% de confiança).
- A avaliação "parece bicho?" está preparada (60 fotos embaralhadas), mas, pela regra, não pode salvar a queda, porque ela perdeu distância.

**O que isso diz.** Nenhum dos dois truques resolve a "cara de bicho". O que os dados vêm apontando desde o E2 é outra coisa:
- uma representação que consiga fazer membros (o híbrido estilo Karl Sims, ou uma grade maior com um piso de tamanho menor);
- ou premiar explicitamente a variedade de formas (MAP-Elites com eixos de forma).

---

## 6. Perguntas abertas

1. **Felipe:** a nota subjetiva vale a pena agora? Pela régua, ela não muda a decisão sobre a queda. Ela serve para calibrar se a "ramificação" captura o que você chama de "cara de bicho", e essa é uma pergunta importante para o artigo e para o E3.
2. **Orquestrador:** a reavaliação pela pista mantém a regra "pai inválido na exata nunca é reavaliado". No terreno, com 33% de invalidações no 1º contato (DIARIO, 23/11), quantos pais bons morrem por uma pista ruim? Isso é medido em algum lugar?
3. **Felipe e orquestrador:** a forma ainda é prioridade **antes** do terreno? Dois tratamentos baratos (o limiar e a queda) não deram "modelos de corpo" novos. A próxima alavanca (MAP-Elites com eixos de forma, ou representação nova) custa dias. Qual é o objetivo da apresentação: "bichos diferentes na planície" ou "bichos que atravessam obstáculos"?
4. **Orquestrador:** a régua da campanha longa pedia o S3 até g_2B (secundária 4) e a cópia do `hamm_sl.cpp` para `analysis/`. O primeiro **não foi rodado** (ver §10 do relatório da campanha); o segundo foi substituído pela reimplementação conferida (`analysis/forma_ocupacao.cpp` + `analysis/estat_comum.py`). Vale gastar ~2,6 h de CPU no S3 em 2B?
5. **Auditor (eu mesmo), para as próximas réguas:** antes de fixar uma primária, estimar o efeito esperado com os dados do controle que já existem e escrever o poder aproximado. Não fiz isso no RE.

---

## 7. Reprodução (nenhuma simulação; ~2 min de CPU)

```bash
D=<diretório temporário>
g++ -O2 -std=c++17 -fno-fast-math -ffp-contract=off -I. analysis/forma_ocupacao.cpp core/genome/cppn.cpp core/body/voxel_grid.cpp -o $D/forma_ocupacao
for a in LG_lim LG_corr SH_f8 RE_lim; do for s in 12 13 14 15 16 17; do r=runs/${a}_s$s
  gb=$(python3 -c "import csv;print(next(int(x['generation']) for x in csv.DictReader(open('$r/log.csv')) if int(x['evaluations'])>=12999))")
  nice $D/forma_ocupacao $r $(seq 0 10 $gb | paste -sd,) > $D/occ_${a}_s$s.csv; done; done
python3 analysis/re_validacao.py --occ $D
python3 analysis/sh_forma.py --occ $D
python3 analysis/lg_distancias.py
```
