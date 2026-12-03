# Opção B (CFB, corpos bons) e Natureza (corpos prontos): análise na CPU (O Auditor, 2026-12-03)

> **Pergunta:** com um corpo capaz, o cérebro e a visão passam a servir? (Pigozzi 2023; `docs/PROXIMOS_PASSOS_2026-12-01.md`, opção B.)
> **Natureza do resultado: DESCRITIVO.** CFB: 2 corpos × 1 rodada por braço; Natureza: 3 corpos × 1 rodada por braço. Não há régua pré-registrada para estas rodadas e nenhum teste de significância é possível; os intervalos abaixo só medem a amostra de pistas.
> **Rótulos:** **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
> **Dados (fora do git):** `runs/cfb_natureza_analise/` (CSVs, `*_escolha.json`, `*_top5.jsonl`, `resumo.txt`; cópia conferida da pasta de trabalho); scripts em `runs/cfb_natureza_analise/scripts/` (`cfb_nat.py` roda, `resumo_cfbnat.py` tabula: `python3 runs/cfb_natureza_analise/scripts/resumo_cfbnat.py runs/cfb_natureza_analise`).

---

## 0. Resumo (leitura honesta e curta)

- **Com corpos bons, o cérebro quase não acrescenta.** No banco de 20 pistas inéditas (40–59, CPU double): RE13 cego 7,34 m × cérebro 7,53 m (**+2,6%**, IC [−13%, +20%]); E210 cego 9,26 × cérebro 9,84 (**+6,2%**, IC [−13%, +33%]); o cérebro vence em 11 de 20 pistas nos dois. No CF de 29/11, com corpos piores, o ganho foi de +15% a +62%.
- **A visão continua sem uso:** trocar a visão pela de uma pista plana muda a nota em −2,5% (RE13) e −7,9% (E210), abaixo dos 20% que definiriam "usa".
- **O cérebro do E210 trabalha, mas como estabilizador:** com δ = 0 (cérebro desligado, mesmo ritmo) a nota cai 94% e **91 de 100 simulações viram "voxel invertido"**. O ritmo desse braço coevoluiu com o cérebro e não se sustenta sozinho. No RE13, δ = 0 não muda a média (−0,9%), embora mude cada indivíduo de −18% a +41%.
- **O corpo manda mais que o controle:** os corpos bons, **cegos**, chegam a 7,3 e 9,3 m, o mesmo patamar do melhor CF **com** cérebro (6,1 a 9,6 m) no mesmo banco. O maior ganho da opção B veio da evolução do ritmo no E210 (B0 2,88 m com 55% de válidas → 9,26 m com 86%), não do cérebro.
- **Natureza (corpos desenhados à mão, só o ritmo ou ritmo + cérebro evoluem):** a **lagarta** é o único corpo pronto que viaja na pista: 7,13 m cega, com **100% de simulações válidas**, no patamar dos corpos bons do CFB. O quadrúpede (2,07 m) e o hexápode (1,58 m) mal passam do primeiro obstáculo. O cérebro ajudou os dois com pernas (+15,5% e +18,5%) e **atrapalhou a lagarta (−25%)**. A visão de novo não é usada (−2,3%, −6,1%, +1,0%).
- **Resposta à pergunta:** não. Com um corpo capaz, o cérebro passa a servir **menos** (ganho dentro do ruído) e a visão continua inútil. [INFERÊNCIA] A hipótese "o corpo limita o cérebro" (atribuída a Pigozzi 2023 em `PROXIMOS_PASSOS_2026-12-01.md`; **não conferi o artigo** [NÃO VERIFICADO]) não se confirma aqui; o que o cérebro faz, nos 8 corpos medidos até hoje (CF, CFB e Natureza), é melhorar ou estabilizar a marcha dos corpos fracos, nunca "olhar" o obstáculo: em nenhum dos 8 a visão de pista plana derruba a nota em 20% ou mais. Com o corpo bom (RE13, E210, lagarta), o ganho do cérebro fica entre −25% e +6%.
- **Ressalva de desenho:** o braço com cérebro recebe só ~35–45% das mutações de ritmo do braço cego (`brainShare = 0,5`, §3); parte do "cérebro atrapalha o corpo bom" pode ser só isso.

