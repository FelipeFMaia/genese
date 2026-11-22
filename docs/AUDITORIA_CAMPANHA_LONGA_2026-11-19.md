# Auditoria: resultado do E2 (SD) e especificação da campanha longa "2a" (O Auditor, 2026-11-19)

> Escopo: (1) conferir `analysis/e2_sd.py` contra a régua (`docs/AUDITORIA_E2_2026-11-12.md` §5); (2) decidir a ordem entre S2 e a campanha longa; (3) especificar a campanha longa com as linhas de job; (4) apontar o que está errado ou arriscado no resultado e no plano.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
> Tudo o que rodei foi barato e na CPU, com `nice`: o script do E2; as leituras de `log.csv`, `lineage.csv`, `audit.csv` e `confirmacao_cpu.csv`; e um programa pequeno que expressa os corpos das populações salvas (sem física) e mede distâncias de Hamming. Programas e saídas: `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/` (`hamm_sl.cpp`, `hamm_sl.txt`, `stats.py`, `s1.py`, `prelim.py`, `extra.py`, `jobs_longa.txt`). Não lancei nada, não usei a GPU e não alterei código.

---

## 1. Veredito e decisões

**O cálculo da SD segue a régua.** Rodei o script e obtive exatamente os números do DIARIO. O resultado P2 (limiar > corrigido) é real e resiste a variações da métrica [VERIFICADO]. Faltam no script o estimador de Hodges-Lehmann e o IC por bootstrap, que a régua exige "sempre". Calculei os dois: **HL = +4,98 silhuetas, IC 95% [1,9; 7,6]**. A leitura "2,7× mais formas distintas" precisa de ressalva: a SD conta como formas diferentes corpos que diferem em 1 ou 2 células, e com um critério de "forma diferente" mais exigente o efeito encolhe e deixa de ser significativo (§2, M1).

**Decisão 1, a ordem: lançar a campanha longa JÁ, em paralelo com o S2. Não esperar o S2.** Os motivos:
- **Não há sinal de que o limiar ande menos.** Pela confirmação na CPU (K = 1) dos campeões até g_B, a mediana do limiar é 25,8 m e a do corrigido, 22,5 m (Mann-Whitney p = 0,49). Contra o atual, p = 0,94; contra o puro, p = 0,73 [VERIFICADO: `confirmacao_cpu.csv` das 24 rodadas; `prelim.py`, `extra.py`]. Não é o protocolo S2 (K = 10 sobre a população salva), mas basta para descartar um déficit grande.
- **A campanha inclui o braço corrigido como controle.** Ela própria responde "o limiar anda menos?" com o dobro do orçamento. Nenhum resultado do S2 mudaria a especificação: se o S2 mostrar um déficit, a campanha mede se ele persiste.
- **A GPU está parada desde 15/11 às 07:35** [VERIFICADO: `runs/e2_jobs_p2.log`; `nvidia-smi` a 0%]. O código da fase 3 (sentidos, protocolo de pista) ainda não existe (`core/control/` só tem `open_loop.hpp`) [VERIFICADO]. Esperar o S2 (~10 a 20 h de CPU) desperdiçaria esse tempo de GPU.
- **Rodar em paralelo não distorce nada.** O S2 é na CPU, em double, determinístico e independente do nº de threads [VERIFICADO na auditoria anterior, B2 e teste 18]. As rodadas da GPU não dependem da carga da máquina: os 4 portões de identidade do E2 passaram bit a bit, mesmo com rodadas vizinhas diferentes das originais [VERIFICADO: `runs/e2_jobs.log`, "idêntica" ×4]. Só a coluna `seconds` muda, e ela não deve ser usada para comparar custos nesta campanha.

**Divisão da CPU (4 núcleos):**
- **GPU: P = 2 rodadas simultâneas.** Cada uma ocupa 1 núcleo esperando a GPU [VERIFICADO: DIARIO 2026-11-05/06, "Limitações"]. A vazão da GPU é a mesma com 2 e com 3 rodadas: ~1,6 avaliação/s nos dois casos [VERIFICADO: 324.079 avaliações em ~56,1 h de fila; no trecho com P = 2, 40.235 em 6,9 h]. Uma terceira rodada só tomaria CPU.
- **S2: `nice -n 19` com 2 threads.** Com o Felipe longe do computador (à noite), 3 threads. O `nice` garante que as threads de espera da GPU, as auditorias do recorde (nice 0) e o uso leve do Felipe têm prioridade. Custo do S2: 24 × 25 × 10 × ~24 s ≈ 40 h de CPU, ou **~20 h com 2 threads efetivas** [INFERÊNCIA a partir da régua §5.2].
- **Ordem do S2:** primeiro lim e corr, sementes 6 a 11 (a comparação P2, ~10 h); depois puro e atual.

**Decisão 2, a campanha: limiar (1.500 gerações) × corrigido (1.000 gerações), 6 sementes novas (12 a 17), P = 2.** Os detalhes estão na §4. Em resumo:
- **(a) Replicação pré-registrada do P2** com sementes independentes, no mesmo corte B = 12.999 avaliações. É o que um revisor pede para um n = 6.
- **(b) Comparação com o dobro do orçamento** (2B = 25.998 avaliações, por volta da geração 955).
- **(c) "Até onde chega" o vencedor:** o limiar continua até a geração 1.500, só como descrição.
- **Custo estimado:** ~70 h de GPU, de 53 a 88 h; termina por volta de 22/11 [INFERÊNCIA: 37 s por geração no limiar e 25 s no corrigido, medidos no E2 com 2 a 3 rodadas na GPU].

