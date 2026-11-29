# Relatório do Coder: evolução incremental (etapas, corpo travado, transição de cérebro, pistas pareadas, retomada exata), 2026-11-29

> Especificação: `docs/PLANO_INCREMENTAL_2026-11-29.md` (§2, §5, §6, §9) mais o pedido do Orquestrador/Felipe (síntese por grupo ligada, parâmetros de linha de comando para as decisões abertas, 300 gerações por etapa **e extensão de +100 por retomada exata**).
> **Nada foi lançado.** Tag do código anterior: `antes-incremental`. Commits (todos em português, sem atribuição, sem push): E1 `f865956`, E2 `2d634f5`, E3 `0a33b04`, E4 `80fccce`, E5 `dd3a316`, E4b (checkpoint e retomada) `fad3278`, E7a (filas) `ca57c1e`, E7b (congelamento, relatório, diário).
> Rótulos: tudo o que está com número foi rodado por mim nesta sessão; **[NÃO TESTADO]** marca o que não foi.

## 1. O que foi feito

| etapa | o que entrou | onde |
|---|---|---|
| E1 | `--init-pop arquivo.jsonl`: geração 0 = população de origem (genoma exato e id do arquivo, idade 0, origem `herdado`, `parentId` = o próprio id, todos reavaliados). Corpo inviável → cópia do vivo de maior `rawMean` (id novo, origem `cópia (etapa)`, `initPopReplaced`). Rastreador de inovações reserva os números de TODOS os genomas. Erros: nº de linhas ≠ `--pop`, id repetido, registro de inovações inconsistente, arquivo de rodada em pista sem `--track-per-gen` | `core/evo/stage.{hpp,cpp}`, `neat.cpp`, `apps/evolve/main.cpp` |
| E2 | `--freeze-body`: corpo travado por indivíduo, sem imigrantes nem genocídio, cérebro 50%/ritmo 50%. **Trava que aborta** (`std::abort`): filho = grade de materiais do pai; síntese = grade da geração 0. **Síntese por grupo** (`--synth-group`, padrão 1 com `--freeze-body`): consenso só do maior grupo de corpos idênticos (empate: menor id mínimo), corpo copiado do membro de menor id | idem |
| E3 | `brainRelease` (liberar sentidos: colunas novas em zero exato; visão reinicializada num fluxo `BRAINVIS`; mascarar de novo = erro) e **identidade na partida** (cada indivíduo simulado antes e depois, mesma pista e avaliador; notas iguais bit a bit ou aborta; `identidadeEtapa=OK n=25`) | `core/control/brain.{hpp,cpp}`, `neat.cpp`; `gpu/sim_batch.cu` (`--release-test`, `--release-control`) |
| E4 | `--track-seed S --track-gen-offset G0`: pista da geração g = `trackSeedForGeneration(S, G0 + g)` | `neat.hpp`, `run_config.hpp`, `main.cpp` |
| E4b | **`--save-state-at` e `--resume`**: checkpoint do estado COMPLETO (PCG32 com o normal guardado, rastreador, população com todos os campos em hexadecimal exato, recorde, contadores) e retomada exata na pasta nova (cópia da origem + gerações novas; a origem fica intacta; compatível com o `fila.sh`). O `config.txt` novo é conferido chave a chave contra o da origem | `neat.cpp` (`saveState/loadState`), `rng.hpp`, `cppn.{hpp,cpp}`, `main.cpp` |
| E5 | `analysis/sanidade.py` S1–S10, `analysis/sanidade_teste.py` (testa o testador), `terreno_cpu --track-set`, `experiments/incremental_analise.{sh,py}`; vigia com os controles I3↔C3 e I4↔C4; `lancar.sh` aceita linhas com `--resume` | `analysis/`, `experiments/` |
| E6 | portões (seção 3) | `experiments/portao_retomada.sh`, `experiments/portao_etapas.sh` |
| E7 | executável congelado, filas geradas e NÃO lançadas | `runs/bin_incremental/`, `experiments/incremental.md5`, `experiments/incremental_s1X_*.txt`, `experiments/gerar_filas_incremental.py` |

Sem nenhuma opção nova, o caminho antigo não muda nenhum bit (seção 3, P1). O `config.txt` é agora montado em memória (`open_memstream`) e gravado igual.

## 2. Decisões de código que o plano não trazia (todas [INFERÊNCIA] minha, para o Auditor conferir)