---

## 1. Procedimento e conferências

- **Rodadas** [VERIFICADO: `config.txt`, `runs/sentidos_CFB_jobs.log`]: `CFB_{cego,cerebro}_{RE13,E210}`, 300 gerações, AFPO μ = 25, pista calibrada espelhada por geração, regra V2, GPU float, `exeMd5=860673b1…` (`runs/bin_sentidos_cf`, = `experiments/sentidos_cf.md5`). Corpo fixo pelo genoma: RE13 = `RE_lim_s13` id 6597 (190 voxels, 143 de músculo, 0 de osso), E210 = `E2_lim_s10` id 9966 (244, 194, 0); sementes 212 e 213, comuns ao par. As 25 da g000 são cópias do genoma do arquivo (1 genoma distinto; conferido contra `experiments/sentidos_corpos/`). Terminaram às 04:26 de 03/12, código 0.
- **Histórico a declarar** [VERIFICADO: `runs/SANIDADE_ALERTAS.log`]: no 1º lançamento (02/12) o vigia matou `CFB_cerebro_RE13` (11:04) e `CFB_cego_RE13` (11:50) por "> 20 simulações com NaN/explosão" (taxa real ~0,3%); a regra virou "taxa > 2%" (commit `a3ef4a4`) e a fila foi relançada do zero às 19:10, mesmas sementes. A regra do vigia mudou no meio da campanha. Na 2ª vez, só AVISOS: inválidas de 16,5% a 20% nas últimas 10 gerações do `CFB_cego_E210` (o corpo 9966 é frágil na pista: 11/20 válidas no controle positivo, PROXIMOS §1.6).
- **Inválidas no treino (GPU)** [VERIFICADO: `log.csv`, g299]: RE13 5,9% (cego) e 5,4% (cérebro); E210 15,3% e 10,1%; quase todas "voxel invertido".
- **Ferramenta** (SANIDADE §7): `analysis/terreno_cpu.cpp` dos fontes de `ee76066` contra `runs/bin_sentidos_cf/libgenese_core.a`; reproduz bit a bit uma linha do CF de 29/11 (conferência do Auditor anterior, `PASSAGEM_AUDITOR_2026-12-03.md` §1.2). CPU double, `nice`, 2 threads.
- **Procedimento = o do CF de 29/11** (`runs/sentidos_analise/scripts_auditor/cf_analise.py`): estágio 1, genomas distintos das g280, g290 e g299 nas pistas `bank:60-64`, os 5 melhores pela média (inválida = 0); estágio 2, os 5 no `bank:40-59` (100 simulações por célula), B0 (o genoma de partida) no mesmo banco, pista plana k = 0 (K = 1); lesões dos 5 do braço com cérebro: `visao` (a visão recebe a pista plana) e `delta` (δ = 0).
- **Desvios declarados:** (i) sem a coluna de trabalho (a ferramenta conferida não a tem), então não há "trabalho por metro"; (ii) as lesões `tato` e `mensagens` **não foram rodadas** (falta de CPU no dia; o δ e a visão respondem à pergunta); (iii) o B0 foi lido da `population_g000.jsonl` (idêntica ao arquivo do corpo), porque a ferramenta recusa JSON com espaços.
- **Maldição do vencedor na seleção** [VERIFICADO]: os 5 escolhidos fazem 10,5 a 14,2 m nas 5 pistas da seleção e 6,0 a 11,9 m nas 20 inéditas. Só o banco 40–59 é citável.

## 2. CFB: resultados (banco 40–59, média dos 5, inválida = 0)