**Os 3 riscos maiores:**
1. **"Campeões-fantasma" da GPU (ALTO, novo).** Na `E2_lim_s8`, o 1º lugar da população andou **21,05 m na GPU e 1,75 m na CPU**, com as 3 notas da CPU iguais até a 2ª casa (1,7548 / 1,7531 / 1,7557): não é caos, é um artefato do float. Ele dominou a população por **199 das 500 gerações**. A população foi selecionada por um erro do simulador.
2. **Executável trocado no meio da campanha (ALTO, operacional).** O Coder está mexendo **agora** no núcleo e no CMake (`core/body/shape_metrics.*` novo, `CMakeLists.txt` e `tests/test_core.cpp` modificados) [VERIFICADO: `git status` às 09:54]. O `fila.sh` chama `./build-cuda/genese-evolve-gpu` a cada rodada nova [VERIFICADO: fila.sh, `BIN=`]. Um `cmake --build build-cuda` religa o executável, e as rodadas seguintes passariam a usar outro binário sem ninguém perceber.
3. **Expectativa de distância (MÉDIO).** O recorde robusto cresceu pouco da geração 299 à 499: mediana de +0,8 m no limiar e +1,3 m no corrigido [VERIFICADO: `log.csv`, coluna 18]. Com 1.500 gerações, o esperado é ganhar alguns metros, e não dobrar a distância [INFERÊNCIA]. O que a campanha longa pode render de mais valioso é forma e variedade, não um recorde.

---

## 2. Achados, do mais grave ao menos grave

### A1, ALTO: campeões-fantasma da GPU (artefato do float, não caos) e o número "4% de erro" desatualizado

- **Evidência.** Fiz uma varredura das linhas "campeao" com nota da GPU acima de 10 m e CPU abaixo de 50% da GPU [VERIFICADO: `confirmacao_cpu.csv`]:

| Rodada | Gerações dominadas pelo fantasma | Caso |
|---|---|---|
| E2_lim_s8 | **199** (301–499) | GPU 21,05 → CPU 1,75 m; auditoria K = 3: 1,7548 / 1,7531 / 1,7557, **estável** [VERIFICADO: `audit.csv`, geração 301, id 8167] |
| E2_atual_s11 | ~167 (196–361) | GPU 18,79 → CPU 6,80 m |
| E2_atual_s6 | 73 (346–418) | GPU 29,0 → CPU 2,27 m; K = 3 caótico (2,27 / 14,9 / 6,5) |
| lim_s9, corr_s6, atual_s9/s10, puro_s11 | 2 a 14 cada | — |

  O erro relativo médio GPU × CPU **por rodada** vai de 0,7% a **100,8%** (lim_s8) e 43,8% (atual_s6) [VERIFICADO: `runs/E2_*.confirmacao.txt`]. O PROJETO_TECNICO (§14, "erro GPU × CPU de 4% em média, até 28%") está desatualizado. A média relativa também é inflada pelos campeões de poucos metros do começo da rodada; a contagem de gerações dominadas é uma medida melhor.
- **Mecanismo.** A auditoria do recorde (`--robust-record 3`) **barrou** o fantasma como recorde, e é por isso que o recorde robusto da lim_s8 ficou em 20,6 m e não em 21,05. Mas a seleção do AFPO continua usando a nota da GPU, e o fantasma e os seus descendentes continuam na frente de Pareto [INFERÊNCIA a partir de `audit.csv` e da população final: 4 dos 25 com CPU < 50% da GPU].
- **Impacto.** Não invalida o P2: a SD conta formas, e sem a s8 o limiar continua acima do corrigido. Mas compromete (i) qualquer frase sobre distância que venha da GPU; (ii) o site, onde o campeão da lim_s8 andaria 1,75 m no WASM, e não 21 m; (iii) a credibilidade do simulador num artigo ("a evolução explora o float"); (iv) as rodadas longas, que dão mais tempo para cair num fantasma. O fantasma aparece nos dois braços da campanha, então a comparação continua justa.
- **Recomendação.**
  - **Agora (não bloqueia):** contar os fantasmas na campanha como métrica descritiva pré-registrada (§4.5).
  - **Em paralelo, barato (~1 h do Coder):** rodar o `genese-gpu-check` no id 8167 da lim_s8 em float e em double na GPU. Se o double der 1,75 m, é precisão do float, e é preciso achar o termo culpado (atrito? contato?).
  - **Antes da campanha final e do terreno:** quando a auditoria rejeitar um candidato com CPU < 50% da GPU e as K notas concordarem (CV < 5%), substituir a nota de seleção dele pela média da CPU. São ~10 linhas em `neat.cpp`, mais um teste. **Não** entra na campanha 2a: mudaria o algoritmo vencedor no meio da comparação.

### A2, ALTO (operacional): o executável pode mudar no meio da campanha

- **Evidência:** ver o risco 2 acima. O executável do E2 é `build-cuda/genese-evolve-gpu`, de 12/11 às 21:58:42, md5 `922c2a63c50c922f4704a9c456f80e1b`. Ele foi usado em todo o E2, lançado às 22:52 e nunca religado depois [VERIFICADO: `ls --time-style=full-iso`, `md5sum`, `runs/e2_jobs.log`]. O `genese-gpu-check` (usado pela confirmação) tem md5 `183bd41f9c7339a2d6a5affe83d2373d`. O binário traz SASS `sm_61` (cubin), então uma atualização do driver não recompila os kernels [VERIFICADO: `cuobjdump --list-elf`].
- **Recomendação (antes de lançar, ~15 min):**
  - (a) **Congelar:** `mkdir -p runs/bin && cp -p build-cuda/genese-evolve-gpu runs/bin/genese-evolve-gpu.922c2a63 && cp -p build-cuda/genese-gpu-check runs/bin/genese-gpu-check.183bd41f`. Em `fila.sh`, trocar para `BIN=${BIN:-./build-cuda/genese-evolve-gpu}`, e em `confirmar_cpu.py`, permitir `BIN` por variável de ambiente. Lançar com `BIN=runs/bin/genese-evolve-gpu.922c2a63`.
  - (b) **Se não quiserem editar o fila.sh:** regra explícita para o Coder: **nada de compilar em `build-cuda/` até o fim da campanha** (usar `cmake -B build-dev`). Mais o portão de md5 no início (§4.6) e um `md5sum` no fim.
  - A opção (a) é a mais segura.