1. **S6 usa a silhueta, não o `bodyHash`.** O `bodyHash` inclui a fase dos músculos (que é do ritmo e evolui no corpo travado): um filho de mutação de ritmo mudaria o hash numa rodada sã. O S6 confere (voxels, músculos, osso) das populações salvas e a silhueta na linhagem inteira; a conferência exata da grade de materiais é a trava dentro do programa.
2. **Filas separadas por etapa** (`_A`, `_B`, `_C`, `_extA/B/C`): a fumaça do `lancar.sh` roda cada linha, e a linha da etapa seguinte precisa da população final da anterior. O orquestrador lança cada arquivo quando a etapa anterior terminou.
3. **Sementes de rodada** `2001x`, `3001x`, `4001x` lidas como 20012, 30012, 40012 (x = 12, 13, 14); `--track-seed` = a família do TR (12, 13, 14), `--track-gen-offset` = 540, 840, 1140.
4. **Extensão por pasta nova** (`<braço>x`): a pasta nova recebe uma cópia da origem e continua; o `fila.sh` pula rodadas cujo `log.csv` já existe, então estender na mesma pasta não seria lançável. O `saveStateAt=` do `config.txt` da pasta nova fica com o valor da origem (cosmético).
5. **O `bodyShare` = 0 e `brainShare` = 0,5** valem também sem `--brain` (como no `--fixed-body`); sem cérebro só o ritmo evolui.
6. **Decisões abertas viraram parâmetros/anotações:** 300 gerações (decidido; +100 por `ext*`); energia como objetivo mantida (a alternativa `--afpo-objectives dist,age` **não existe** no código: não foi pedida); pré-teste da pista difícil não feito, variante I4-dif/C4-dif **fora das filas**. Está anotado no cabeçalho de cada fila.

## 3. Testes e portões (números reais)

**`genese-tests`: 5128 verificações, 0 falhas** (5043 + 85 novas). Novos: `testInitPop` (15), `testFreezeBody` (15), `testBrainRelease` (38), `testTrackSeedPaired` (6), `testResume` (9). Cada um tem um caso quebrado de propósito:
- `testFreezeBody`: 3 corpos, 200 gerações em 2 modos de síntese (1600 indivíduos cada; **escala reduzida só no teste, anunciada**: grade 6³, avaliações de 0,6 s, pop 8, CPU): 0 fora dos corpos da geração 0 e 0 sínteses com corpo estranho; a mesma rodada **sem** o grupo (defeito provocado) é abortada pela trava (SIGABRT).
- `testBrainRelease`: colunas zeradas exatamente (senses→vision: 224 pesos = 16 neurônios × 14 colunas, 0 outros mudaram; vision→open: 128 + a rede de visão reinicializada, 0 outros mudaram); 4 genomas × 3 transições, CPU double: **12 de 12 idênticas** (nota, validade, hash das posições, `maxSpeedSeen`), com 6 s e também com `GENESE_RELEASE_DURATION=20` (12 de 12); **controle** (só a máscara, sem zerar): 8 de 8 mudam; identidade na partida ponta a ponta nas 3 transições; com o "antes" adulterado a verificação aborta.
- `testResume`: 3 + 2 gerações = 5 diretas (estatísticas, auditorias, população inteira, linhagem), em 2 variantes (AFPO comum com genocídio e síntese; etapa incremental com cérebro, corpo travado e `--init-pop`).

**P1, caminho antigo intacto (GPU float, executável de desenvolvimento):**
- TR_s12, linha exata do `terreno_1semente_jobs.txt`, 41 gerações: `log.csv` (sem `seconds`, md5 78f610f6), `lineage.csv` (cf75b216), `audit.csv` (518b7583) e as populações g000–g040 **byte a byte iguais** às de `runs/TR_s12`; o `config.txt` só difere em `gens`, `savePopAt` e na proveniência.
- CF_cerebro_s12, 3 gerações: `log.csv` (e02c113a), `lineage.csv`, `audit.csv`, `population_g000` **idênticos** aos de `runs/CF_cerebro_s12` (feita pelo executável `bin_sentidos_cf`).
- Determinismo nativo × WASM: `tests/determinism_wasm.sh` (com o `genese-detcheck` WASM recompilado com o código novo, em pasta fora do repositório): **todos os casos OK, idênticos bit a bit** (planície, queda radial, pista 0 e 7, regra V2, pista espelhada calibrada, cérebro ativo e os modos ao vivo).

**P2, transições (GPU float, 3 gerações cada, `experiments/portao_etapas.sh`):** I2 (TR_s12 g539 → corpo travado, cérebro sem sentidos), I3 (do I2) e I4 (do I3): `identidadeEtapa=OK n=25` nas três; sanidade S1–S10 OK; na CPU double, 5 indivíduos × 2 pistas de cada transição têm **a mesma nota antes e depois, bit a bit** (10 de 10 simulações por transição). GPU, hash das posições (20 s, 4 criaturas, `genese-gpu-proto --release-test`): `nobrain:senses`, `senses:vision`, `vision:open` e `senses:open` **idênticos em double e em float**; controle sem zerar: **0 de 4** idênticos.
**P2b:** C3 e C4 (controles) com a sanidade `--controle` do irmão (S7: mesmas pistas por instante): OK.
**P3:** C2 (sem `--brain`), F (`--brain media`, a partir do TR) e T1 (a partir do SENS_s12, sem `--freeze-body`): sanidade OK; no T1 há 18 mutações de corpo em 3 gerações e `predationRandom=1`, `genocide=1`, sem `freezeBody` no config (**o imigrante não apareceu em 3 gerações: só sobrevive se não for dominado; o portão confere a configuração, não a ocorrência**).
**P4, custo:** I2 com a população do TR_s14 (corpos grandes), 1 rodada sozinha na GPU: **37,7, 35,2, 35,5 e 29,7 s por geração** (gerações 1 a 4). O plano estimava 85 s/geração com 2 rodadas ao mesmo tempo (≈ 42 s sozinha); a estimativa de 58 h do plano parece conservadora, mas **a medida com 2 rodadas em par não foi feita [NÃO TESTADO]**.