| corpo | B0 (partida) | CFB-cego | CFB-cérebro | D = cérebro − cego | ganho | IC 95% (bootstrap nas pistas) | pistas cérebro > cego | válidas B0 / cego / cérebro |
|---|---|---|---|---|---|---|---|---|
| RE13 (6597; 190 voxels) | 7,20 | 7,34 | **7,53** | +0,19 m | **+2,6%** | [−13%, +20%] | 11/20 | 90% / 92% / 96% |
| E210 (9966; 244 voxels) | 2,88 | 9,26 | **9,84** | +0,58 m | **+6,2%** | [−13%, +33%] | 11/20 | **55%** / 86% / 94% |

| corpo | obstáculos vencidos por simulação (B0 / cego / cérebro) | maior cerca [cm] | maior degrau [cm] | pista plana, K = 1 (B0 / cego / cérebro) |
|---|---|---|---|---|
| RE13 | 4,50 / 4,59 / 5,01 | 14,1 / 14,7 / 15,4 | 13,2 / 15,6 / 14,1 | **35,18** / 16,81 / 18,77 |
| E210 | 1,90 / 5,64 / 6,27 | 13,1 / 14,7 / 15,4 | 13,1 / 15,6 / 15,6 | **29,36** / 17,87 / 17,30 |

[VERIFICADO: `B0_CFB_*_banco.csv`, `CFB_*_banco.csv`, `*_plana.csv`; contas em `resumo_cfbnat.py`]

**Por indivíduo** (banco 40–59; válidas em 20; plana K = 1):
- `CFB_cego_RE13`: 7107 6,89 (19) 28,2 · **7199 9,45 (20) 3,8** · 7293 6,57 (19) 17,4 · 7183 7,28 (16) 28,0 · 6927 6,51 (18) 6,6
- `CFB_cerebro_RE13`: 7200 8,40 (18) 22,8 · 7786 6,00 (20) 26,0 · 7489 6,33 (18) 24,0 · **7067 8,12 (20) 19,8** · 7356 8,81 (20) 1,3
- `CFB_cego_E210`: **7513 11,86 (18) 14,8** · 7358 8,13 (15) 19,7 · 7489 9,60 (18) 19,6 · 6981 7,98 (15) 19,2 · **7029 8,74 (20) 16,0**
- `CFB_cerebro_E210`: 7681 8,86 (19) 15,5 · 7492 8,97 (17) 19,1 · 7559 10,05 (20) 16,2 · 7251 10,64 (18) 16,6 · **6671 10,66 (20) 19,1**

### 2.1 Lesões (os 5 do braço com cérebro, banco 40–59)

| corpo | intacto | visão de pista plana | δ = 0 (cérebro desligado) |
|---|---|---|---|
| RE13 | 7,53 (96%) | 7,34 (queda **2,5%**; IC da mudança [−21%, +20%]; 94%) | 7,46 (queda **0,9%**; 96%) — por indivíduo: −14%, +41%, +14%, −11%, −18% |
| E210 | 9,84 (94%) | 9,06 (queda **7,9%**; IC [−16%, +2%]; 91%) | **0,62** (queda **93,7%**; **9% válidas**, 91 "voxel invertido") |

[VERIFICADO: `CFB_cerebro_*_banco_{visao,delta}.csv`]

### 2.2 Leitura