### M1, MÉDIO: a SD conta micro-variações; o efeito encolhe quando "forma diferente" exige mais

- **Evidência** [VERIFICADO: `hamm_sl.cpp` sobre as 23 populações salvas de 250 a 470 de cada rodada; os "bons" são os indivíduos com nota ≥ 50% da melhor do snapshot; Hamming da ocupação (1.000 células); "famílias" = componentes conexas do grafo "distância ≤ r" (ligação simples, independe da ordem)]. A contagem de silhuetas distintas nos snapshots reproduz a SD do `lineage.csv` (lim_s6: 8,87 contra 9,18), o que confirma a coerência entre os dois arquivos.

| Métrica (mediana de 6 sementes) | limiar | corrigido | Mann-Whitney exato | HL [IC 95%] |
|---|---|---|---|---|
| SD (régua) | 8,16 | 3,04 | p = 0,0087 | +4,98 [1,9; 7,6] |
| SD com filtro de 80% (em vez de 50%) | 4,78 | 1,93 | — (limiar mín. 2,56 > corrigido em 5 de 6) | — |
| Famílias, r = 10 células | 6,11 | 2,02 | p = 0,028 | +3,8 [0,3; 5,5] |
| Famílias, r = 50 células (~10 a 20% do corpo, perto do critério de Cheney) | 2,94 | 1,35 | **p = 0,14** | +1,4 [−0,1; 2,4] |
| Famílias, r = 100 células | 1,37 | 1,09 | p = 0,07 | +0,3 [0,0; 1,4] |

  - **Caso extremo, a E2_lim_s8:** SD = 7,13, mas **uma única família** em r = 50 (1,04). São 7 silhuetas que diferem em ~2 células, todas em volta do fantasma de A1.
  - S1 (trocas de silhueta da campeã), exploratória: limiar 8,5 contra corrigido 6,5 (medianas) [VERIFICADO: `s1.py`].
- **Leitura** [INFERÊNCIA]. O limiar **reduz** a fixação, mas não a resolve: em todos os braços, a população tem de 1 a 3 "famílias" de forma com diferença de 5% da grade. A frase do DIARIO "sobrevivem ~2,7× mais formas distintas" está correta para a métrica registrada, mas precisa da ressalva de que parte são micro-variações. Para o objetivo "muita variabilidade", o AFPO com limiar sozinho não basta. O E3 (MAP-Elites com eixos de forma) continua necessário.
- **Recomendação:** acrescentar ao `e2_sd.py` o HL com IC (régua §5.3) e reportar a tabela acima como **exploratória** (não estava pré-registrada). Na campanha 2a, as famílias com r = 10 e r = 50 passam a ser **secundárias pré-registradas** (§4.5).

### M2, MÉDIO: a ferramenta do S2 tem escolhas que precisam ser fixadas antes de rodar

- **Qual população:** a régua diz "a mais próxima de g_B, com geração ≤ g_B".
  - Atual, corrigido e limiar: g_B vai de 468 a 479 [VERIFICADO: `prelim.py`], então `population_g460` (atual_s9, g_B = 468) ou `population_g470` (as outras).
  - Puro: g_B = 499, e a `population.jsonl` é a geração 499 [VERIFICADO: as notas da `population.jsonl` são as 25 notas da geração 499 no `lineage.csv` da puro_s6]. Pela regra literal, o puro usa a `population.jsonl`.
  - Decidir e registrar isso antes de abrir os resultados.
- **Validação da ferramenta antes de gastar 20 h:**
  - (i) a avaliação exata (k = 0) de 3 genomas da população final tem de reproduzir a `nota_cpu` do `confirmacao_cpu.csv` em 4 casas;
  - (ii) o resultado com 1 thread tem de ser igual ao com 3;
  - (iii) a ferramenta lê grade, piso de 0,10, força de 0,20, duração de 20 s e o mundo do `config.txt`.
- **S3 (ramificação):** a régua exige testar no bloco, na lagarta e no quadrúpede **antes de abrir os dados**. O `shape_metrics.cpp` foi criado às 09:52 de hoje [VERIFICADO: `ls`]. Registrar no DIARIO os valores nos corpos de teste antes de rodar no E2 [NÃO VERIFICADO: não sei se já foi rodado em dados do E2].

### M3, MÉDIO: um reinício da máquina deixa rodadas pela metade, e a fila as pula

- O `fila.sh` pula qualquer rodada cuja pasta já tenha `log.csv` [VERIFICADO: fila.sh]. Se o notebook travar ou reiniciar (são ~3 dias de carga máxima), as rodadas interrompidas ficam incompletas e são **puladas** no relançamento. Não há como retomar uma rodada.
- **Recomendação:** depois de qualquer queda, conferir no log se todas as rodadas têm "saiu com código 0". As interrompidas vão para `runs/_incompletas/` antes de relançar a fila.

### M4, MÉDIO: rendimento decrescente da distância (expectativa)

- A tabela do risco 3. A comparação com Cheney 2018 (~5.000 gerações, segundo o ESTUDO_EVOSORO, que não reverifiquei) mostra que 1.500 gerações continuam sendo pouco. Não prometer ao Felipe "bichos muito mais rápidos". Prometer a trajetória e as formas.

### B1, BAIXO: detalhes do script e da janela