**Retomada exata (o pedido novo), `experiments/portao_retomada.sh`, GPU float, etapa I2 da semente 12 (init-pop, corpo travado, cérebro, pistas pareadas):** D = 5 gerações diretas; P = 3 gerações (+ checkpoint na geração 2); R = P retomada até 5. **Byte a byte iguais** D × R: `log.csv` (6 linhas, sem `seconds`, md5 cb239946), `lineage.csv` (4a724450), `audit.csv` (6afe9a51), `best.jsonl` (3b81097e), as 5 populações g000–g004 e `population.jsonl`, e `config.txt` (menos as 3 chaves de retomada); a origem P continua com 3 gerações. As gerações retomadas (3 e 4) veem as mesmas pistas da direta (`track_seed` 3458764513820540929… coluna `track_seed` igual). O mesmo portão foi **repetido com o executável congelado** (`c2d0b083…`): os mesmos md5 em todos os arquivos (cb239946, 4a724450, 6afe9a51, 3b81097e, populações b6e41fd7…ef46c742) e `PORTÃO PASSOU`. Uma linha de extensão real (`I2_s12x`, gerada pelo `gerar_filas_incremental.py`, só com o caminho do checkpoint e `--gens` trocados) retomou 3 gerações de um I2 de teste e a sanidade deu OK.

**Sanidade:** contra `runs/TR_s12`, `runs/CF_cerebro_s12` e `runs/SENS_s12` a saída do `sanidade.py` novo é **idêntica** à da versão anterior (nenhuma FALHA nova). `analysis/sanidade_teste.py`: as rodadas sãs I2, I3 e C3 dão OK e **14 casos quebrados de propósito dão FALHA com o nome certo** (S1, S2 ×2, S3 ×3, S4, S5 ×2, S6 ×2, S7, S8, S9). Um defeito meu foi achado nesses portões: S3 dava FALHA em rodadas sem cérebro (C2); corrigido antes do commit.

## 4. Como lançar (o orquestrador monta a ordem)

```
BIN=runs/bin_incremental/genese-evolve-gpu experiments/lancar.sh experiments/incremental_s12_A.txt 2 experiments/incremental.md5   # F, I2, C2, T1
# quando I2 terminou:  incremental_s12_B.txt (I3, C3);  quando I3 terminou: incremental_s12_C.txt (I4, C4)
# extensão +100 (depois da etapa):  incremental_s12_extA.txt / _extB.txt / _extC.txt
```
Análise de um braço (CPU double, recusa se o md5 não bater): `experiments/incremental_analise.sh I2_s12 2 [--gpu-check]`.

## 5. Congelamento e o que não foi testado

- **Executável congelado** (`runs/bin_incremental/`, `experiments/incremental.md5`), construído da árvore limpa do commit `ca57c1e`:
  - `genese-evolve-gpu` md5 **c2d0b083010cd18dc1705af198e1ba11**
  - `genese-gpu-check` 246422a79872382758950c28079f64ef; `genese-gpu-proto` 2d88221696cdd053edd86c5643bedea6; `libgenese_core.a` 070a8e277bc9b45200601d8db77ae92b.
- Os portões P1 a P4 rodaram com um executável de desenvolvimento **do mesmo código** (diferem só na string de proveniência do git embutida); o portão da retomada foi repetido com o congelado (seção 3). **O `incremental_analise.sh` rodou em escala pequena** sobre o I3 de teste (`--pops 2`, bancos de 2 pistas): seleção, teste, ponte, difícil, plana e as 4 lesões do nível de visão funcionaram (M = 1,648 m; validade 100%); o resumo sai em `runs/incremental_analise/<braço>/resumo.txt`.
- **[NÃO TESTADO]**: lançar de verdade qualquer fila (proibido); a fumaça do `lancar.sh` sobre as filas B, C e ext (precisam das etapas anteriores terminadas; a lógica do `--resume` na fumaça foi conferida em seco e a linha `I2_s12x` rodou à mão); `incremental_analise.sh` em escala completa (o custo de 1 a 1,5 h por braço do plano não foi medido); `--gpu-check` do script de análise; o site com genomas de etapa (o `genese-live` do site não foi recompilado; só o `genese-detcheck` WASM, em pasta fora do repositório); retomada na CPU (`genese-evolve` sem GPU) fora do `testResume`; 2 rodadas em par na GPU (P4 foi uma rodada só).
- **Riscos**: (i) o `--resume` exige os mesmos argumentos da origem (conferido), mas **não confere a GPU/driver**: se mudar, a continuação deixa de ser exatamente a de uma rodada direta; (ii) o checkpoint só existe nas rodadas lançadas com `--save-state-at` (as filas geradas já o trazem: 299 e 399); (iii) o identificador `saveStateAt=` do config da pasta estendida é o da origem; (iv) a trava do corpo compara materiais, não fases (as fases são do ritmo, que evolui).