- **O ganho do cérebro encolheu com o corpo bom.** CF (29/11, corpos 5715/11986/14494, mesmo banco): cego 5,46/5,92/5,32 → cérebro 7,03/9,58/6,10 (+29%, +62%, +15%). CFB: +2,6% e +6,2%, ambos com IC que cruza zero. [INFERÊNCIA] Com o corpo fraco, o cérebro compensava a marcha ruim; com uma marcha boa já no ritmo, sobra pouco.
- **A visão não é usada, de novo** (−2,5% e −7,9%; no CF foram −7,6%, +14,7%, −6,5%). Cinco corpos, nenhum com queda ≥ 20%.
- **O que o cérebro faz no E210 é segurar o corpo.** Sem δ o ritmo do braço com cérebro esmaga voxels em 91% das pistas; o ritmo do braço cego, que evoluiu sem essa muleta, faz 9,26 m com 86% de válidas. [INFERÊNCIA] O cérebro e o ritmo coevoluíram: o ritmo ficou mais agressivo e o cérebro modula para não quebrar. É "uso" do cérebro (propriocepção ou só uma onda corrigida), mas não da visão; separar as duas exigiria a lesão de tato e a ablação "sem sentidos", que não foram rodadas.
- **Treinar na pista custou velocidade no plano:** os corpos partem de 35,2 e 29,4 m na pista plana e terminam em 17 a 19 m, nos dois braços. Os bichos da opção B são especialistas de pista, mais lentos no chão liso (ver §4 antes de pô-los numa corrida plana).
- **Comparação com o controle positivo** (PROXIMOS §1.6, banco 100–119, outro banco): 6597 cego e sem treino fez 7,26 m (17/20) e 9966, 3,53 m (11/20). No banco 40–59 o B0 dá 7,20 (18/20) e 2,88 (11/20): mesmo quadro. O treino no RE13 não melhorou nada (7,20 → 7,34); no E210, a evolução do ritmo consertou a fragilidade (55% → 86% válidas) e triplicou a nota.

## 3. Natureza: resultados (banco 40–59, média dos 5, inválida = 0)

- **Rodadas** [VERIFICADO: `config.txt`, `runs/natureza_jobs.log`]: `NAT_{cego,cerebro}_{quad,lagarta,hexa}`, 300 gerações, mesma linha do CFB com `--fixed-grid` no lugar de `--fixed-body`, `exeMd5=a6066ce9…` (`runs/bin_natureza`), sementes 221/222/223 comuns ao par. Lançadas ~06:20, fim às 14:50, todas com código 0; o vigia não parou nada (só 2 avisos "log ainda sem gerações" na partida) [VERIFICADO: `runs/natureza_jobs.sanidade.log`, `runs/SANIDADE_ALERTAS.log`]. Inválidas no treino (GPU): quad 1,3% / 0,3%, lagarta 0,4% / 0,1%, hexa 4,1% / 5,2% (cego / cérebro), quase todas "voxel invertido" (as pernas finas do hexápode, como previsto no DIARIO 02/12).
- **Ferramenta:** `terreno_cpu` dos fontes de `0799fed` contra `runs/bin_natureza/libgenese_core.a`. **Conferido em genoma com grade** [VERIFICADO]: `forma` do g000 do `NAT_cego_quad` dá 168/32/72/64 voxels/músculo/osso/mole = `config.txt`; a nota na pista da g0 dá 0,476 m na CPU double contra 0,385 m na GPU float (diferença plausível de float × double; o `gpu-check` em double não foi rodado, a GPU era da fila). **A ferramenta antiga (`tcpu_cf`) lê o mesmo genoma como um corpo de 108 voxels, em silêncio** — nunca usá-la na Natureza.
- Mesmo procedimento do §1. B0 = o 1º da g000 (os 25 são cópias).

| corpo (voxels / músculo / osso) | B0 | cego | cérebro | ganho do cérebro | IC 95% | pistas cérebro > cego | válidas | obstáculos/sim (cego / cérebro) | plana K = 1 (cego / cérebro) |
|---|---|---|---|---|---|---|---|---|---|
| quadrúpede (168 / 32 / 72) | 0,48 | 2,07 | 2,39 | **+15,5%** | [−2%, +31%] | 15/20 | 100% / 100% | 0,78 / 0,99 | 4,93 / 7,12 |
| lagarta (120 / 80 / 0) | 0,03 | **7,13** | 5,35 | **−25,0%** | [−31%, −18%] | 2/20 | 100% / 100% | 4,14 / 3,00 | 10,41 / 11,12 |
| hexápode (98 / 12 / 54) | 0,04 | 1,58 | 1,87 | **+18,5%** | [+8%, +30%] | 16/20 | 100% / 100% | 0,39 / 0,56 | 2,30 / 2,65 |

Maior cerca / degrau vencidos: 10,9–12,2 cm / 10,5–13,4 cm em todos os braços (a rampa de dificuldade censura acima disso). B0: nenhum obstáculo (a 1ª parede fica a 1,5 m; as notas de partida são 0,03 a 0,48 m) [VERIFICADO: `B0_NAT_*`, `NAT_*_banco.csv`, `*_plana.csv`].