- Os braços que fazem exatamente 12.999 avaliações na geração 499 (o puro) incluem g_B na janela; nos outros, g_B fica de fora, porque passa de 12.999. É 1 geração em ~250, desprezível, e é a leitura literal da régua.
- O script tem caminho absoluto fixo e braços e sementes fixos. Para a replicação, parametrizar as sementes (12 a 17) e os nomes (`LG_*`).
- O Holm não é impresso, mas é trivialmente satisfeito: 0,0087 ≤ 0,025 e 0,94 > 0,05.

### B2, BAIXO: outros pontos

- A confirmação na CPU roda dentro do "espaço" da rodada no `fila.sh`, e a GPU fica com uma rodada a menos por 10 a 20 min a cada fim de rodada (~3 h na campanha). Aceitável.
- Várias rodadas gravam `web/viewer/data/index.json` ao mesmo tempo (os replays dos marcos), uma condição de corrida benigna [INFERÊNCIA: `writeReplayIndex` em main.cpp].
- A GPU ficou parada de 15/11 a 19/11.

---

## 3. Economias: indevidas e sensatas

| Item | Avaliação | Motivo |
|---|---|---|
| Corrigido só até 1.000 gerações (e o limiar até 1.500) | **Sensata** | As comparações pré-registradas são em B e 2B, e as duas cabem em 1.000 gerações (27,2 avaliações por geração × 1.000 ≈ 27,2 mil ≥ 25.998). Levar o corrigido a 1.500 custa +~10 h de GPU e daria a comparação em 3B. Opção do Felipe. |
| μ = 25 | **Mantida só nesta campanha** | Mudar o μ quebraria a identidade com o vencedor do E2. Mas μ = 25 é pequeno para a diversidade (M1: de 1 a 3 famílias). Questão aberta para a campanha final (§6). |
| 6 sementes | Sensata | Com 6 × 6, U ≤ 5 dá p ≤ 0,041. Com 4 × 4, o menor p bilateral é 0,029, frágil demais para uma replicação. |
| Nota de 1 avaliação na seleção | **Indevida a médio prazo** | Pelos fantasmas (A1). A correção barata está em A1 e entra depois da 2a. |
| `--afpo-newgen` desligado | Sensata | Ver §4.3. |

---

## 4. Especificação da campanha longa 2a

### 4.1 Braços, sementes e gerações
- **LG_lim** = exatamente a configuração da E2_lim (o `config.txt` confere: `protectThreshold=0.004`, `synthMode=pareto`, `synthAge=median`, `genocidePatience=50`, `robustRecordK=3`, `afpoNewGen=0`, `centerFalloff=0`) [VERIFICADO: `runs/E2_lim_s6/config.txt`], com `--gens 1500`.
- **LG_corr** = a configuração da E2_corr, com `--gens 1000`.
- **Sementes 12 a 17**, novas e independentes das 6 a 11. Mesma semente nos dois braços: a geração 0 é **idêntica** entre corrigido e limiar e diverge na geração 1 [VERIFICADO: `lineage.csv` da corr_s6 contra a lim_s6]. É um desenho pareado.
- **Por que não repetir as sementes 6 a 11 com mais gerações:** não existe retomada (`--resume`) [VERIFICADO: opções de `apps/evolve/main.cpp`]. As primeiras 500 gerações seriam recalculadas idênticas, ~1/3 do custo jogado fora, e não haveria replicação.

### 4.2 `--save-pop-at`
- A cada 10 gerações: de 0 a 1.490 no limiar e de 0 a 990 no corrigido. Cobre g_B, g_2B e o fim.
- Custo em disco: ~5,5 MB por 500 gerações [VERIFICADO: `du` da E2_lim_s6]; menos de 0,3 GB no total.

### 4.3 `--afpo-newgen`: NÃO
- Mudaria a sequência aleatória e o alinhamento da síntese, e o braço deixaria de ser o vencedor do E2.
- A limitação que ele corrige é **branda**: quando uma divisão de nó falha porque o genoma já dividiu aquela ligação, `opAddNode` devolve `false` [VERIFICADO: cppn.cpp:226], e o laço de `varyGenomeSeparated` **tenta de novo** até o corpo ou o ritmo mudar [VERIFICADO: cppn.cpp:597–609]. O efeito é um viés leve na escolha da ligação, e não um bloqueio do crescimento. A complexidade continua crescendo no E2: nós ocultos do melhor, da geração 250 à 499, de 17 para 28 (s6), de 5 para 26 (s11) [VERIFICADO: `log.csv`, coluna 8].
- Medir no fim, como descrição: os nós ocultos ao longo das 1.500 gerações.

### 4.4 O M2 (`dropToFloor`) importa com o limiar de 0,004? NÃO
- A medida bruta e a alinhada zeram a idade em 32,7% e 32,5% das mutações de corpo [VERIFICADO na AUDITORIA_E2 §2 M2; não reverificado por mim]. Só importaria com limiar ≥ 0,07.

### 4.5 Régua da campanha (pré-registrar no DIARIO e fazer o commit ANTES de lançar)
- **Primária (replicação do P2):** a SD com o mesmo script e a mesma janela (6.500 a 12.999 avaliações), LG_lim × LG_corr, sementes 12 a 17. Mann-Whitney exato bilateral com α = 0,05 (um teste só, sem Holm), mais o HL com IC de 95% por bootstrap (10.000 reamostragens, semente 1).
- **Secundárias, pré-registradas:**
  - (1) a SD na janela de 12.999 a 25.998 avaliações;
  - (2) as famílias de forma com r = 10 e r = 50 nas mesmas janelas, pelo método de `hamm_sl.cpp` (copiar para `analysis/` com comentários);
  - (3) a **D_2B**: o protocolo S2 (CPU, K = 10, 25 genomas, o maior valor médio por rodada) na população salva mais próxima de g_2B, com geração ≤ g_2B;
  - (4) o S3 nos 5 melhores corpos distintos até g_2B.
