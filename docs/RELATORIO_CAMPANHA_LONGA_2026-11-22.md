# Relatório da campanha longa 2a: limiar × corrigido, sementes 12 a 17 (O Auditor, 2026-11-22)

> A régua está pré-registrada em `docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md` §4.5, com o adendo de 19/11 (as distâncias vêm da S2-f, com perturbação de frequência).
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Estatística: **PRIMÁRIA** (pré-registrada, α = 0,05, um teste), **SECUNDÁRIA** (pré-registrada), **EXPLORATÓRIA**, **DESCRITIVA**. Mann-Whitney exato bilateral (6 × 6); δ de Cliff; HL com IC de 95% por bootstrap (10.000 reamostragens, semente 20261119).
> Scripts (só leitura): `lg_sd.py`, `lg_famstat.py`, `lg_desc.py` e `hamm_sl.cpp`, em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/`.
> **Estado:** a primária e as secundárias de forma estão completas. As distâncias (D_B, D_2B, D_final), a inflação e o "até onde" pela S2-f **dependem de reavaliação na CPU**. Os comandos estão na §5, e os números provisórios (K = 1), na §6. Este relatório será completado quando a S2-f terminar.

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