| corpo | intacto | visão de pista plana | δ = 0 |
|---|---|---|---|
| quadrúpede | 2,39 | 2,34 (queda **2,3%**) | 1,43 (queda **40,4%**; 96% válidas) |
| lagarta | 5,35 | 5,02 (queda **6,1%**) | **6,62 (a nota SOBE 23,8%)** |
| hexápode | 1,87 | 1,89 (sobe 1,0%) | 1,57 (queda **16,1%**) |

[VERIFICADO: `NAT_cerebro_*_banco_{visao,delta}.csv`]

**Leitura:**
- **A evolução do ritmo transformou os corpos prontos:** de 0,03–0,48 m para 1,6–7,1 m, com 100% de validade no banco. A lagarta (barriga e dorso de músculo, miolo mole, sem osso) chega a 7,1 m e vence 4 obstáculos por simulação, como o RE13 do CFB (7,3 m, 92% válidas).
- **Pernas, do jeito que as desenhamos, não servem na pista:** o quadrúpede e o hexápode vencem menos de 1 obstáculo por simulação e andam 2 a 7 m no plano. [INFERÊNCIA] As pernas têm 30 cm, com 2 voxels de músculo embaixo e osso em cima: o músculo de 20% dá passos de poucos centímetros, e a cerca de 10 cm já é alta para elas.
- **O cérebro ajuda os corpos fracos e atrapalha o bom**, o mesmo desenho do CF × CFB: +15% e +19% nos corpos com pernas (δ = 0 derruba 40% e 16%), −25% na lagarta, onde desligar o cérebro melhora a nota.
- **Um viés de desenho a declarar** [VERIFICADO: `lineage.csv`; `apps/evolve/main.cpp:539`]: no braço com cérebro, metade das mutações vai para o cérebro (`brainShare = 0,5`), então o ritmo recebe ~metade das mutações (lagarta: 2.648 de ritmo no braço com cérebro × 5.709 no cego; RE13: 2.075 × 6.034). [INFERÊNCIA] Onde o ritmo sozinho já resolve (lagarta, CFB), o braço com cérebro chega atrasado; onde o ritmo não basta, o cérebro compensa. Isto vale também para o CF de 29/11 e o incremental; nenhuma comparação cego × cérebro do projeto iguala o número de mutações de ritmo.
- **Diversidade baixa:** só 17 a 22 genomas distintos nas g280/290/299 dos braços cegos de quad e hexa (37 a 66 nos outros) [VERIFICADO: `n_cand`].

## 4. Bichos para o site e o duelo

Critério: nota alta no banco 40–59 com 20/20 simulações válidas e uma história para contar. Identificar sempre por **rodada + id** (ids se repetem entre rodadas). O "jeito de andar" vem das métricas da pista plana (`pes` = regiões de contato com o chão em média; `no_ar` = fração do tempo sem nenhum ponto no chão) [VERIFICADO nos CSVs]; **não vi os bichos andando** — conferir no visualizador antes de escrever a legenda.