- **Descritivas (o "até onde"):**
  - a trajetória do recorde robusto e do campeão confirmado na CPU;
  - a **D_final** do limiar (protocolo S2 na `population.jsonl` da geração 1.499, mais K = 10 nos 10 melhores campeões distintos pela CPU com K = 1);
  - os **fantasmas**: a fração de gerações em que o 1º da população tem CPU < 50% da GPU;
  - os nós ocultos;
  - a fração de inválidos na CPU.
- Reportar sempre a **mediana das 6 sementes**. O máximo só como "o melhor de 6 sementes" (há maldição do vencedor).
- **Análise só com pares completos:** se a campanha for interrompida, entram apenas as sementes com os dois braços terminados.

### 4.6 Portões e critérios de parada (operacionais, NUNCA pelo resultado)
- **Portão 0 (md5):** o executável é o do E2.
- **Portão 1 (identidade, ~20 min de GPU):** as 40 primeiras gerações da E2_lim_s6, refeitas com o executável congelado, têm de ser idênticas em `log.csv` (menos `seconds`), `lineage.csv` e `population_g030.jsonl`. Isso cobre o caminho limiar + síntese no Pareto + auditoria. Se falhar, a fila para.
  - **Ressalva:** com `--gens 40`, os marcos de replay mudam de geração. Os replays só leem o melhor [INFERÊNCIA: main.cpp, callback], então isso não deveria alterar nada. Se o portão falhar, investigar isso primeiro.
- **Depois do lançamento:** conferir o `config.txt` das duas primeiras rodadas: `protectThreshold=0.004` na LG_lim e `0.000` na LG_corr; `gens` de 1500 e 1000.
- **Parar de lançar (`touch runs/longa_jobs.STOP`):**
  - se alguma rodada sair com código ≠ 0;
  - se o disco ficar com menos de 5 GB;
  - **por calendário:** se a fase 3 precisar da GPU antes do fim. Declarar agora: a análise usa só os pares completos.
- **Não parar** por nota, SD ou fantasma: isso seria parar pelo resultado.

### 4.7 Como lançar
- Criar `experiments/portao_prefixo.sh` (o orquestrador; eu não altero código):

```bash
#!/usr/bin/env bash
# portao_prefixo.sh NOVA ANTIGA N — as N primeiras gerações (0..N-1) da rodada NOVA têm de
# ser idênticas às da ANTIGA: log.csv sem a coluna 13 (seconds), lineage.csv e a população g030.
cd "$(dirname "$0")/.." || exit 2
a=runs/$1; b=runs/$2; n=$3
diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/log.csv" | cut -d, -f1-12,14-) \
     <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/log.csv" | cut -d, -f1-12,14-) > /dev/null || { echo "portão: log.csv difere"; exit 1; }
diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/lineage.csv") <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/lineage.csv") > /dev/null || { echo "portão: lineage.csv difere"; exit 1; }
cmp -s "$a/population_g030.jsonl" "$b/population_g030.jsonl" || { echo "portão: população g030 difere"; exit 1; }
echo "portão: $1 = $2 nas $n primeiras gerações (log, linhagem, população g030)"
```

- Criar `experiments/campanha_longa.md5` com a linha `922c2a63c50c922f4704a9c456f80e1b  build-cuda/genese-evolve-gpu`. Se o binário for congelado (A2-a), usar o caminho da cópia.
- Salvar os jobs abaixo em `experiments/longa_jobs.txt` (cópia pronta em `jobs_longa.txt` no scratchpad citado no topo) e lançar com `nohup experiments/fila.sh experiments/longa_jobs.txt 2 &` (ou com `BIN=...` se o binário for congelado).
- **Duração estimada:** ~70 h, de 53 a 88 h. O limiar leva ~15 h por rodada e o corrigido ~7 h. A ordem intercala os braços por semente, para que os pares terminem juntos.

### 4.8 Linhas de job (formato `NOME | ARGUMENTOS`)

