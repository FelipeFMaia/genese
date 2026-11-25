# Relatório da campanha longa 2a: limiar × corrigido, sementes 12 a 17 (O Auditor, 2026-11-22)

> A régua está pré-registrada em `docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md` §4.5, com o adendo de 19/11 (as distâncias vêm da S2-f, com perturbação de frequência).
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Estatística: **PRIMÁRIA** (pré-registrada, α = 0,05, um teste), **SECUNDÁRIA** (pré-registrada), **EXPLORATÓRIA**, **DESCRITIVA**. Mann-Whitney exato bilateral (6 × 6); δ de Cliff; HL com IC de 95% por bootstrap (10.000 reamostragens, semente 20261119).
> Scripts (só leitura): `lg_sd.py`, `lg_famstat.py`, `lg_desc.py` e `hamm_sl.cpp`, em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/`.
> **Estado (atualizado em 24/11):** COMPLETO, exceto a secundária (4) (S3 até g_2B), que não foi rodada (§10.5). As distâncias pela S2-f (D_B, D_2B, D_final), a inflação e o "até onde" estão na **§10**, que substitui os números provisórios da §6 (K = 1). Script: `analysis/lg_distancias.py`.

---

## 1. Resumo

1. **A replicação do P2 deu certo (PRIMÁRIA).** Com sementes novas, o limiar volta a manter mais silhuetas distintas entre os bons: SD **9,20 contra 3,93**, U = 4, **p = 0,026**, δ = +0,78, HL = +5,25 [2,95; 10,97].
   - No E2 foi 8,16 contra 3,04, com HL +4,99. **O tamanho do efeito se repetiu.**
   - Juntando as 12 sementes de cada braço (EXPLORATÓRIA): p = 0,0002; o limiar tem mais formas em 132 dos 144 pares.
2. **O efeito persiste com o dobro do orçamento (SECUNDÁRIA):** SD de 8,81 contra 3,72 na janela de 12.999 a 25.998 avaliações; p = 0,015, HL = +4,75 [1,78; 7,05].
3. **Mas é diversidade "fina" (SECUNDÁRIA):**
   - famílias de forma com r = 10 células: 5,9 contra 2,5 em B (p = 0,030);
   - famílias com r = 50 células: 2,2 contra 1,8 em B (p = 0,26) e 1,4 contra 1,5 em 2B (p = 0,82).
   - **Em "modelos de corpo" realmente diferentes, os dois braços convergem para 1 ou 2 famílias.** É a mesma leitura exploratória do E2, agora confirmada como secundária pré-registrada.
4. **"Até onde chega" (DESCRITIVA, provisória, K = 1 na CPU):**
   - da geração 500 à 1.499, o recorde do limiar sobe +1,3 a +4,2 m por semente (mediana de +3,2 m, ~+13%);
   - os campeões finais ficam entre 24,7 e 36,2 m em 20 s;
   - o corrigido, de 500 a 999: +0,1 a +3,1 m.
   - Rendimento decrescente, como previsto. Os números definitivos virão da S2-f.
   - **Atualização (24/11, S2-f, §10):** o ganho de g_B (~480) a 1.499 é de **+2,3 a +2,6 m (mediana; ~9 a 11%)**, positivo nas 6 sementes; o provisório acima superestimava. Mediana do melhor bicho até 1.499: **27,6 m**; o melhor de 6 sementes: **36,17 m** (estável, CV 0,000). D_2B, limiar × corrigido: 25,70 × 26,39 m, p = 1,0, HL −0,03 [−2,96; +6,33]: sem diferença.

---

## 2. Validade técnica [VERIFICADO]

- **12 rodadas terminadas com código 0** e a confirmação na CPU feita (`runs/longa_jobs.log`; 13 "código 0", contando o portão).
- **Executável congelado:** md5 `922c2a63…` = o do E2 (`runs/bin_longa/`, `experiments/campanha_longa.md5`). Os processos rodaram a partir de `runs/bin_longa/` (`pgrep` de 19/11).
- **Portão de identidade:** as 40 primeiras gerações da E2_lim_s6 foram reproduzidas (19/11, 10:19).
- **`config.txt` das 12 rodadas:**
  - sementes de 12 a 17;
  - 1.500 gerações no limiar e 1.000 no corrigido;
  - `protectThreshold` 0,004 no limiar e 0 no corrigido;
  - `robustRecordK` 3, `synthMode` pareto, `synthAge` median, `genocidePatience` 50, `afpoNewGen` 0;
  - piso 0,10, força 0,20, `centerFalloff` 0.
- **Cortes:**
  - g_B (12.999 avaliações) fica entre as gerações 476 e 480;
  - g_2B (25.998) fica entre 951 e 957;
  - todas as rodadas passam de 2B: o corrigido termina com ~27,3 mil avaliações e o limiar, com ~40,9 mil.

---

## 3. Primária: a replicação do P2

| SD na janela de 6.500 a 12.999 avaliações | s12 | s13 | s14 | s15 | s16 | s17 | Mediana |
|---|---|---|---|---|---|---|---|
| limiar | 7,63 | 8,06 | 8,93 | 16,79 | 9,48 | 14,03 | **9,20** |
| corrigido | 12,11 | 4,95 | 3,19 | 2,92 | 2,27 | 4,66 | 3,93 |

**U = 4, p = 0,0260 < 0,05: REPLICADO.** δ = +0,78; HL = +5,25 [2,95; 10,97].

- O script é a lógica de `analysis/e2_sd.py` (mesmo filtro de 50%, mesma janela), com as sementes 12 a 17 e os prefixos `LG_`.
- **Ressalva honesta:** com n = 6, o p da replicação (0,026) é mais fraco que o do E2 (0,0087). A LG_corr_s12 (12,1) ficou acima de 4 das 6 rodadas do limiar. O efeito é consistente em tamanho (HL de +5 nos dois), mas não é "separação total".

---

## 4. Secundárias de forma (completas)

| Métrica (mediana) | Janela | limiar | corrigido | U | p | HL [IC 95%] |
|---|---|---|---|---|---|---|
| SD | 2B (12.999 a 25.998) | 8,81 | 3,72 | 3 | **0,015** | +4,75 [1,78; 7,05] |
| famílias, r = 10 | B | 5,88 | 2,52 | 4,5 | **0,030** | +2,96 [0,90; 7,67] |
| famílias, r = 10 | 2B | 3,96 | 2,97 | 10 | 0,22 | +1,73 [−0,28; 4,77] |
| famílias, r = 50 | B | 2,17 | 1,81 | 10,5 | 0,26 | +0,46 [−0,50; 2,71] |
| famílias, r = 50 | 2B | 1,39 | 1,45 | 16 | 0,82 | −0,04 [−0,43; 1,89] |

- **Método:** snapshots a cada 10 gerações dentro de cada janela; bons = nota ≥ 50% do melhor; distância de Hamming da ocupação; componentes por ligação simples.
- **Leitura** [INFERÊNCIA]:
  - O limiar mantém muitas **variantes** da forma dominante: silhuetas diferentes em 5 a 50 células.
  - Ele **não** mantém mais **modelos** de corpo diferentes. Com o tempo, as variantes também se aproximam: as famílias com r = 10 caem de 5,9 para 4,0.
  - É uma diversidade útil para a busca local, mas não é a "radiação" que o Felipe quer ver.
- O S3 do E2 (forma dos melhores) não mostrou diferença de ramificação, e um terço dos melhores corpos enche a caixa 10³ inteira (RELATORIO_E2 §10).

---

## 5. O que depende da S2-f: os comandos (para o orquestrador lançar)

**Ferramenta:** `runs/bin_reeval/genese-reeval-f` (cópia congelada). A escolha das populações foi conferida com `--dry-run`, sem simulação [VERIFICADO]:
- `--budget 25998` usa a `population_g950` nas 12 rodadas;
- o padrão (12.999) usa a g470 ou a g480;
- o "fim" usa a `population.jsonl` (geração 1.499 ou 999), **desde que** o `--budget` seja o total de avaliações da própria rodada. Um `--budget` acima do total faz a rodada ser ignorada; testei, e o resultado é "0 rodadas".

**Na ordem de prioridade, todos com a máquina livre (4 threads):**

```bash
# 1) D_2B (SECUNDÁRIA pré-registrada): S2-f na população g950 — 300 indivíduos × 10 = 3.000 simulações
nice -n 19 runs/bin_reeval/genese-reeval-f runs/LG_{lim,corr}_s{12..17} --budget 25998 --k 10 --perturb freq --out s2f_2B_k10.csv --threads 4