| # | rodada + id | banco 40–59 (válidas) | plana | o jeito de andar (das métricas) | para quê |
|---|---|---|---|---|---|
| 1 | `NAT_cego_lagarta` **7492** | 7,96 m (20/20), 4,5 obstáculos/sim | 10,86 m | passa metade do tempo **no ar** (`no_ar` 0,50; `pes` 0,66): avança aos pulinhos, não rastejando | "cara de bicho" desenhada por nós, só o ritmo evoluiu; nunca quebra |
| 2 | `CFB_cerebro_E210` **6671** | 10,66 m (20/20), 7,0 obst. | 19,08 m | saltitante (`no_ar` 0,38, `pes` 0,94); **com o cérebro desligado (δ = 0) o corpo se esmaga** (0,63 m, 9% de válidas no braço) | a página Cérebro: "o cérebro não olha, mas segura o corpo" |
| 3 | `CFB_cego_E210` **7029** | 8,74 m (20/20), 5,3 obst. | 16,02 m | mais tempo apoiado (`pes` 1,24, `no_ar` 0,28) | o duelo cego × cérebro com o 6671: **mesmo corpo** (9966, 244 voxels), mesma semente |
| 4 | `NAT_cerebro_quad` **7661** | 2,47 m (20/20) | 9,82 m | o mais "andador" de todos: quase sempre apoiado (`pes` 1,84, `no_ar` 0,17) | o quadrúpede com pernas; lento e barrado pelos obstáculos, bom para a planície e para a conversa "por que pernas não bastam" |
| 5 | `F_s13` **38081** (incremental) | 9,85 m (20/20) **no banco 100–119** | 14,37 m (K = 3) | — (não medi `pes` nem `no_ar`) | o melhor do incremental; banco diferente, não comparar lado a lado com os de cima |

- Se quiser um par de duelo com nota maior para o cego, `CFB_cego_E210` **7513** faz 11,86 m, mas com 18/20 válidas.
- O `CFB_cerebro_RE13` 7356 (8,81 m no banco) faz **1,27 m** na plana e o `CFB_cego_RE13` 7199 (9,45 m), 3,84 m: não usar numa corrida plana.
- **Antes de exportar o #1 e o #4:** recompilar o WASM (a versão do site é anterior à Natureza e desenharia outro corpo; `CONFERENCIA_FINAL_2026-12-03.md` N3) e conferir que a nota do navegador = a gravada. O `exportar_site.py` só passa o genoma adiante (a grade vai dentro dele, `Genome::fixedGrid`) [VERIFICADO: não há tratamento especial de `fixedGrid` em `analysis/exportar_site.py`; com o WASM novo isso basta, INFERÊNCIA].

## 5. Portão de identidade da Natureza: falso negativo

- `runs/natureza_agora.out` (02/12 20:40): "PORTÃO FALHOU; nada lançado". Os 9 arquivos de resultado (`lineage.csv`, `audit.csv`, `best.jsonl`, `population.jsonl` e as 5 populações salvas) e o `log.csv` (sem `seconds`) saíram **IGUAIS** byte a byte [VERIFICADO: `runs/natureza_agora.out`]. Só o `config.txt` "diferiu".
- **Causa** [VERIFICADO: `experiments/portao_identidade.sh:34` e `diff runs/_portao_natureza/runs/gate_{old,new}/config.txt`]: o filtro do `config.txt` é **assimétrico**: do lado novo ele apaga as linhas `speedRule|explosionSpeed|comWindow|comMaxSpeed|spikeSpeed` (eram "linhas novas" quando o congelado de referência era o `bin_fase3`, sem a regra V2); do lado antigo, não. Como o `bin_incremental` já grava essas 5 linhas, elas sobram só de um lado. O `diff` direto dos dois `config.txt` mostra apenas `name` e as 4 linhas de proveniência (`gitDescribe`, `gitDiffMd5`, `gitUntracked`, `exeMd5`). **Não é** a proveniência que falhou; é o filtro das linhas do detector.
- **Conclusão:** falso negativo; a identidade com a opção desligada está demonstrada. A Natureza foi lançada depois pelo orquestrador (`runs/natureza_lancar.out`: fumaça OK nas 6 rodadas, ~06:20 de 03/12).
- **Recomendação:** sim, o `portao_identidade.sh` precisa mudar, mas **não** para "ignorar a proveniência" (isso ele já faz): aplicar o **mesmo** filtro nos dois lados e tratar "linhas novas" como chaves presentes só no novo, por exemplo: comparar como dicionários; toda chave do antigo tem de existir no novo com o mesmo valor (fora `name` e proveniência); as chaves só do novo são listadas e têm de ser as opções novas no valor padrão. Custo: ~10 linhas de Python; risco nulo para as rodadas. Testar contra este caso (deve dar OK) e contra um `config.txt` com um valor trocado (deve dar FALHA).