```
# Campanha longa 2a (docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md): limiar × corrigido, sementes 12 a 17.
# 0) Portão de identidade: as 40 primeiras gerações da E2_lim_s6 com o executável congelado.
GATE md5sum --status -c experiments/campanha_longa.md5
ID_lim_s6_g40 | --gpu --threads 1 --snapshot-every 50 --name ID_lim_s6_g40 --seed 6 --selection afpo --grid 10 --pop 25 --gens 40 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30
BARRIER
GATE experiments/portao_prefixo.sh ID_lim_s6_g40 E2_lim_s6 40
LG_lim_s12 | --gpu --threads 1 --snapshot-every 50 --name LG_lim_s12 --seed 12 --gens 1500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990,1000,1010,1020,1030,1040,1050,1060,1070,1080,1090,1100,1110,1120,1130,1140,1150,1160,1170,1180,1190,1200,1210,1220,1230,1240,1250,1260,1270,1280,1290,1300,1310,1320,1330,1340,1350,1360,1370,1380,1390,1400,1410,1420,1430,1440,1450,1460,1470,1480,1490
LG_corr_s12 | --gpu --threads 1 --snapshot-every 50 --name LG_corr_s12 --seed 12 --gens 1000 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990
LG_lim_s13 | --gpu --threads 1 --snapshot-every 50 --name LG_lim_s13 --seed 13 --gens 1500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990,1000,1010,1020,1030,1040,1050,1060,1070,1080,1090,1100,1110,1120,1130,1140,1150,1160,1170,1180,1190,1200,1210,1220,1230,1240,1250,1260,1270,1280,1290,1300,1310,1320,1330,1340,1350,1360,1370,1380,1390,1400,1410,1420,1430,1440,1450,1460,1470,1480,1490
LG_corr_s13 | --gpu --threads 1 --snapshot-every 50 --name LG_corr_s13 --seed 13 --gens 1000 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990
LG_lim_s14 | --gpu --threads 1 --snapshot-every 50 --name LG_lim_s14 --seed 14 --gens 1500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990,1000,1010,1020,1030,1040,1050,1060,1070,1080,1090,1100,1110,1120,1130,1140,1150,1160,1170,1180,1190,1200,1210,1220,1230,1240,1250,1260,1270,1280,1290,1300,1310,1320,1330,1340,1350,1360,1370,1380,1390,1400,1410,1420,1430,1440,1450,1460,1470,1480,1490
LG_corr_s14 | --gpu --threads 1 --snapshot-every 50 --name LG_corr_s14 --seed 14 --gens 1000 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990
LG_lim_s15 | --gpu --threads 1 --snapshot-every 50 --name LG_lim_s15 --seed 15 --gens 1500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990,1000,1010,1020,1030,1040,1050,1060,1070,1080,1090,1100,1110,1120,1130,1140,1150,1160,1170,1180,1190,1200,1210,1220,1230,1240,1250,1260,1270,1280,1290,1300,1310,1320,1330,1340,1350,1360,1370,1380,1390,1400,1410,1420,1430,1440,1450,1460,1470,1480,1490
LG_corr_s15 | --gpu --threads 1 --snapshot-every 50 --name LG_corr_s15 --seed 15 --gens 1000 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990
LG_lim_s16 | --gpu --threads 1 --snapshot-every 50 --name LG_lim_s16 --seed 16 --gens 1500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990,1000,1010,1020,1030,1040,1050,1060,1070,1080,1090,1100,1110,1120,1130,1140,1150,1160,1170,1180,1190,1200,1210,1220,1230,1240,1250,1260,1270,1280,1290,1300,1310,1320,1330,1340,1350,1360,1370,1380,1390,1400,1410,1420,1430,1440,1450,1460,1470,1480,1490
LG_corr_s16 | --gpu --threads 1 --snapshot-every 50 --name LG_corr_s16 --seed 16 --gens 1000 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990
LG_lim_s17 | --gpu --threads 1 --snapshot-every 50 --name LG_lim_s17 --seed 17 --gens 1500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990,1000,1010,1020,1030,1040,1050,1060,1070,1080,1090,1100,1110,1120,1130,1140,1150,1160,1170,1180,1190,1200,1210,1220,1230,1240,1250,1260,1270,1280,1290,1300,1310,1320,1330,1340,1350,1360,1370,1380,1390,1400,1410,1420,1430,1440,1450,1460,1470,1480,1490
LG_corr_s17 | --gpu --threads 1 --snapshot-every 50 --name LG_corr_s17 --seed 17 --gens 1000 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --save-pop-at 0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,430,440,450,460,470,480,490,500,510,520,530,540,550,560,570,580,590,600,610,620,630,640,650,660,670,680,690,700,710,720,730,740,750,760,770,780,790,800,810,820,830,840,850,860,870,880,890,900,910,920,930,940,950,960,970,980,990
```

---

## 5. O que está bem feito

- **Pré-registro respeitado:** a métrica, a janela, o corte e as duas comparações foram declarados antes, e o script os implementa sem desvio relevante [VERIFICADO: e2_sd.py contra a régua §5.1–5.3].
- **Os 4 portões de identidade de 500 gerações passaram**, e o executável novo reproduz as rodadas antigas bit a bit [VERIFICADO: `runs/e2_jobs.log`].
- **A auditoria do recorde funcionou:** barrou o fantasma da lim_s8 (rejeitado em 301; recorde aceito em 320 com 20,08 / 20,08 / 20,08) [VERIFICADO: `audit.csv`].
- **A confirmação na CPU de todas as rodadas** existe, e foi ela que permitiu achar o A1.
- **Desenho pareado** (mesma geração 0 nos braços) [VERIFICADO].

---

## 6. Conclusões que precisam de ressalva

1. **"Sobrevivem ~2,7× mais formas distintas"** (DIARIO de 19/11): é verdade para a SD. Com famílias de forma que diferem em ≥ 10 células, é ~3× (p = 0,028); com ≥ 50 células, ~2,2× e **não significativo** (p = 0,14). A lim_s8 tem 7 silhuetas e uma família só.
2. **"A proteção sem limiar contribui para a fixação"**: sim. Mas a fixação **continua**: em todos os braços, de 1 a 3 famílias com diferença de 5% da grade.
3. **PROJETO_TECNICO §14, "erro GPU × CPU de 4% em média, até 28%"**: desatualizado. No E2, a média por rodada vai de 0,7% a 100,8%, e há campeões 12× superestimados (A1).
4. **"O vencedor"** é o vencedor na SD. Na distância (K = 1, exploratório), nenhum braço difere (p de 0,49 a 0,94). A frase defensável: "**mais diversidade de forma, sem perder distância**", e o "sem perder" fica pendente do S2.

---

## 7. Perguntas abertas

1. **Felipe:** o corrigido até 1.000 (as comparações em B e 2B) ou até 1.500 (+~10 h, comparação em 3B)?
2. **Felipe e orquestrador:** se a M1 se confirmar na replicação (de 1 a 3 famílias mesmo com o limiar), a variedade que você quer ("tudo é válido") vai vir do E3 (MAP-Elites com eixos de forma) e/ou de um μ maior. Concordam em pôr o E3 como a próxima prioridade de código, em paralelo com o terreno?
3. **Coder:** o fantasma 8167 da lim_s8 é precisão do float? (GPU em double contra float, ~1 h.) Qual termo diverge?
4. **Orquestrador:** a correção "nota de seleção = média da CPU quando a auditoria rejeita com nota consistente" entra antes da primeira campanha com terreno? Lá o float, com paredes e degraus, tende a piorar [INFERÊNCIA].
5. **Felipe:** a apresentação vai mostrar distância? Se sim, todo número vem da CPU com K = 10, e nunca da GPU.
6. **Todos:** o S3 (ramificação) já foi rodado em algum dado do E2? Se foi, a régua de "testar antes de abrir os dados" se perdeu, e isso precisa ser registrado.

