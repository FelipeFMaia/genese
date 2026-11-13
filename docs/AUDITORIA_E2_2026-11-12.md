# Auditoria do E2-AFPO: código (commit 043dd88), braços e régua (Auditor 2, 2026-11-12)

> Escopo: (1) a correção do código das opções do E2; (2) a definição dos braços; (3) a régua, fixada antes de rodar; (4) o que fazer com as rodadas antigas do braço "atual". Por decisão do Felipe, μ = 25 e o protocolo da campanha final estão fora do escopo.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
> Programas de verificação (só CPU, com `nice`), todos em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/feab666a-0276-4282-9b0e-31f2e871dbad/scratchpad/`: `occalign.cpp` e `occalign2.cpp` (ocupação mudada, bruta × alinhada, sobre populações evoluídas); `old/` e `new/` (fontes de 6a0e9c6 e 043dd88 extraídas com `git archive` e compiladas à parte); `idrun/` (teste de identidade na CPU).

---

## 1. Veredito

**Os 4 braços (atual, puro, corrigido, corrigido + limiar) estão PRONTOS PARA RODAR com o executável atual, nas linhas da §6.** O código faz o que o consenso pediu. Não achei nenhum erro que invalide um resultado. Os achados abaixo são de custo, de medição ou de documentação. O que precisa ser escrito antes da **análise** (o script da régua) não precisa estar pronto antes do **lançamento**, desde que as rodadas gravem o que a régua usa. As linhas da §6 garantem isso (`--save-pop-at`).

**O ME-forma NÃO deve rodar hoje.** Não existe código para ele: `map_elites.hpp` só tem os eixos `Body` e `Gait` [VERIFICADO: core/evo/map_elites.hpp:39]. Além disso, ele não é um braço do E2. Ele responde a outra pergunta, "algoritmo de qualidade-diversidade × objetivo", que é o **E3** do PROJETO_TECNICO §12. Ele entra depois, com a mesma régua (§5.4).

**Mudanças minhas em relação ao que estava combinado:**
- **6 sementes por braço, e não 5.** São 24 rodadas, ou 8 lotes de 3, contra 7 lotes com 5 sementes: o custo extra é de 1 lote. Com 6 × 6, o menor p do Mann-Whitney cai de 0,008 para 0,002, e há margem para a correção de Holm (§5.3).
- **Refazer as 4 rodadas antigas do braço "atual"**, nas mesmas sementes, com o executável novo (§4). Elas não têm `lineage.csv`, e a métrica primária depende dele. De quebra, viram um **teste de identidade de 500 gerações** na GPU; até agora, a identidade só foi verificada em 5 gerações.
- **Limiar = 0,004, justificado pelo mecanismo, e não como "p75".** A calibração do Coder mistura pais aleatórios com pais evoluídos. Nas populações evoluídas, o p75 é 0,022 (§2, achado M2).
- **Paciência do genocídio = 50 gerações**, tirada dos dados: é o percentil 90 do intervalo entre recordes confirmados na CPU (§3).

---

## 2. Achados no código, do mais grave ao menos grave

### M1 — MÉDIO: a auditoria do recorde é registrada pelo id, e não pelo genoma; clones da síntese são reauditados

- **O que é.** `audited_` guarda **ids** [VERIFICADO: neat.cpp, bloco do recorde robusto; neat.hpp `std::set<int> audited_`]. No modo `--synth-mode pareto`, a síntese é gerada **todo ciclo** e muitas vezes é uma cópia exata de um genótipo da população. Na réplica, vi sínteses com grade de material e nota iguais às do campeão até a 6ª casa. Cada síntese tem um id novo.
- **Por que custa.** Quem detém o recorde tem uma nota da GPU tipicamente **maior** que a média da CPU que virou o recorde: o viés CPU − GPU é negativo em 10 de 10 rodadas [VERIFICADO: CONSENSO, achado 2]. Assim, um clone de síntese que sobreviva ao Pareto passa no filtro "nota da GPU > recorde robusto" e é auditado de novo (K simulações na CPU, ~24 s cada). Como a CPU é determinística, ele dá a **mesma** média e é rejeitado. Não há erro de resultado, só tempo perdido. O quanto isso acontece depende de quantas sínteses sobrevivem com a idade mediana [NÃO VERIFICADO: medir em `audit.csv` e `lineage.csv` no lote 1].
- **Recomendação:** guardar as auditorias pelo **hash do genoma** (por exemplo, FNV de `toJson()`), e não pelo id. São ~10 linhas e não mudam nenhum resultado, só o custo. **Não bloqueia o lançamento.** Se for feita depois, os braços já lançados continuam válidos: o resultado é idêntico, só o tempo muda.

### M2 — MÉDIO: a calibração do limiar mede outra população; e a medida de ocupação é inflada pelo `dropToFloor`

- **Dois problemas de medição** [VERIFICADO: `occalign`, 2.433 mutações de corpo a partir das populações finais de M_plains_s7, L500_s6, T2_a20_f10_s6, S_nobi_s8 e S_nobi_s9, com a mesma mutação do AFPO]:
  1. **Pais aleatórios × pais evoluídos.** O `--occupancy` do `genese-mutstats` junta 200 pais aleatórios com os 25 evoluídos [VERIFICADO: apps/mutstats/main.cpp, `occupancyStudy`]. Por isso o número total sai dominado pelos aleatórios: 73 a 75% de mutações só de material, p75 = 0,004. **Só com pais evoluídos:** 63,8% só de material, p50 = 0, **p75 = 0,022**, p90 = 0,136.
  2. **Artefato do `dropToFloor`.** `expressBody` desce o corpo até a camada y = 0 [VERIFICADO: cppn.cpp:524; voxel_grid.cpp:75–97]. Quando a mutação mexe na camada de baixo, o corpo inteiro desce uma célula, e `occupancyChangedFraction` conta como "mudada" toda célula deslocada, mesmo que a forma seja quase a mesma. Isso acontece em **14,4%** das mutações de corpo. A tabela compara a medida bruta com a alinhada (o mínimo sobre deslocamentos verticais):

| Limiar T | Zera a idade (bruta, como no código) | Zera a idade (alinhada) |
|---|---|---|
| 0,0005 (qualquer mudança de silhueta) | 36,2% | 36,2% |
| **0,004** | **32,7%** | **32,5%** |
| 0,02 | 25,6% | 24,0% |
| 0,07 | 16,1% | 11,1% |
| 0,20 (Cheney, sobre a grade) | 4,9% | 1,2% |

- **Leitura:** com **T = 0,004**, o artefato é desprezível (0,2 ponto). Com T ≥ 0,07, ele seria grave: cerca de 1/3 dos reinícios de idade viriam do deslocamento.
- **Outra diferença em relação a Cheney 2018:** lá, a morfologia é presença **e** material (músculo × tecido passivo) [VERIFICADO: c18.txt:190–193, "one to determine whether a cell is present [...] and one to determine whether a present voxel should be a muscle or a passive tissue cell"]. A regra literal de Cheney (mais de 20% dos voxels do corpo mudando de "destino": presença ou material) zera a idade em **26,9%** das nossas mutações de corpo. A regra só de ocupação **tira a proteção** de 6,9% das mutações de corpo, as que trocam só material mas em mais de 20% do corpo [VERIFICADO: `occalign2`]. Isso não invalida o braço, mas ele testa "**só mudança de silhueta protege**", e não "o limiar de Cheney". É assim que ele deve ser descrito na apresentação.
- **Recomendação:** usar **T = 0,004** no E2. A justificativa é o mecanismo: "a idade só zera quando a silhueta muda em 5 células ou mais; troca de material não conta". Isso desliga o canal suspeito (os 64% de mutações só de material que geram quase-clones de idade 0), é imune ao artefato e fica perto da regra de Cheney na fração de reinícios (33% contra 27%). Não chamar esse valor de "p75". Corrigir o alinhamento no `occupancyChangedFraction` **antes** de usar qualquer T ≥ 0,02 (não bloqueia o E2).

### M3 — MÉDIO: o recorde robusto compara a nota da GPU com a média da CPU (assimetria quando a GPU subestima)

- **Candidato** = nota da GPU > recorde robusto, que é uma média da CPU [VERIFICADO: neat.cpp, `if (c.fitness <= bestSoFar_ + 1e-9) break;`]. Quando a GPU **subestima** uma criatura, um avanço real nunca é auditado. Na M_plains_s7, há um caso de 10,7 m na GPU e 29,2 m na CPU [VERIFICADO: réplica].
- **Efeito:** o recorde fica mais baixo do que deveria, a estagnação dura mais e há mais genocídios e mais mutação variável **nos braços corrigidos**. Como a GPU superestima na maioria dos casos, o efeito deve ser pequeno [INFERÊNCIA].
- **Recomendação:** não mexer agora. Medir no fim: se algum indivíduo da população final tem média da CPU (K = 10, a régua) maior que o recorde robusto e nota da GPU menor, ele foi um avanço perdido. Reportar quantos.

### M4 — MÉDIO: "corrigido" muda três coisas ao mesmo tempo, e a mutação variável também

- No braço corrigido, mudam: (a) onde a síntese entra; (b) o gatilho e a paciência do genocídio; (c) o gatilho da **mutação variável**, que passa a usar o recorde robusto [VERIFICADO: neat.cpp, os dois ramos do `if (cfg_.robustRecordK <= 0)`]. Com recordes mais raros, a escala de mutação sobe com mais frequência.
- Não é um erro, porque "corrigido" foi definido como um pacote. Mas a comparação atual × corrigido mede o **pacote**, e o relatório final precisa dizer isso. A comparação limpa é **limiar × corrigido**, que difere num fator só.

### M5 — MÉDIO: os orçamentos de avaliações diferem entre os braços

- Por geração: atual = 25 filhos + 1 imigrante + 1 síntese (e +20 por genocídio); puro = 26; corrigido = 27 (+20 por genocídio). O braço puro termina com 25 + 499 × 26 = **12.999** avaliações; a M_plains_s7 terminou com 13.783 [VERIFICADO: log.csv]. As simulações da auditoria **não** entram nessa conta, o que é correto, e ficam no `audit.csv`.
- O PROJETO_TECNICO §12 exige "mesmo orçamento de avaliações por braço". **Recomendação:** a régua corta todos os braços em **B = 12.999 avaliações** (§5). Não é preciso mudar o código.

### B1 — BAIXO: os testes não cobrem a identidade nem alguns casos de borda

- O teste [18] verifica a independência do nº de threads, a monotonicidade do recorde, o avaliador "otimista" ×8 e os limiares T = 0 e T = 2 [VERIFICADO: tests/test_core.cpp, diff]. **Falta:**
  - (a) um teste de **regressão de identidade** (um hash gravado do `log.csv`/`population.jsonl` de uma rodada pequena sem opções). Hoje, a identidade foi checada só uma vez, fora dos testes;
  - (b) o limiar intermediário (é `>` estrito: T = 0,004 zera com 5 células ou mais, não com 4);
  - (c) a síntese no Pareto entrando com a idade certa e podendo morrer na seleção;
  - (d) genocídio e síntese no mesmo ciclo (no modo pareto, a síntese já passou pela seleção quando o genocídio age; a semântica está certa, mas sem teste);
  - (e) `--genocide-patience`.
- **Recomendação:** acrescentar (a) a (e) depois do lançamento. Nenhum deles muda o que roda hoje.
- **Execução dos testes:** rodei `./build/genese-tests`: **88 verificações, 0 falhas** (16,6 min com `nice`, dividindo a máquina) [VERIFICADO]. Duas saídas do teste [18] confirmam decisões desta auditoria. (i) Com a idade "do mais velho", **0** sínteses ficaram vivas ao longo da rodada de teste; com a mediana, 1. É o operador inerte previsto, por isso a mediana. (ii) As K = 3 notas robustas do corpo de teste saíram **idênticas** (0,113595 × 3): num corpo não caótico, a translação de ~1 mm não muda a nota. É o esperado, porque o K só "abre" quando há caos, mas isso significa que nenhum teste verifica que a perturbação produz variação num corpo caótico. O caso da T2 citado pelo Coder (2,27 / 14,92 / 6,53 m) é a única evidência disso [NÃO VERIFICADO por mim].

### B2 — BAIXO: outros detalhes conferidos

- **Translação mínima:** `translateXZ` desloca `x` e `xPrev`, e `evaluate(SoftBody&)` **não** recentraliza o corpo [VERIFICADO: soft_body.cpp:597–601; evaluate.cpp:35–51, 160–166]. Na planície, a nota (deslocamento horizontal em qualquer direção) não depende da translação; só o arredondamento muda, que é o que se quer. **Atenção para o futuro:** na pista, uma translação em x muda a posição em relação aos obstáculos. Lá, a perturbação tem de ser outra (por exemplo, em z, ou de fase).
- **Determinismo e threads:** cada nota da auditoria tem o seu PCG32 (semente fixa, fluxo k), escreve no seu próprio índice, e a média é somada na ordem de k [VERIFICADO: neat.cpp, `robustNotes`]. O resultado não depende do nº de threads, e o teste [18] confirma.
- **Os hashes** são calculados depois da avaliação, sem consumir números aleatórios [VERIFICADO]. **`--afpo-newgen`** muda a sequência aleatória e também o alinhamento por inovação que a síntese usa (o consenso conta genes pelo nº de inovação, e zerar o registro a cada geração separa estruturas iguais nascidas em gerações diferentes) [INFERÊNCIA a partir de neat.cpp `synthesize` e `InnovationTracker::newGeneration`]. É mais um motivo para deixá-lo **desligado em todos os braços** (§3).
- **A mutação de corpo que esgota as 1.500 tentativas** continua marcando `bodyChanged = true`, com a ocupação do último candidato [VERIFICADO: cppn.cpp:596–613]. É raro e igual em todos os braços.
- **Identidade na CPU, verificada por mim** (programas compilados à parte, 6a0e9c6 × 043dd88; grade 5, μ = 10, 80 gerações, 3 s, **calibração em escala reduzida, só para o teste de código**, semente 3): `log.csv` **idêntico** em todas as colunas antigas, exceto `seconds` (81 linhas); `best.jsonl` e `population.jsonl` **idênticos** byte a byte depois de remover as chaves novas (`id`/`parent`/`origin` no best, `parent` na população) [VERIFICADO: md5 e diff em `idrun/`]. Limite deste teste: não houve genocídio em 80 gerações. O Coder relata 2 genocídios no teste dele [NÃO VERIFICADO por mim]. A síntese depois do Pareto agiu em todas as gerações.
- **O executável da GPU** (`build-cuda/genese-evolve-gpu`, 21:58) contém as opções novas (`strings`), e as fontes do commit não mudaram depois dele [VERIFICADO: `git diff --stat 043dd88`, que sai vazio para core, apps, gpu e tests]. **Não verificado:** que a compilação da GPU foi feita exatamente a partir dessas fontes. O teste de identidade de 500 gerações do lote 1 (§4) resolve isso.

---

## 3. Definição dos braços (as decisões e o porquê)

Base comum (a configuração da M_plains_s7, da T2_a20_f10_s6 e das S_nobi): planície, 10³, 20 s, 500 gerações, μ = 25, força 0,20, piso 0,10, custos 1 / 0,35 / 0,2, AFPO com proteção, mutação variável, 1 imigrante por geração (predação randômica) [VERIFICADO: `config.txt` dessas rodadas; experiments/simetria2.sh].

| Braço | O que muda em relação à base | Pergunta |
|---|---|---|
| **atual** | nada (síntese depois do Pareto, genocídio com paciência de 20, recorde de uma avaliação, proteção sem limiar) | referência: o protocolo das rodadas antigas |
| **puro** | `--no-synth --no-genocide` (mutação variável e imigrantes mantidos) | os operadores, **como estavam**, causam a fixação da forma? (puro × atual) |
| **corrigido** | `--synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3` | os operadores corrigidos ainda fixam a forma? (corrigido × atual, um pacote) |
| **corrigido + limiar** | o corrigido + `--protect-threshold 0.004` | a proteção sem limiar é o canal principal? (limiar × corrigido, **um fator só**) |

**As decisões e o motivo de cada uma:**
- **Limiar 0,004**, e não 0,07 nem 0,20: ver M2. O 0,07 seria o "equivalente de Cheney" em unidades de corpo (20% de um corpo de ~350 voxels ≈ 70 células da grade), mas 1/3 dos seus reinícios viriam do artefato do `dropToFloor`, e ele exige o alinhamento corrigido antes. Fica como braço para depois.
- **`--afpo-newgen` desligado em todos os braços.** Ligá-lo só nos corrigidos criaria uma confusão de variáveis: ele muda a sequência aleatória, a topologia que pode crescer e o alinhamento da síntese. A limitação (até 13% das ligações impedidas de nova divisão, segundo o Coder) é a mesma em todos os braços e nas rodadas antigas, e fica registrada. Se quiserem testá-la, é outro experimento.
- **Paciência do genocídio = 50.** Nas 9 rodadas antigas de 500 gerações, o intervalo entre recordes **confirmados na CPU** (a partir da geração 50) tem p50 = 5, p75 = 24, **p90 = 46** e máximo de 264 [VERIFICADO: `confirmacao_cpu.csv`; recordes da GPU: p90 = 36]. Com 50, o genocídio só dispara quando a estagnação passa de quase todas as pausas normais. O valor de 100, sugerido antes pelo Auditor 1, arrisca o genocídio nunca disparar em 500 gerações, e aí o operador do professor não ficaria demonstrado.
- **Idade da síntese = mediana** (o padrão do Coder, e a regra do consenso). Com "a do mais velho", o clone nasce mais velho que a cópia e morre sempre, e o operador fica inerte. O número de sínteses vivas por geração vai para a régua (§5.2).
- **K = 3 no recorde.** Os recordes falsos observados erram por fatores de 2 a 13 (o caso da T2: 29,0 m na GPU contra 2,27 / 14,92 / 6,53 m na CPU, segundo o Coder; média de 7,9 m, rejeitado). K = 3 basta para barrar esse tipo de erro. A distância **reportada** não vem do recorde, e sim da régua (K = 10). **`--robust-threads 3`:** uma thread por nota. Com 3 rodadas por lote em 4 núcleos, duas auditorias simultâneas disputam a CPU; o resultado não muda (independe de threads), só o tempo.
- **Nota média de K em TODA avaliação: NÃO no E2, qualquer que seja o resultado da medição do caos.** O ruído da seleção é o mesmo nos 4 braços, então não é uma confusão de variáveis. Mudá-lo agora triplicaria o custo e tornaria o E2 diferente do protocolo que ele quer explicar. A métrica primária (silhuetas distintas) **não passa pela nota ruidosa**: é uma contagem de formas. A medição do caos decide a regra das **próximas** campanhas (terreno, radiação), com o critério do consenso (> 20% dos genomas com CV > 10% → K = 3 em tudo). **Única exceção que para o E2:** se a medição mostrar que mais da metade dos 10 melhores de cada população tem CV > 25%, a distância deixa de ser comparável e o E2 vale só pela forma. Isso deve ser dito no relatório, sem rodar de novo.
- **Sementes 6 a 11 em todos os braços.** No braço atual, as sementes 6 a 9 repetem T2_a20_f10_s6, M_plains_s7, S_nobi_s8 e S_nobi_s9 (§4). A mesma semente dá a mesma população inicial em todos os braços, porque a geração 0 é igual [INFERÊNCIA: as opções só agem da geração 1 em diante; nenhuma consome números aleatórios na geração 0].
- **`--save-pop-at` a cada 10 gerações**, para que a régua tenha os genomas dos corpos ao longo da rodada (não só da população final). Custo: ~50 arquivos de ~100 a 150 KB por rodada [INFERÊNCIA a partir do tamanho do `population.jsonl` atual].

---

## 4. As 4 rodadas antigas do braço "atual"

**Não servem como dados do E2. Refazer as quatro.** Os motivos:
1. Elas não têm `lineage.csv` nem as colunas novas. Sem isso, a métrica primária (silhuetas distintas ao longo da rodada, com o filtro de nota) e a S1 (trocas de silhueta da campeã) não podem ser calculadas. Só sobraria a população final, uma medida mais fraca e diferente da dos outros braços.
2. Elas também não têm as populações intermediárias, que a régua usa para as métricas de forma.
3. **A repetição é, ao mesmo tempo, o teste de identidade** que falta. O Coder verificou a GPU só por 5 gerações, contra um executável de hoje. A T2 e a M_plains_s7 rodaram **antes** do commit e076216 (terreno na GPU, 12/11 às 00:21), e as S_nobi depois dele. Se `E2_atual_s6..s9` reproduzirem as antigas bit a bit em 500 gerações (todas as colunas de 1 a 17 do `log.csv`, exceto `seconds`, a coluna 13), está provado que nem o terreno na GPU nem as opções novas mudaram a planície. Se só as S_nobi baterem, o terreno na GPU alterou a planície, e isso precisa ser investigado antes de qualquer comparação com rodadas antigas.
4. Custo: 4 rodadas, ~1,3 lote. Elas já fazem parte das 6 sementes do braço, então o custo extra real é zero.

---

## 5. A régua do E2 (fixada antes de rodar)

### 5.1 Orçamento e janela
- Todos os braços são cortados em **B = 12.999 avaliações** (o total do braço puro). Para cada rodada, g_B é a primeira geração com `evaluations` ≥ 12.999 (coluna 12 do `log.csv`). As simulações da auditoria não contam. Elas são reportadas à parte, e são informação a mais que só os braços corrigidos usam, só para o gatilho.
- **Janela da métrica primária:** as gerações com `evaluations` entre 6.500 e 12.999 (a segunda metade do orçamento).

### 5.2 Métricas
**Primária (uma só):**
- **SD = a média, na janela, do nº de silhuetas distintas entre os indivíduos com nota ≥ 50% da melhor nota daquela geração.** Fonte: `lineage.csv` (colunas `fitness` e `silhouette_hash`). O filtro de 50% tira os aleatórios do genocídio e os imigrantes que morrem na geração seguinte, que de outro modo inflariam a contagem dos braços com genocídio. A nota usada é a do avaliador (GPU), a mesma em todos os braços.

**Secundárias:**
- **S1, trocas de silhueta da campeã:** o nº de silhuetas distintas que ocuparam o 1º lugar da população por **≥ 5 gerações seguidas** até g_B. Fonte: `lineage.csv`.
- **S2, distância confirmada:** cada indivíduo da população salva mais próxima de g_B (≤ g_B) é reavaliado **na CPU com K = 10** (a avaliação exata + 9 translações, a mesma função `Evolution::robustNotes` com `robustRecordK = 10`). Por rodada, vale o **maior valor médio**. Custo: 25 × 10 × ~24 s ≈ 1,7 h de CPU por rodada, ~10 h para as 24 com 4 núcleos (à noite, depois da campanha). Isso também mede os "avanços perdidos" de M3.
- **S3, forma dos 5 melhores corpos distintos** (por S2, entre todas as populações salvas até g_B): ramificação (1 − volume ÷ casco convexo), pés no chão (CPU) e altura ÷ comprimento. **Atenção: a ramificação não está implementada no repositório** [VERIFICADO: `grep` sem resultado em `core/`, `apps/` e `analysis/`]. Ela precisa ser escrita, e testada no bloco, na lagarta e no quadrúpede feitos à mão, **antes de abrir os dados**.
- **S4, mecanismos** (descritivas): `age_resets ÷ body_mutations`; genocídios; sínteses vivas por geração (pela `origin` no `lineage.csv`); auditorias, recordes aceitos e rejeitados (`audit.csv`); `distinct_bodies`.

### 5.3 Estatística
- **Duas comparações primárias, declaradas agora:** **P1 = puro × atual** e **P2 = limiar × corrigido**, as duas em SD. Mann-Whitney U bilateral, n = 6 × 6, com correção de **Holm** para as duas. Com 6 × 6, U = 0 dá p = 0,0022, U = 2 dá 0,0087, U = 3 dá 0,0152, U = 4 dá 0,026 e U = 5 dá 0,041 [VERIFICADO: a distribuição exata do U, enumerando as 924 combinações]. Com Holm para 2 testes, a menor p precisa ser ≤ 0,025, ou seja, **U ≤ 3**. Com 5 × 5 seria preciso U ≤ 1 (0,016), uma separação quase total.
- **Tamanho de efeito sempre:** o δ de Cliff e o estimador de Hodges-Lehmann, com IC de 95% por bootstrap (10.000 reamostragens, semente fixa).
- Todo o resto (corrigido × atual, S1 a S4) é **exploratório**, com Holm dentro de cada família e esse rótulo no relatório.
- **Interpretação declarada antes:**
  - P1 significativa (puro > atual) → os operadores, como estavam, contribuem para a fixação.
  - P2 significativa (limiar > corrigido) → a proteção sem limiar contribui.
  - Nenhuma das duas → a fixação não se explica por esses canais, e as suspeitas passam a ser a representação (CPPN) e o objetivo de energia. Aí o ME-forma (E3) vira o diagnóstico.
  - Com n = 6, um efeito moderado pode não ser significativo. Por isso o δ e o IC são reportados sempre, e "não significativo" não pode virar "não tem efeito".

### 5.4 O ME-forma (E3), quando estiver implementado: como não "ganhar por construção"
- O mesmo orçamento B = 12.999, as mesmas sementes 6 a 11, o mesmo genoma separado e a mesma mutação, e nota = distância sem desconto (como pede o outro auditor).
- **Conjunto comparável:** de cada rodada, os **25 corpos de silhuetas distintas** com maior S2 (CPU, K = 10). No AFPO, eles saem das populações salvas a cada 10 gerações; no ME, do mapa final.
- **Primárias que NÃO são eixos do ME:**
  - (a) o nº de silhuetas distintas, nesse conjunto, com S2 ≥ **D\* = 15 m** (50% da mediana das campeãs do braço atual antigo na CPU, de 20,2 a 32,8 m [VERIFICADO: `confirmacao_cpu.csv` das 4 rodadas]);
  - (b) a diversidade de Hamming da ocupação, com os corpos alinhados pelo centro de massa;
  - (c) uma classificação **cega** "tem membros? sim/não" dos retratos embaralhados entre os braços.
- Os eixos do ME (ramificação, "vão") só como secundária, com a ressalva de que o favorecem.

---

## 6. Especificação final (para o lançamento automático)

**Executável:** `./build-cuda/genese-evolve-gpu` (o atual; contém as opções de 043dd88).
**Execução:** **lotes de 3 rodadas em paralelo, na ordem da lista** (lote 1 = linhas 1 a 3, e assim por diante). Ao fim de **cada** rodada, rodar a confirmação na CPU como nos scripts anteriores: `nice python3 experiments/confirmar_cpu.py runs/<NOME> --threads 2 > runs/<NOME>.confirmacao.txt 2>&1`.

**Portão depois do lote 1 (obrigatório; o lançador automático deve verificar):** comparar `runs/E2_atual_s7/log.csv` com `runs/M_plains_s7/log.csv` nas colunas 1–12 e 14–17 (todas, menos `seconds`), linha a linha:

`diff <(cut -d, -f1-12,14-17 runs/E2_atual_s7/log.csv) <(cut -d, -f1-12,14-17 runs/M_plains_s7/log.csv)`

Se houver **qualquer** diferença, **PARAR a campanha** (não lançar o lote 2) e chamar o orquestrador. O mesmo teste se aplica, quando cada uma terminar, a `E2_atual_s6` × `T2_a20_f10_s6`, a `E2_atual_s8` × `S_nobi_s8` e a `E2_atual_s9` × `S_nobi_s9`. Uma divergência nelas também para a campanha.

Valor de `--save-pop-at` usado em todas as linhas (abreviado como `POPS` só nesta explicação; nas linhas ele está por extenso):
`0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490`

### Jobs (NOME | ARGUMENTOS)

```
E2_atual_s7 | --gpu --threads 1 --snapshot-every 50 --name E2_atual_s7 --seed 7 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_corr_s6 | --gpu --threads 1 --snapshot-every 50 --name E2_corr_s6 --seed 6 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_lim_s6 | --gpu --threads 1 --snapshot-every 50 --name E2_lim_s6 --seed 6 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_puro_s6 | --gpu --threads 1 --snapshot-every 50 --name E2_puro_s6 --seed 6 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-synth --no-genocide --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_atual_s6 | --gpu --threads 1 --snapshot-every 50 --name E2_atual_s6 --seed 6 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_corr_s7 | --gpu --threads 1 --snapshot-every 50 --name E2_corr_s7 --seed 7 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_lim_s7 | --gpu --threads 1 --snapshot-every 50 --name E2_lim_s7 --seed 7 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_puro_s7 | --gpu --threads 1 --snapshot-every 50 --name E2_puro_s7 --seed 7 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-synth --no-genocide --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_atual_s8 | --gpu --threads 1 --snapshot-every 50 --name E2_atual_s8 --seed 8 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_corr_s8 | --gpu --threads 1 --snapshot-every 50 --name E2_corr_s8 --seed 8 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_lim_s8 | --gpu --threads 1 --snapshot-every 50 --name E2_lim_s8 --seed 8 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_puro_s8 | --gpu --threads 1 --snapshot-every 50 --name E2_puro_s8 --seed 8 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-synth --no-genocide --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_atual_s9 | --gpu --threads 1 --snapshot-every 50 --name E2_atual_s9 --seed 9 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_corr_s9 | --gpu --threads 1 --snapshot-every 50 --name E2_corr_s9 --seed 9 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_lim_s9 | --gpu --threads 1 --snapshot-every 50 --name E2_lim_s9 --seed 9 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_puro_s9 | --gpu --threads 1 --snapshot-every 50 --name E2_puro_s9 --seed 9 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-synth --no-genocide --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_atual_s10 | --gpu --threads 1 --snapshot-every 50 --name E2_atual_s10 --seed 10 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_corr_s10 | --gpu --threads 1 --snapshot-every 50 --name E2_corr_s10 --seed 10 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_lim_s10 | --gpu --threads 1 --snapshot-every 50 --name E2_lim_s10 --seed 10 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_puro_s10 | --gpu --threads 1 --snapshot-every 50 --name E2_puro_s10 --seed 10 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-synth --no-genocide --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_atual_s11 | --gpu --threads 1 --snapshot-every 50 --name E2_atual_s11 --seed 11 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_corr_s11 | --gpu --threads 1 --snapshot-every 50 --name E2_corr_s11 --seed 11 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_lim_s11 | --gpu --threads 1 --snapshot-every 50 --name E2_lim_s11 --seed 11 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
E2_puro_s11 | --gpu --threads 1 --snapshot-every 50 --name E2_puro_s11 --seed 11 --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-synth --no-genocide --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490
```

**NÃO RODAR AINDA:**
- **ME-forma (E3):** não existe código (faltam os eixos de forma em `map_elites`, o genoma separado no zoológico e a calibração dos eixos). Ele entra depois, com a régua da §5.4.
- **Qualquer braço com `--afpo-newgen`** ou com `--protect-threshold` ≥ 0,02: o segundo só depois de corrigir o alinhamento do `dropToFloor` (M2).
- **A reavaliação com K = 10 (S2)** roda só **depois** da campanha, na CPU, e precisa de uma ferramenta pequena (ler as populações salvas e chamar `robustNotes` com K = 10). Ela tem de estar escrita antes da análise.

**Custo esperado:** 8 lotes × 6 a 11 h ≈ **2,5 a 3,7 dias de GPU**. Os braços corrigidos podem ser mais lentos por causa das auditorias na CPU. **Verificar no lote 1:** o tempo total de `E2_corr_s6` e `E2_lim_s6` contra `E2_atual_s7`, e quantas linhas tem o `audit.csv`. Se os corrigidos levarem mais de 1,5× o tempo, avisar o orquestrador (não parar: o resultado não muda, só o tempo).

---

## 7. Perguntas abertas

1. **Orquestrador:** a correção de M1 (auditoria pelo genoma) entra antes do lote 2? Ela não muda nenhum resultado, então pode entrar no meio da campanha sem quebrar a comparação.
2. **Felipe:** aceita descrever o braço com limiar como "**só a mudança de forma protege**" (e não "o limiar de Cheney")? O "Cheney-like" (destino de mais de 20% dos voxels) zera a idade numa fração parecida (27% contra 33%), mas também protege as grandes trocas de material.
3. **Coder:** a ramificação (S3) e a ferramenta de K = 10 (S2) ficam prontas antes do fim do lote 8?
4. **Todos:** se P1 e P2 derem nulas, o próximo passo é o E3 (ME-forma), e não mais variações do AFPO. Concordam em registrar isso agora?