# 2) D_final (DESCRITIVA pré-registrada; inclui o corrigido na g999 para comparação) — 3.000 simulações
for r in runs/LG_{lim,corr}_s{12..17}; do BU=$(tail -1 $r/log.csv | cut -d, -f12); nice -n 19 runs/bin_reeval/genese-reeval-f $r --budget $BU --k 10 --perturb freq --out s2f_fim_k10.csv --threads 4; done

# 3) D_B (EXPLORATÓRIA: replica a "distância sem perda" do E2) — 3.000 simulações
nice -n 19 runs/bin_reeval/genese-reeval-f runs/LG_{lim,corr}_s{12..17} --k 10 --perturb freq --out s2f_B_k10.csv --threads 4

# 4) "Até onde chega o limiar" (DESCRITIVA): o melhor bicho de TODAS as populações salvas, em dois estágios como a S3
#    estágio 1: K = 1 em todas as silhuetas distintas (604 + 971 + 655 + 1.569 + 882 + 1.003 = 5.684 simulações)
for r in runs/LG_lim_s{12..17}; do BU=$(tail -1 $r/log.csv | cut -d, -f12); nice -n 19 runs/bin_reeval/genese-reeval-f $r --budget $BU --gens all --dedupe-silhouette --k 1 --out ate_k1.csv --threads 4; done
#    estágio 2: K = 10 com frequência + pés nas 15 melhores pela CPU (6 × 15 × 11 ≈ 990 simulações)
for r in runs/LG_lim_s{12..17}; do BU=$(tail -1 $r/log.csv | cut -d, -f12); nice -n 19 runs/bin_reeval/genese-reeval-f $r --budget $BU --gens all --dedupe-silhouette --rank-by ate_k1.csv --top 15 --k 10 --perturb freq --feet --out ate_f_k10.csv --threads 4; done
```

**Tempo:** ~15.700 simulações de ~4 s ÷ 4 threads ≈ **4,4 h** com a máquina livre. Conte de 5 a 6 h por causa do aquecimento do notebook [INFERÊNCIA a partir dos 3,9 s por simulação medidos pelo Coder].
- Os itens 1 e 2 (as distâncias pré-registradas) levam ~1,7 h.
- A ferramenta é retomável: se for interrompida, basta rodar o mesmo comando de novo.

**Desvio declarado em relação à §4.5:** a régua dizia "D_final + K = 10 nos 10 melhores campeões distintos pela CPU K = 1". O item 4 substitui essa parte por "as 15 melhores silhuetas de todas as populações salvas", que cobre os campeões que ficaram 10 gerações ou mais. O motivo é que a ferramenta lê populações e não o `best.jsonl`. É um desvio numa métrica **descritiva**, declarado antes de ver os resultados.

**O que vou calcular quando terminar:**
- **D_2B:** o maior valor médio por rodada, limiar × corrigido (SECUNDÁRIA, com o HL e o IC);
- **D_B:** a mesma conta (EXPLORATÓRIA);
- **D_final:** as medianas por braço (DESCRITIVA);
- **inflação da amostra:** em 2B e no fim, a nota da GPU do 1º da população (`nota_registrada`) menos a média da S2-f dele, e a fração de indivíduos com nota da GPU > 1,5 × a média da S2-f;
- **"até onde":** o melhor bicho estável (CV < 5%) de cada semente, com retrato, forma, ramificação e pés. São os candidatos ao site.

---

## 6. Distância provisória (DESCRITIVA, K = 1 na CPU, campeões do `confirmacao_cpu.csv`) [VERIFICADO: `lg_desc.py`]

Recorde robusto (CPU, K = 3 por translação, que equivale a K ≈ 1):

| Recorde robusto (m) | g250 | g500 | g750 | g1000 | g1250 | g1499 |
|---|---|---|---|---|---|---|
| limiar s12 | 20,1 | 23,2 | 23,2 | 24,4 | 25,9 | 26,0 |
| limiar s13 | 21,1 | 23,4 | 23,9 | 24,4 | 24,6 | 24,7 |
| limiar s14 | 15,9 | 24,1 | 26,0 | 26,0 | 26,2 | 27,6 |
| limiar s15 | 23,8 | 27,9 | 27,9 | 27,9 | 31,7 | 32,1 |
| limiar s16 | 21,9 | 24,9 | 25,2 | 26,2 | 28,3 | 28,7 |
| limiar s17 | 30,1 | 34,3 | 36,1 | 36,1 | 36,1 | **36,2** |
| corrigido (g250 / g500 / g750 / g999) | 18,6 a 26,7 | 19,6 a 26,7 | 19,7 a 27,7 | 19,7 a 29,8 | — | — |

**Melhor campeão na CPU (K = 1):**

| Corte | limiar (mediana) | corrigido (mediana) |
|---|---|---|
| até g_B | 24,6 | 25,9 |
| até g_2B | 25,6 | 26,4 |

- Não há sinal de diferença. Isso é provisório: K = 1, e o "maior" carrega a maldição do vencedor.
- Inválidos na CPU: 0 a 2 por rodada (de 33 a 85 campeões).
- Genocídios: 17 a 24 no limiar (em 1.500 gerações) e 13 a 16 no corrigido (em 1.000).
- Nós ocultos do melhor no fim: 26 a 46 no limiar e 17 a 39 no corrigido. A rede continua crescendo; não há sinal de bloqueio pelo `afpoNewGen` desligado.

---

## 7. Leitura geral (E2 + campanha longa)

**O que se sustenta agora:**
- "O limiar de proteção (só zera a idade quem muda a silhueta) mantém cerca de **2,5×** mais silhuetas distintas entre os bons." Isso foi visto em duas campanhas independentes (p = 0,0087 e p = 0,026; juntas, p = 0,0002) e persiste com o dobro do orçamento.

**O que ainda não se sustenta:**
- que isso dê **modelos de corpo** diferentes: as famílias com r = 50 não diferem;
- que dê corpos mais ramificados: o S3 não mostra diferença;
- que custe ou ganhe distância: a S2-f está pendente, e o provisório não mostra diferença.

**Para o objetivo do Felipe** [INFERÊNCIA]: o limiar entra no protocolo final, porque é barato e replicado. Mas a "cara de bicho" e a variedade de modelos não vão sair do AFPO. Os dados apontam duas alavancas:
- **(a) a grade e a representação:** um terço dos melhores enche a caixa 10³; falta a queda radial e/ou uma grade maior;
- **(b) a qualidade-diversidade com eixos de forma (E3).**

O plano em ordem está na §9.

---

## 8. Em linguagem simples (para o Felipe)

- **O que testamos de novo:** a mudança na "categoria estreante". Só ganha a vaga de estreante quem muda a carroceria, e não quem só repinta o carro. Fizemos isso com 6 sorteios iniciais **novos**, que ninguém tinha visto, e deixamos as rodadas correrem o dobro e o triplo do tempo.
- **O resultado se repetiu:** de novo, a versão com a regra nova tem mais ou menos o dobro e meio de formas diferentes entre os bons, e a vantagem continua com o dobro do tempo. Um resultado que se repete com sorteios novos é muito mais forte que um resultado único. É como repetir um experimento de laboratório e obter a mesma coisa.
- **O "mas":** olhando com uma lupa mais grossa, essas formas são **variações do mesmo modelo** (o mesmo carro com para-choques e retrovisores diferentes). Quando contamos só os "modelos" realmente diferentes, as duas versões ficam com 1 ou 2 modelos. A regra nova deixa a oficina mais criativa nos detalhes, mas não inventa carros novos.
- **Quanto anda o bicho com mais tempo:** triplicando as gerações, o melhor bicho de cada sorteio ganhou em média ~3 m (~13%). O melhor de todos chegou a ~36 m em 20 s. É como um atleta que já treinou muito: cada mês extra dá um ganho menor. Esses números ainda vão ser confirmados com 10 provas por bicho.
- **O que isso diz sobre o próximo passo:** para ver bichos com "pernas" e de "espécies" diferentes, o problema está no tamanho da "forma de bolo" (um terço dos campeões enche a caixa inteira, como um pão que cresceu até a borda da forma) e no jeito de premiar a variedade (o MAP-Elites, que guarda o melhor de cada tipo de corpo). Não adianta mexer mais na categoria estreante.

---

## 9. Próximos passos recomendados (em ordem)

1. **Agora (CPU, ~5 h):** os comandos da §5. Depois, eu completo as §5 e §6 com os números da S2-f, a inflação e os candidatos ao site.
2. **GPU livre, em paralelo:** o experimento de forma, barato e só na planície.
   - Braços: o limiar com `--falloff k` e/ou com grade 12³, contra o limiar de base. As LG_lim cortadas em B servem de controle se as sementes forem 12 a 17.
   - Métricas: famílias com r = 50, ramificação e a fração de corpos que enchem a caixa.
   - Antes de rodar, preciso de uma régua escrita e do valor de k justificado: a galeria sem física mostra a fração de corpos encostados nas paredes em função de k.
3. **O experimento "reavaliação dos sobreviventes + auditoria por frequência"** (RELATORIO_E2 §5, item 4), ~14 h de GPU, quando o Coder tiver o código com teste de identidade.
4. **O E3 (MAP-Elites com eixos de forma)**, que é o candidato mais forte para a "variedade de modelos".

**Pergunta para o Felipe:** com o calendário (o site começa em 25/11), qual dos passos 2 a 4 entra antes da fase 3 (terreno e sentidos)? A minha ordem é 2 (dá para fazer em ~1 dia de GPU e responde à pergunta da "cara de bicho"), depois 3, e o E3 se der tempo.

---

## 10. Conclusão com a S2-f (acrescentada em 24/11; O Auditor)

> Dados: `runs/LG_{lim,corr}_s{12..17}/s2f_{B,2B,fim}_k10.csv`, `ate_k1.csv`, `ate_f_k10.csv` e, para o corte em g_B do "até onde", `s3_k1.csv` e `s3_f_k10.csv` (rodados para a régua do SH_f8 com o mesmo protocolo de dois estágios).
> Script: `analysis/lg_distancias.py` (só leitura).
> S2-f = CPU em double (o mesmo código do site), K = 10: k = 0 é a avaliação exata, que é o número que o site mostra (n0); k = 1..9 multiplicam a frequência por (1 ± d), com |d| em [10⁻⁹, 10⁻⁸].

### 10.1 Integridade [VERIFICADO]

- **Todos os arquivos estão completos:** linhas = ids distintos = "esperados" = "feitos" do `_resumo.csv`, sem bytes nulos.
- **O caso da queda de 23/11** (`LG_lim_s17/ate_k1.csv`) tem 1.003 linhas, 1.003 ids distintos e 1.003 esperados, igual à contagem prevista na §5 antes de rodar.
- **As 24 linhas completas que sobraram do arquivo corrompido** (cópia em `scratchpad/ate_k1_s17_corrompido.csv`; 199 bytes nulos) são **idênticas, byte a byte**, às linhas dos mesmos ids no arquivo final. A retomada não duplicou nem alterou nada.
- **O estágio 2 (`ate_f_k10.csv`, 16:36) foi gerado depois de o estágio 1 estar completo (15:48).**

### 10.2 Distâncias pela régua (maior média S2-f da população, por semente 12..17)

| Corte | Braço | s12 | s13 | s14 | s15 | s16 | s17 | Mediana |
|---|---|---|---|---|---|---|---|---|
| D_B (g470/480), EXPLORATÓRIA | limiar | 23,29 | 23,16 | 24,19 | 27,67 | 24,93 | 34,33 | **24,56** |
| | corrigido | 26,16 | 25,61 | 21,50 | 19,29 | 26,57 | 26,24 | **25,89** |
| D_2B (g950), **SECUNDÁRIA** | limiar | 23,63 | 24,44 | 25,92 | 26,81 | 25,48 | 36,12 | **25,70** |
| | corrigido | 26,59 | 26,19 | 22,19 | 19,61 | 27,27 | 29,79 | **26,39** |
| D_final, DESCRITIVA | limiar (g1499) | 24,93 | 24,65 | 27,63 | 32,34 | 28,47 | 36,17 | **28,05** |
| | corrigido (g999) | 26,59 | 26,07 | 22,29 | 19,58 | 27,27 | 29,79 | **26,33** |

| Comparação (limiar − corrigido) | U | p | δ | HL [IC 95%] |
|---|---|---|---|---|
| D_2B (SECUNDÁRIA pré-registrada) | 18 | 1,00 | 0,00 | −0,03 [−2,96; +6,33] |
| D_B (EXPLORATÓRIA) | 16 | 0,82 | +0,11 | +1,47 [−2,45; +7,76] |
| D_final (DESCRITIVA; orçamentos diferentes: ~41 mil × ~27 mil avaliações) | 10 | 0,24 | +0,44 | +2,59 [−1,67; +8,90] |

- **Leitura:**
  - **nenhuma diferença de distância entre o limiar e o corrigido**, em nenhum corte;
  - nenhuma perda demonstrada (todos os IC incluem o zero), e a não-inferioridade também não é demonstrável com n = 6;
  - confirma a leitura do E2: "mais silhuetas, sem perda demonstrada no melhor bicho".
- **Os melhores de cada corte são quase todos estáveis:** CV ≤ 1,5%, exceto o D_final do limiar na s12 (CV 0,050) e o D_B do corrigido na s17 (CV 0,043). Em todos os 36, o n0 (o número do site) difere da média em menos de 0,5 m.

### 10.3 Inflação da amostra (emenda ii) e fantasmas (DESCRITIVAS)

- **O 1º da população pela nota da GPU, menos a média S2-f dele:**
  - limiar: de −0,8 a +3,3 m nos 18 pontos (6 sementes × 3 cortes), com a s12 sempre entre +3,0 e +3,3 (um corpo instável no topo, CV ~0,10);
  - corrigido: de −0,1 a +1,0 m, exceto **um** ponto, a LG_corr_s15 em g999: GPU 19,81 m contra S2-f 7,90 m (2,5×).
  - **Pontos com inflação acima de 50%: 1 de 36.**
- **Fração dos 25 com nota da GPU > 1,5 × a S2-f:** de 0 a 0,16 no limiar e de 0 a 0,28 no corrigido (o máximo é a corr_s17 em g999).
- **Gerações com fantasma no topo** (`confirmacao_cpu.csv`, K = 1: CPU < 50% da GPU, ou inválido na CPU), ao longo de toda a rodada:
  - limiar: 0 / 0 / 0,043 / 0 / 0,002 / 0,019;
  - corrigido: 0 / 0 / 0,006 / 0,050 / 0 / 0.
  - **O fenômeno é raro e se concentra em poucas rodadas**, o que é coerente com o resultado da validação RE (`docs/RELATORIO_RE_SH_2026-11-24.md` §2.4).

### 10.4 "Até onde" a melhor configuração chega de verdade (limiar, DESCRITIVA)

Protocolo de dois estágios: o melhor indivíduo de cada silhueta distinta em todas as populações salvas; CPU K = 1; as 15 melhores silhuetas, depois K = 10 por frequência (com pés). É o desvio declarado na §5. O mesmo protocolo restrito a g ≤ g_B dá o ponto de partida.

| Semente | Melhor até g_B (~480) | Melhor até g1499 [id, geração; n0 = site; CV] | Ganho | Melhor **estável** (CV < 5%) e forma |
|---|---|---|---|---|
| s12 | 23,29 | 24,17 [34071, g1250; n0 25,79; CV 0,090] | +0,88 (+3,8%) | 23,98 m: id 21590, 200 voxels, ramificação 0,09, pés 1,2 |
| s13 | 23,16 | 24,65 [39249, g1450; 24,65; 0,000] | +1,49 (+6,4%) | o mesmo; 184 voxels, ramificação 0,28, pés 1,3 |
| s14 | 23,93 | 27,63 [34884, g1280; 27,63; 0,000] | +3,70 (+15,5%) | o mesmo; 192 voxels, ramificação 0,19, pés 0,9 |
| s15 | 27,67 | 32,34 [40123, g1470; 31,92; 0,006] | +4,67 (+16,9%) | o mesmo; 186 voxels, ramificação 0,34, pés 4,0 |
| s16 | 24,93 | 27,64 [40620, g1490; 27,64; 0,000] | +2,71 (+10,9%) | o mesmo; 524 voxels, ramificação 0,20, pés 9,7 |
| s17 | 34,33 | **36,17** [38418, g1410; **36,17**; 0,000] | +1,84 (+5,4%) | o mesmo; 149 voxels, ramificação 0,26, pés 1,1 |
| **Mediana** | 24,43 | **27,63** | **+2,28 (~8,7%)** | 27,63 |

- **Resposta à pergunta central:**
  - a melhor configuração (o limiar), com 1.500 gerações, chega a uma **mediana de 27,6 m em 20 s (~1,4 m/s)** pela média de 10 avaliações na CPU em double;
  - o melhor das 6 sementes faz **36,17 m (~1,8 m/s)**, perfeitamente estável: CV 0,000 e n0 = média = 36,17 m, que é exatamente o número que o site vai mostrar (LG_lim_s17, id 38418, geração 1.410, 149 voxels);
  - lembrar que o "melhor de 6" carrega a maldição do vencedor entre sementes.
- **Quanto se ganha da geração ~500 à 1.499:**
  - pelo protocolo acima, **+2,28 m (mediana; de +0,9 a +4,7 m; ~9%)**;
  - pela régua das populações (D_final − D_B), **+2,64 m (de +1,5 a +4,7; ~11%)**;
  - positivo nas 6 sementes nos dois cálculos. O corrigido, de g_B a g999: +0,58 m (mediana).
  - O provisório da §6 (+3,2 m, ~13%, K = 1 por translação) **superestimava o ganho em ~0,6 a 0,9 m** [VERIFICADO: comparação das duas tabelas].
  - **É um rendimento decrescente:** ~0,23 m a cada 100 gerações depois da geração 500, contra ~24 m nas primeiras ~480 [INFERÊNCIA aritmética].
- **De onde vem o ganho:**
  - em 5 das 6 sementes, o melhor do fim tem uma **silhueta diferente** do melhor de g_B. A busca continuou mudando o corpo, e não só o ritmo;
  - em 5 das 6 sementes, a ramificação do melhor estável fica entre 0,19 e 0,34 (a s12, 0,09); nenhum é um "bicho com membros" pelas medidas.
- **Ressalvas:**
  - **o n0 está dentro da média:** a média K = 10 do estágio 2 inclui o n0, que foi a nota usada para escolher as 15 melhores no estágio 1. Há, portanto, um pequeno viés para cima (até 1/10 da inflação do n0). Nos campeões estáveis (CV ≈ 0), o viés é desprezível;
  - **campeões sem K = 10:** o estágio 2 só tem K = 10 para as 15 melhores silhuetas pela CPU K = 1. Um campeão que ficou de fora por azar no K = 1 não aparece [INFERÊNCIA: o risco é pequeno, porque 82 dos 90 indivíduos do estágio 2 têm CV < 5% (s12: 9 de 15; s15: 13 de 15; as outras, 15 de 15) [VERIFICADO: `ate_f_k10.csv`], então o K = 1 raramente engana].

### 10.5 O que da régua (§4.5) ficou de fora

- **A secundária (4), "o S3 nos 5 melhores corpos distintos até g_2B", NÃO foi rodada.**
  - Comando, nos dois braços:
    1. `--budget 25998 --gens all --dedupe-silhouette --k 1 --out s3_2B_k1.csv`;
    2. depois, `--rank-by s3_2B_k1.csv --top 15 --k 10 --perturb freq --feet --out s3_2B_f_k10.csv`.
  - Custo estimado: ~3.800 silhuetas no limiar até g950 (contadas no `ate_k1.csv`; no corrigido, um número semelhante [NÃO VERIFICADO]), ~9.500 simulações, ~2,6 h com 4 threads livres.
  - Expectativa [INFERÊNCIA]: sem diferença, porque o S3 do E2 e o de g_B não mostraram diferença de ramificação. **Pela regra de não mudar a régua, ela fica registrada como "pendente", e não como "não significativa".**
- **"K = 10 nos 10 melhores campeões distintos pela CPU K = 1":** foi substituído (desvio declarado na §5, antes dos dados) pelo protocolo da §10.4.
- **O `hamm_sl.cpp` não foi copiado para `analysis/`** (o arquivo se perdeu). Ele foi reimplementado em `analysis/forma_ocupacao.cpp` + `analysis/estat_comum.py`, e a reimplementação reproduz exatamente os valores da §4 (r = 10: 5,88 × 2,52; r = 50: 2,17 × 1,81 em B) [VERIFICADO].

### 10.6 Em linguagem simples (complemento da §8)

- **As provas oficiais, refeitas 10 vezes por bicho no computador** (do mesmo jeito que o site faz), confirmam o que se via:
  - triplicar o tempo de evolução rende ~2,3 a 2,6 m a mais no melhor bicho de cada sorteio (~10%);
  - o melhor bicho típico anda ~27,6 m em 20 s;
  - o recordista, ~36 m, sempre a mesma coisa nas 10 provas.
- **A regra nova da "categoria estreante" não custou distância:** com ou sem ela, os melhores andam o mesmo.
- **O ganho com mais tempo existe, mas é pequeno:** como o atleta que já treinou muito, cada mês extra rende pouco. Para bichos mais rápidos ou mais "bicho", gastar mais gerações não é o caminho; o caminho é mudar o que o bicho pode ser (§7 e §9).