---

## 8. Plano recomendado, em ordem

1. **(~30 min, antes de lançar)**
   - Congelar os binários (A2) ou fixar a regra de "não compilar em `build-cuda`".
   - Criar `portao_prefixo.sh`, `campanha_longa.md5` e `longa_jobs.txt`.
   - Registrar a régua da §4.5 no DIARIO e fazer o commit (o Felipe decide sobre o commit).
2. **Lançar a fila com P = 2.** Depois do portão, conferir o `config.txt` das 2 primeiras rodadas.
3. **Validar a ferramenta do S2** (M2: k = 0 igual à `nota_cpu`; threads 1 = 3; população de g_B escolhida pela regra). Rodar com `nice -n 19`, 2 threads, na ordem lim, corr, puro, atual.
4. **Validar o S3** nos corpos feitos à mão, registrar no DIARIO e só então rodar no E2.
5. **Coder:** a investigação do fantasma 8167 (GPU em double contra float; um genoma só, convive com a campanha).
6. **Ao fim da 2a (~22/11):** a régua da §4.5. Depois, liberar a GPU para o E3 ou para o terreno, com a correção dos fantasmas e o binário com hash do git gravado no `config.txt`.

---

## Adendo (19/11, tarde): o achado do Coder sobre os fantasmas e o que muda na S2, na campanha e na leitura do E2

### 0. Correção do meu achado A1
**Eu errei no A1.** Escrevi "artefato do float, não caos", e me apoiei no K = 3 "estável" da auditoria. O Coder mostrou, e eu reproduzi, que essa estabilidade vem da perturbação usada, e não do corpo. **O fantasma é caos amostrado uma vez**, mais a maldição do vencedor. No mecanismo, valem as conclusões do Coder (DIARIO de 19/11, "Campeões-fantasma"), e não as minhas. O que continua válido do A1: o fantasma dominou 199 gerações da lim_s8, e o "erro de 4%" do PROJETO_TECNICO não representa a realidade.

Reproduzi na CPU (double, `build/libgenese_core.a`, programa `freq.cpp` no scratchpad, ~50 s) o id 8167 da `E2_lim_s8` [VERIFICADO]:

| Perturbação | Nota (m) |
|---|---|
| nenhuma | 1,7548 (= `audit.csv`) |
| frequência × (1 + 1e-13) | **10,72** |
| frequência × (1 + 1e-11 / 1e-9 / 1e-7 / 1e-5) | 3,06 / 6,97 / 6,51 / 1,91 |
| translação de 1 mm / 1 cm / **5 cm** | 1,754 / 1,770 / 1,752 |

Mesmo uma translação de **5 cm** quase não muda a nota. Na planície, a física é invariante à translação, e só o arredondamento muda. Uma mudança de 10⁻¹³ na frequência já leva o mesmo corpo de 1,75 a 10,7 m. **A translação não é uma perturbação confiável:** às vezes ela "abre" o caos (o caso da T2: 2,27 / 14,9 / 6,5 m) e às vezes não.

Também medi os 3 melhores da população final de 4 rodadas (lim_s6, corr_s8, puro_s10, atual_s7), com a avaliação exata mais 5 perturbações de frequência (|d| de 1e-9 a 5e-9) [VERIFICADO: `freq2.cpp`]:
- **12 de 12 têm CV ≤ 2,2%.** Os melhores de cada população são, em geral, corpos estáveis. A instabilidade está concentrada em alguns corpos, o que concorda com os 19% instáveis do Coder.
- Na lim_s6, a GPU dá 35,84 / 34,40 / 30,34 m e a média da CPU, 33,7 / 31,8 / 28,2 m (de −2 a −2,6 m). É a maldição do vencedor numa rodada; nas outras três, a GPU e a CPU coincidem até ±0,1 m.
- **Não verifiquei** a parte da GPU do Coder (float × double "por mola", "sem viés sistemático" em 16 genomas). Fica rotulada como relatada pelo Coder.

### 1. A S2: continua, com uma emenda, e não paro a atual
- **O que a S2 pré-registrada mede de fato.** Com a translação, as 10 notas são praticamente a mesma amostra repetida. A "média de K = 10" é, na prática, **a nota exata da CPU (K ≈ 1)**: o número reprodutível que o site (WASM) vai mostrar. Isso tem valor ("a distância no simulador de referência"), mas **não** é o que a régua queria com o K = 10, que era uma estimativa robusta ao caos. E o "maior valor por rodada" sobre 25 amostras quase únicas favorece o indivíduo de sorte [INFERÊNCIA].
- **Decisão:**
  - **(a) NÃO parar a S2 atual.** Ela é a pré-registrada, custa pouco (3,9 s por simulação, segundo o Coder) e sai como "S2, pré-registrada: a nota reprodutível da CPU".
  - **(b) Acrescentar a S2-f, uma emenda declarada,** motivada pelo mecanismo, **antes de qualquer resultado da S2 ter sido usado** (registrar isso no DIARIO, com o horário).
  - **Especificação da S2-f:**
    - mesmas populações e K = 10;
    - k = 0 é a avaliação exata (igual à S2);
    - k = 1 a 9: frequência × (1 + d_k), com |d_k| sorteado uniformemente em [1e-9; 1e-8] e sinal aleatório, por um PCG32 de semente fixa por k (como no `robustNotes`);
    - estatística primária: a mesma (o maior valor médio por rodada);
    - também reportar a mediana das 25 médias, o CV por indivíduo e a fração de inválidos.
  - **Na apresentação, a S2-f é a distância.** A S2 é "o número do site".
  - **Mudança no `genese-reeval` (o Coder faz):** uma opção `--perturb freq|translate`, com o padrão `translate` (o atual, para não mudar nada no que já roda).
  - **Validação antes de rodar:** (i) n0 da S2-f = n0 da S2; (ii) no id 8167, as notas se espalham (algo entre 1,7 e 11 m); (iii) o resultado com 1 thread é igual ao com 2.
  - **Ordem:** deixar terminar a S2 de lim e corr; depois a S2-f de lim e corr; depois as duas de puro e atual. Ou simplesmente deixar a cadeia atual terminar e enfileirar a S2-f depois. Isso só muda a hora em que a resposta do P2 sai, não o resultado.
  - **Custo:** 6.000 simulações × ~4 s ÷ 2 threads ≈ 3 a 7 h.
