# Evolução incremental: a régua aplicada (O Auditor, 2026-12-03)

> **Régua:** `docs/PLANO_INCREMENTAL_2026-11-29.md` §5 (pré-registrada; aprovação tácita do Felipe, DIARIO 29/11). **Medida:** M(braço, s) = média dos 5 escolhidos no banco de teste `bank:100-119` (20 pistas inéditas), CPU double, regra V2, pista espelhada, nota |dx|, inválida = 0. **Critério comum:** um efeito "aparece" se (i) D > 0 nas 3 sementes, (ii) mediana dos ganhos relativos ≥ 20% e (iii) validade do braço tratado ≥ 90% em cada semente; P1 e P2 exigem também a lesão do sentido novo derrubando ≥ 20% nas 3.
> **Rótulos:** **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Com n = 3, o p mínimo de um teste de sinal é 0,125: **nada aqui é "significativo"**.
> **Dados:** `runs/incremental_analise/<braço>/` (análise do orquestrador, `experiments/incremental_analise.sh`) e, para C2 e para I4_s14/F_s14, a mesma ferramenta e o mesmo procedimento rodados por mim em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/fim/runs/incremental_analise/` (fora do git; scripts em `.../fim/scripts/`: `regua.py` tabula e aplica a régua, `estab.py` faz o diagnóstico de estabilização, `minimo.py` roda só seleção + teste + lesão de visão).
> **O que eu não fiz:** não usei a GPU, não mexi no núcleo, não lancei filas, não fiz commit.

---

## 0. Veredito em meia página

| pergunta | resultado | veredito pela régua |
|---|---|---|
| **P1** sentir ajuda além da "onda mais rica"? (I3 × C3) | −6,8% (s12), **+15,8%** (s13), **+16,5%** (s14); mediana +15,8%; lesão "sentidos zerados" em I3: −13%, −35%, −12% | **NÃO APARECE** — falham (i), (ii) e a lesão |
| **P2** a visão ajuda? (I4 × C4) | −0,3% (s12), **+15,2%** (s13), **+16,1%** (s14); mediana +15,2%; lesão de visão plana em I4: −2,0%, −5,0%, **+4,1%** | **NÃO APARECE** — falham (i), (ii) e a lesão |
| **P3** um por vez × tudo junto? (I4 × F) | +12,4% (s12), −9,0% (s13), +1,8% (s14); mediana +1,8% | **"sem diferença detectável com n = 3"** |
| P0 (sec.) cérebro sem sentidos × só ritmo (I2 × C2) | −4,8% (s12), **+21,0%** (s13), **+63,8%** (s14) | NÃO APARECE pela régua (falha (i) só em s12); descritivamente, o único ganho grande da campanha |

**A frase honesta:** nas duas sementes em que sobrou um corpo que anda (s13 e s14), **dar um cérebro ao corpo travado ajudou** (+21% e +64% sobre continuar só com o ritmo), e liberar os sentidos locais e a visão somou **~+15% cada**, abaixo do limiar de 20% e com lesões que mostram uso parcial dos sentidos locais (só no s13, −35%) e **nenhum uso da visão** (−5% a +4%). Na semente 12 a campanha **não é informativa**: os 5 escolhidos de todos os braços têm 105 voxels com **2 de músculo** (§3), e nada que o cérebro faça move esse bloco além de ~1,8 m.

**Ressalvas que mudam a leitura (detalhes na §5):**
1. **s12 não informativa por construção** (corpo com 2 músculos), como o rascunho de 01/12 previa: não escrever "o sentido não ajudou no s12", e sim "s12 sem corpo capaz".
2. **A régua exige 3 de 3**: com s12 inerte, P1, P2 e P0 ficam reprovados pelo critério (i) mesmo que s13 e s14 concordassem. Isso foi pré-registrado e vale; a leitura "2 de 2 sementes informativas" é **exploratória** e tem de ser escrita como tal.
3. **Corpos travados ≠ mesmo corpo**: em s13 e s14 os 5 escolhidos de todos os braços são do mesmo corpo (254/180/32 e 476/336/46), então as comparações são, na prática, "o mesmo corpo com controles diferentes" (bom para P1/P2). Mas 16 a 17 das 25 vagas de cada população são corpos-"zumbi" (§3).
4. **A lesão "zerar uma entrada" tira a rede da distribuição** (plano §4.4): a queda de −35% no s13 pode medir "entrada fora do normal", não "uso"; por isso a régua usa a visão plana para a visão.

---

## 1. Validade técnica

- **Ferramenta e ABI (SANIDADE §7)** [VERIFICADO]. A análise de 01–02/12 compilou a ferramenta com os cabeçalhos da árvore de então; a de 19h08 de 02/12 em diante, com os fontes do commit congelado (`ca57c1e`). Recompilei a ferramenta do mesmo jeito (`git archive ca57c1e` + `runs/bin_incremental/libgenese_core.a`, md5 conferido) e re-simulei 1 genoma de cada um de I2_s12, I4_s12, C3_s14 e I3_s14 em 2 pistas do banco de teste, mais a lesão de visão do I4_s12: **as 9 linhas saíram idênticas, 17 dígitos**, às gravadas antes da queda. Os números de antes da queda valem.
- **Falsos "TODAS FIM"**: `runs/incremental_analise_todas.log` tem um "TODAS FIM" às 19:03 de 02/12 (passada quebrada por ABI; os `.out` de C4/I4/F_s14 dessa passada têm `std::bad_alloc`). Só **um** falso aparece no arquivo atual, não dois (o de 01/12 não está lá) [VERIFICADO: `grep -n`].
- **Lentidão:** I3_s14 levou 7 h 44 min (19:08 → 02:52, CPU dividida com 4 rodadas na GPU). C4_s14 começou às 02:52. Para fechar a régua a tempo, rodei I4_s14 e F_s14 **só** com seleção + teste (+ lesão de visão plana no I4), com a ferramenta conferida; o resto (ponte, difícil, plana, demais lesões) fica para a passada do orquestrador, que é idêntica por construção (mesmo código de seleção importado de `experiments/incremental_analise.py`).
- **Seleção:** em todos os braços, ≥ 98% dos genomas distintos passaram o filtro de ≥ 4/5 válidas (ex.: I2_s14, 53 de 54) [VERIFICADO: `resumo.txt`].
- **Float × double** (pistas 100–109, os 5): 40 a 50 de 50 simulações com a mesma validade; |CPU − GPU| médio 0,13–0,40 m no s12 e 1,6–3,7 m em s13/s14 (notas de 5–10 m) [VERIFICADO: `float_double.csv`]. A GPU não é usada em nenhuma nota deste relatório.

## 2. A tabela da régua (CPU double, banco 100–119)

### 2.1 Por braço

M = média dos 5 (inválida = 0); val = simulações válidas; obst = obstáculos vencidos por simulação; plana = pista plana, K = 3; R = M ÷ plana [VERIFICADO: CSVs; `regua.py`].

| s | braço | M [m] | val | obst | ponte 40–59 | difícil 120–139 (val) | plana | R | maior cerca / degrau [cm] |
|---|---|---|---|---|---|---|---|---|---|
| 12 | I2 | 1,69 | 100% | 0,21 | 1,76 | 1,38 (100%) | 4,80 | 0,35 | 9,9 / 8,6 |
| 12 | C2 | 1,78 | 100% | 0,37 | 1,87 | 1,43 (100%) | 2,60 | 0,69 | 10,6 / 8,8 |
| 12 | C3 | 1,93 | 100% | 0,44 | 1,97 | 1,40 (100%) | 4,00 | 0,48 | 10,6 / 9,8 |
| 12 | I3 | 1,80 | 100% | 0,21 | 1,81 | 1,37 (100%) | 5,13 | 0,35 | 0 / 0 |
| 12 | C4 | 1,78 | 100% | 0,22 | 1,82 | 1,38 (100%) | 5,29 | 0,34 | 7,5 / 8,3 |
| 12 | I4 | 1,78 | 100% | 0,22 | 1,85 | 1,37 (100%) | 4,23 | 0,42 | 0 / 0 |
| 12 | F | 1,58 | 100% | 0,08 | 1,73 | 1,35 (100%) | 3,43 | 0,46 | 0 / 0 |
| 13 | I2 | 6,30 | 99% | 3,93 | 6,15 | 3,73 (95%) | 7,77 | 0,81 | 12,8 / 12,3 |
| 13 | C2 | 5,21 | 97% | 3,23 | 4,70 | 3,07 (96%) | 7,39 | 0,70 | 12,1 / 12,3 |
| 13 | C3 | 6,31 | 94% | 4,04 | 6,63 | 3,50 (83%) | 9,47 | 0,67 | 12,8 / 14,4 |
| 13 | I3 | 7,31 | 90% | 4,58 | 7,29 | 4,36 (82%) | 12,84 | 0,57 | 12,8 / 14,4 |
| 13 | C4 | 7,20 | 93% | 4,46 | 7,57 | 4,12 (86%) | 13,90 | 0,52 | 12,8 / 12,3 |
| 13 | I4 | 8,29 | 98% | 5,10 | 8,16 | 4,55 (87%) | 14,77 | 0,56 | 12,8 / 14,4 |
| 13 | F | **9,11** | 92% | 5,62 | 9,63 | 4,47 (85%) | 15,03 | 0,61 | 12,8 / 14,4 |
| 14 | I2 | 5,51 | 98% | 3,35 | 5,45 | 1,47 (83%) | 6,09 | 0,91 | 12,8 / 12,3 |
| 14 | C2 | 3,37 | 97% | 1,60 | — | — | — | — | 10,6 / 9,8 |
| 14 | C3 | 5,43 | 87% | 3,20 | 6,01 | 1,40 (72%) | 9,17 | 0,59 | 12,1 / 12,3 |
| 14 | I3 | 6,33 | 100% | 3,91 | 5,92 | 1,50 (86%) | 8,02 | 0,79 | 12,1 / 10,8 |
| 14 | C4 | 6,54 | 94% | 3,92 | 6,87 | 1,74 (91%) | 7,88 | 0,83 | 12,8 / 12,3 |
| 14 | I4 | 7,59 | 96% | 4,55 | 7,85 | 3,25 (84%) | 7,67 | 0,99 | 12,8 / 12,3 |
| 14 | F | 7,46 | 95% | 4,45 | 7,17 | 1,61 (95%) | 13,67 | 0,55 | 12,8 / 13,4 |

- C2_s14: só seleção e teste, por mim. C4_s14, I4_s14 e F_s14: passada completa do orquestrador (C4 e I4 terminaram às 07:32 e 12:37 de 03/12; o F_s14 terminou as lesões às 16:3x; só a comparação float × double ainda rodava); a seleção, o teste e a visão plana do I4_s14 saíram iguais aos meus (M = 7,59; +4,1%), e as colunas que faltavam (ponte, difícil, plana, demais lesões) foram preenchidas acima. Nenhum veredito da régua muda. C2_s14 (parei a análise extra para dar CPU às rodadas da régua). I1 (o TR, mesmo procedimento) **não foi medido** no banco 100–119; os números do TR em outros bancos estão no `RELATORIO_TERRENO` e em `PROXIMOS_PASSOS_2026-12-01.md` §1.3.
- **As "maiores cercas" (12,8 cm) e "maiores degraus" (14,4 cm) são os mesmos em quase todos os braços**: é o que a rampa de dificuldade oferece nos primeiros metros (censura, `PROXIMOS_PASSOS` §1.1), não um limite do bicho [INFERÊNCIA].
- **Velocidade × obstáculo (R):** em s13, os braços com sentidos andam mais na plana (12,8–15,0 m) do que I2/C2/C3 (7,4–9,5 m), e a retenção cai (0,81 → 0,56–0,61). O ganho dos sentidos vem mais de **andar mais rápido** do que de **passar mais obstáculos por metro** [INFERÊNCIA a partir de M, plana e R]; é a mesma leitura do CF de 29/11.

### 2.2 As comparações da régua

[VERIFICADO: `regua.py` sobre os CSVs]

| | s12 | s13 | s14 | (i) | (ii) mediana | (iii) val. tratado | lesão do sentido novo (≥ 20% nas 3?) | veredito |
|---|---|---|---|---|---|---|---|---|
| **P1** I3 − C3 | −0,13 m (−6,8%) | +0,99 (+15,8%) | +0,89 (+16,5%) | 2/3 ✗ | +15,8% ✗ | 100 / 90 / 100% ✓ | sentidos zerados: −13,3 / −34,6 / −11,6% ✗ | **NÃO APARECE** |
| **P2** I4 − C4 | −0,005 (−0,3%) | +1,09 (+15,2%) | +1,05 (+16,1%) | 2/3 ✗ | +15,2% ✗ | 100 / 98 / 96% ✓ | visão plana: −2,0 / −5,0 / **+4,1**% ✗ | **NÃO APARECE** |
| **P3** I4 − F | +0,20 (+12,4%) | −0,82 (−9,0%) | +0,13 (+1,8%) | 2/3 ✗ | +1,8% ✗ | 100 / 98 / 96% ✓ | — | **sem diferença detectável** (espelho também falha: F melhor só em s13) |
| P0 I2 − C2 | −0,09 (−4,8%) | +1,09 (+21,0%) | +2,15 (+63,8%) | 2/3 ✗ | +21,0% ✓ | 100 / 99 / 98% ✓ | — | NÃO APARECE (só por s12) |

- **P2:** o I4 anda ~15–16% mais que o C4 nas sementes com andador, mas a visão de pista plana **não derruba** o I4 (−5% e +4%): o ganho do I4 não vem de olhar a pista [INFERÊNCIA: pode vir de mais 300 gerações de outra população de cérebros, ou da visão como ruído útil; não há como separar com esta régua].
- **P3:** sinais opostos entre sementes (+12%, −9%, +2%); no s13 o F tem outro corpo (§3).
- **Validade (iii):** passou em todos os tratados medidos (o pior: I3_s13, exatamente 90%). O controle C3_s14 teve 87% (o critério só se aplica ao tratado). O risco R3 (float × double na s13) **não** reprovou nada.

### 2.3 Lesões (todas, % sobre o intacto; validade entre parênteses)

[VERIFICADO: `lesao_*.csv`]

| s | braço | δ = 0 | mensagens | tato | sentidos zerados | visão plana | visão zerada |
|---|---|---|---|---|---|---|---|
| 12 | I2 | −10,0 | −17,5 | | | | |
| 12 | C3 | −43,2 | −63,4 | | | | |
| 12 | I3 | −18,1 | −20,7 | −8,0 | −13,3 | | |
| 12 | C4 | −14,0 | −38,9 | −7,8 | −18,3 | | |
| 12 | I4 | −13,7 | −17,0 | −1,7 | −12,4 | −2,0 | −6,0 |
| 12 | F | −4,6 | −11,0 | +3,3 | +2,3 | +0,1 | −14,5 |
| 13 | I2 | −18,4 | −2,5 | | | | |
| 13 | C3 | −25,7 | −10,2 | | | | |
| 13 | I3 | −33,1 | −8,3 | +4,4 (93%) | **−34,6** (83%) | | |
| 13 | C4 | −32,3 | −23,3 | −6,4 (88%) | **−38,6** (83%) | | |
| 13 | I4 | −41,8 | −41,6 (82%) | −5,4 | **−35,8** | −5,0 | +1,3 |
| 13 | F | −40,9 | −3,8 | −0,2 | **−54,5** | +6,4 | **−44,2** |
| 14 | I2 | −61,6 | −7,7 | | | | |
| 14 | C3 | −59,3 | −20,7 (87%) | | | | |
| 14 | I3 | **−66,8** | −16,8 | +1,1 | −11,6 | | |
| 14 | C4 | −70,8 | −37,4 (74%) | −1,7 (91%) | −21,7 | | |
| 14 | I4 | −73,7 | **−51,0** | −6,8 | **−92,0** (50%) | **+4,1** (96%) | −23,9 (78%) |
| 14 | F | −52,0 | −21,9 (95%) | +3,2 (95%) | **−57,0** (97%) | −2,8 (96%) | −6,9 (94%) |

**Leitura [INFERÊNCIA]:**
- **O cérebro trabalha** onde há corpo: δ = 0 derruba 18–74% em s13 e s14, mais à medida que as etapas avançam (s13: −18% em I2 → −42% em I4).
- **A visão não é usada**: a visão de pista plana (a lesão principal, pré-registrada) muda −5% a +6% em todos os braços com visão. A visão **zerada** derruba 44% no F_s13 — mas isso é a entrada fora da distribuição (a rede nunca viu zeros), não "olhar a pista", porque a visão *plausível* de uma pista plana não muda nada.
- **Os sentidos locais (sem o tato) são usados no s13** (−35 a −55% nos 4 braços com sentidos), e no s14 o quadro é misto: −12% no I3, −22% no C4, −57% no F e **−92% no I4, com só 50% de simulações válidas** (a entrada zerada quebra o bicho, não "tira a informação") [atualizado em 03/12 à tarde com a passada completa do orquestrador, `runs/incremental_analise/{C4,I4}_s14/`]. Não há como separar "usa a informação" de "a entrada zerada desregula a rede" sem uma lesão plausível para os sentidos locais (ex.: trocar os sentidos pelos de outro instante).
- O tato, sozinho, nunca importa (−8% a +4%).

## 3. Composição dos corpos (o achado que explica quase tudo)

População final de cada braço (voxels/músculo/osso × indivíduos) [VERIFICADO: `population_g299.jsonl`, `g899` no F, `g539` no TR]:

| s | I1 (TR g539) | I2, C2, C3 | I3, C4, I4 | F |
|---|---|---|---|---|
| 12 | 18 corpos; o maior grupo 107/7/100 ×4 | 3 corpos: 107/7/100, 105/2/103, 104/1/103 (~9/8/8) | **2 corpos: 105/2/103 e 104/1/103** (o de 7 músculos se perdeu) | 3 corpos, como I2 |
| 13 | 24 corpos | 254/180/32 ×9–10 + 2 zumbis (100/1/3, 100/12/0; C2 tem 4 corpos) | 3 corpos; o andador ×8 | 289/198/46 ×9 + 2 zumbis |
| 14 | 24 corpos | 476/336/46 ×9 + 120/2/118 ×8 + 102/2/100 ×8 | igual | igual |

**Os 5 escolhidos** [VERIFICADO: `top5.jsonl`]: s12 — I3, C4, I4 e F são **todos 105/2/103** (I2 e C3 têm 1–2 do 107/7/100); s13 — todos 254/180/32 (F: 289/198/46); s14 — todos 476/336/46.

- A seleção da régua (bank:80–84) pegou o andador sempre que ele existia: **os zumbis não contaminaram a medida** de s13 e s14.
- O travamento do corpo partiu de populações já sem andador no s12 (a g539 do TR_s12 é osso com 1–7 músculos; DIARIO e `RELATORIO_TERRENO` §0) e o mecanismo dos zumbis (energia constante por corpo + idade igual para todos → um grupo por degrau de energia no Pareto) está descrito em `PROXIMOS_PASSOS_2026-12-01.md` §1.4.
- O F_s13 partiu de um andador **diferente** (289/198/46 × 254/180/32 do I2): P3 no s13 compara dois corpos, não só dois currículos [VERIFICADO: composições acima]. Isso enfraquece P3 no s13 (o F melhor pode ser só o corpo).

## 4. Diagnóstico de estabilização (pré-registrado, §3.2; não decide nada)

Inclinação de Theil-Sen do `best_raw_mean` (o melhor da geração na pista de treino) nas últimas 100 gerações, IC 95% por bootstrap (400 reamostragens) [VERIFICADO: `estab.py` sobre `log.csv`]:

| etapa | s12 | s13 | s14 | "não estabilizou em 300"? |
|---|---|---|---|---|
| I2 | estável | **sobe** +0,78 m/100 ger. | **sobe** +3,3 | **sim (2 de 3)** |
| C2 | estável | **sobe** +1,5 | **sobe** +2,1 | sim (2 de 3) |
| C3 | estável | estável | estável | não |
| I3 | desce | desce | estável | não |
| C4 | estável | estável | estável | não |
| I4 | estável | estável | **sobe** +1,1 | não (1 de 3) |
| F (g800–899) | estável | estável | estável | não |

- Pelo critério pré-registrado, **a etapa 2 (I2) não estabilizou em 300 gerações** nas sementes com andador. As etapas 3 e 4 partiram de uma etapa 2 ainda subindo; o C3 (que só continua a etapa 2) poderia ter subido mais, e isso **favorece** o I3 na comparação P1 só se o C3 tivesse parado — não parou nem subiu (estável) [INFERÊNCIA].
- O `robust_record` é uma escada (só muda quando o recorde muda) e não serve para esta inclinação; está no script, mas não entra aqui.

## 5. Ressalvas

1. **n = 3, e s12 inerte**: a régua foi feita para 3 corpos capazes; recebeu 2. Proponho (EXPLORATÓRIO, declarado depois de ver os dados): "nas 2 sementes com corpo andador, liberar os sentidos locais deu +16% e +17%, e a visão, +15% (s13) e +16% (s14); ambos abaixo do limiar de 20%, e a visão sem uso detectável pela lesão".
2. **Comparação entre campanhas (controle positivo, PROXIMOS §1.6):** os campeões da planície, cegos e sem treino de obstáculo, fazem **5,19 m** em média (o melhor, 7,26 m) neste mesmo banco. Os melhores braços do s13 (I4 8,29; F 9,11) ficam **acima** — a frase do texto do grupo ("um corpo bom, mesmo cego e sem treino, chega perto de onde o cérebro chegou") é aproximadamente verdade para o s14 (5,4–7,6 m, perto do melhor cego de 7,26 m) e **não** para o s13. Corpos, campanhas e regras de velocidade diferentes: não é braço pareado.
3. **Lesões por zeragem** medem "entrada fora do normal" tanto quanto "uso" (§2.3).
4. **Uma simulação por pista (K = 1)**: a variação entre pistas entra; a sensibilidade caótica dentro de uma pista não (DIARIO 19/11). A diferença entre os 5 escolhidos de um braço (ex.: I3_s13: 4,64 a 8,28 m) é do tamanho dos efeitos medidos.
5. **A pista não muda entre etapas** (desenho primário, §4.2 do plano): o resultado vale para a pista calibrada, cujos obstáculos ao alcance dos bichos ficam abaixo de ~13–15 cm (censura da rampa).
6. **Extensões +100 e T1 não rodaram** (T1_s12 morto pelo A1 na g30; `SANIDADE_ALERTAS.log`).

## 6. O que isso permite dizer na apresentação

- **Permitido:** "Testamos a ideia do professor de liberar um sentido por vez, com controles para separar o sentido novo de simplesmente evoluir mais. Pela régua escrita antes, nenhum efeito apareceu: os ganhos ficaram entre −7% e +17%, e a visão, quando tapada com a imagem de uma pista plana, não fez falta. O que ajudou foi dar um cérebro ao corpo (+21% e +64% nas duas sementes em que havia um corpo que anda). Na terceira semente, a evolução anterior tinha deixado só blocos de osso com 1 ou 2 músculos, e nenhum controle consegue mover isso."
- **Proibido:** "o incremental funciona" / "não funciona" (n = 3, s12 inerte); "a visão ajuda"; "um por vez é melhor (ou pior) que tudo junto"; qualquer número da GPU como resultado.