- **Por que |d| em [1e-9; 1e-8], e não 1e-13:** qualquer valor acima de ~1e-13 já descorrelaciona as trajetórias (no 8167, 1e-13 basta), mas fisicamente ainda é o mesmo bicho (2 × 10⁻⁸ Hz). A faixa é a mesma do teste de 16 genomas do Coder e do `--gpu-replicas`, o que permite comparar os números.

### 2. A campanha longa: continua como está, e não entra o braço com `--gpu-replicas`
- **Continuar sem mudança.** A primária é a SD, que usa a nota da GPU como filtro. O ruído do caos é o **mesmo** nos dois braços e é parte do algoritmo vencedor tal como foi testado. Não é uma confusão de variáveis. O executável está congelado, e mudar qualquer coisa agora quebraria a replicação.
- **Não acrescentar o braço `--gpu-replicas`.** Ele custa R vezes a GPU (com R = 3, a campanha passaria de ~3 para ~6 dias e invadiria a fase 3). Ele usa um binário fora do congelado: a identidade com R = 1 foi checada em só 4 gerações. E o efeito dele na evolução **não foi testado** (o próprio Coder diz isso). A comparação "limiar × limiar + réplicas", ou melhor, "limiar × limiar + reavaliação periódica dos sobreviventes" (a recomendação 2 do Coder, mais barata), é **um experimento seu**, para depois da campanha e antes da campanha final ou do terreno, com régua própria.
- **Emendas na régua da campanha (§4.5), feitas ANTES de existir qualquer dado da LG em 2B, portanto válidas:**
  - (i) as distâncias **D_2B e D_final** passam a usar a **S2-f** (perturbação de frequência). A S2 por translação vai junto, como "número do site";
  - (ii) "fantasma" passa a ser **"inflação da amostra"**: a nota da GPU do 1º da população menos a média da S2-f dele, por geração amostrada, e a fração de gerações com inflação acima de 50%;
  - (iii) o `robust_record` dos logs da LG **não** é uma distância robusta (é, na prática, K ≈ 1 na CPU). Não reportá-lo como tal.
- O critério de parada continua sendo só operacional.

### 3. O que muda na leitura do E2
- **A MEDICAO_CAOS (6% com CV > 10%) usou a mesma translação** [VERIFICADO: `docs/MEDICAO_CAOS_2026-11-12.md`, protocolo: "deslocado em x/z de 0,5 a 1 mm (as mesmas translações de `--robust-record`)"]. Ela **subestima o caos** e não pode sustentar a decisão "uma avaliação basta".
  - Com a perturbação de frequência, o Coder acha 19% instáveis (desvio > 20% da média) em 16 genomas [NÃO VERIFICADO por mim; n pequeno, a amostra são o melhor e o 13º de cada rodada].
  - É provável que a regra combinada ("> 20% com CV > 10% → K = 3 em toda avaliação") tivesse sido acionada [INFERÊNCIA; IC largo].
  - Mesmo assim, entre os melhores de cada população, o caos é raro (12 de 12 estáveis, acima).
  - **Recomendação:** refazer a medição com o mesmo desenho (50 genomas, os 5 melhores + 5 sorteados por rodada) e a perturbação de frequência. Custa ~500 × 4 s ≈ 35 min na CPU. Isso decide a regra da campanha final.
- **P1 e P2 continuam válidos.** São comparações entre braços com o mesmo ruído de seleção, e a SD conta formas, não distâncias. O que muda é o **contexto**: a seleção do E2 trabalhou com uma nota ruidosa para uma fração dos corpos, e o fantasma de 199 gerações vem da nota do pai nunca ser reavaliada no AFPO.
- **Todas as distâncias "confirmadas na CPU" do projeto até hoje** (K = 1, ou K por translação) são **uma amostra reprodutível**, e não a distância esperada do corpo. Para a maioria dos campeões finais a diferença é pequena (acima). Para os corpos instáveis, ela pode ser de 5 a 10×. A minha comparação preliminar de distância do relatório (§1) é K = 1 e continua sendo só um indício.
- **O "erro GPU × CPU de 4%" do PROJETO_TECNICO** deve virar: "sem viés sistemático do float (segundo o Coder, mediana de −0,06 m em 16 genomas), mas, por causa do caos, uma única avaliação pode diferir de 5 a 12× em ~1 a 4% dos campeões; as elites da GPU são infladas pela seleção (maldição do vencedor)".
- **Para o site e o vídeo:** escolher criaturas com média alta **e** CV baixo na S2-f. Assim, o número que o site mostra (determinístico) representa o bicho.

### 4. Perguntas novas
1. **Coder:** a auditoria do recorde com perturbação de frequência (a recomendação 1 dele) e a reavaliação periódica dos sobreviventes entram juntas num experimento pequeno (limiar × limiar + as duas) depois da campanha longa?
2. **Orquestrador:** a nova medição do caos (35 min de CPU) roda depois da S2-f? Ela decide se a campanha com terreno usa K > 1.
