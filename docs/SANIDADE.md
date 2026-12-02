# Sanidade: o que é conferido, quando e por quem (desde 27/11)

> Criado depois que as rodadas de corpo fixo (CF) correram 4 h com o corpo sendo apagado pelas mutações sem ninguém ver (DIARIO 27/11). Regra: **nenhuma fila é lançada sem `experiments/lancar.sh`**.

## 1. Antes de lançar (`experiments/lancar.sh`)
| Verificação | Pega |
|---|---|
| Árvore limpa em core/, gpu/, apps/, wasm/, experiments/ | rodada feita com código que não está no git |
| md5 do executável = o do arquivo de md5 da campanha | executável errado ou recompilado |
| **Fumaça:** cada linha da fila por 3 gerações + `sanidade.py` | opção quebrada (o defeito do CF teria caído aqui), argumento errado, crash na partida |

## 2. Durante a rodada (`experiments/vigia.sh`, a cada 5 min; FALHA para a fila e mata a rodada)
`analysis/sanidade.py` — limites calibrados nas rodadas cegas sadias (TR_s12–s14, TR0_s12, TR_p11):
| Verificação | FALHA | AVISO |
|---|---|---|
| exeMd5 do config.txt | ≠ congelado | ausente |
| log.csv | NUL (arquivo corrompido), gerações fora de ordem, NaN/inf | — |
| mediana ≤ 0 seguida (após a geração 10) | ≥ 30 gerações | ≥ 10 |
| inválidas nas últimas 10 gerações | > 25% | > 12%, ou > 3× o controle |
| NaN + explosão acumulados | > 20 | > 5 |
| travamento | processo vivo e log parado > max(15 min, 10× s/geração) | processo sumiu antes do fim |
| populações: legíveis, com `pop` indivíduos | ilegível / tamanho errado | — |
| fração de válidos numa população | < 25% (TR sãs: mín. 36%) | < 50% |
| corpo fixo: (voxels, músculo, osso) de todos = geração 0; sem imigrante nem mutação de corpo | qualquer diferença | — |
| cérebro: bloco presente em todo genoma (e só com cérebro) | faltando / sobrando | nenhuma mutação de cérebro após 30 gerações |
| geração 0 = a do controle (o cérebro nasce mudo) | — | difere |
| disco livre | < 5 GB | < 20 GB |
| temperatura da GPU | — | ≥ 90 °C |
Alertas: `runs/<fila>.sanidade.log` e `runs/SANIDADE_ALERTAS.log`.

## 2b. Etapas da evolução incremental (desde 29/11; `analysis/sanidade.py`, ativadas pelas chaves `initPop`/`freezeBody` do config.txt)
Plano: `docs/PLANO_INCREMENTAL_2026-11-29.md` §6. Sem essas chaves nada disto roda.
| # | Verificação | FALHA | AVISO |
|---|---|---|---|
| S1 | md5 do arquivo de origem (`initPop`) = `initPopMd5` | difere | arquivo de origem ausente |
| S2 | **geração 0 = população de origem:** CPPN, frequência, força e genes globais (o genoma sem o bloco do cérebro) e os ids iguais aos do arquivo; as `initPopReplaced` cópias vêm de ids da origem | difere | — |
| S3 | **cérebro na geração 0:** sem cérebro na origem → camada de saída inteira em 0; com cérebro → todos os pesos iguais aos da origem, exceto as colunas recém-liberadas (exatamente 0) e, ao liberar a visão, a rede de visão (reinicializada) | difere | — |
| S4 | **máscara certa** em todo genoma de toda população salva = `brain.maskVision`/`brain.maskSenses` do config.txt | difere | — |
| S5 | **identidade funcional na partida:** `identidadeEtapa=OK n=<pop>` no config.txt (o programa simulou cada indivíduo antes e depois da transição, mesma pista, mesmo avaliador, e exigiu notas iguais bit a bit) | ausente ou ≠ OK | — |
| S6 | **corpo travado** (`freezeBody=1`): (voxels, músculos, osso) de todo indivíduo salvo e a **silhueta** (`silhouette_hash` do lineage.csv, em TODAS as gerações) ∈ conjunto da geração 0; origens `imigrante`, `genocídio`, `aleatório`, `predação`, `mutação (corpo)` proibidas | qualquer violação | — |
| S7 | **pistas pareadas** (`--controle` = a rodada irmã, I3×C3 ou I4×C4): no mesmo instante absoluto `trackGenOffset + geração` a `track_seed` é igual | difere | nenhum instante em comum |
| S8 | nenhum corpo inviável (0 voxels ou sem músculo) na geração 0 | > 0 | — |
| S9 | ids únicos em cada população salva; todo id que não é `herdado` > maior id da origem | violação | — |
| S10 | diversidade: corpos distintos (silhuetas) | — | 1 antes da geração 50, tendo havido mais de 1 na geração 0 |
| S11 | mutações de cérebro presentes (já existia) | — | 0 após 30 gerações |
**Desvio do plano (declarado):** o plano pedia `bodyHash` ∈ geração 0 no S6, mas o `bodyHash` inclui a FASE dos músculos, que é do ritmo e evolui no corpo travado: um filho de mutação de ritmo mudaria o hash numa rodada sã. Usa-se a silhueta (ocupação) e (voxels, músculos, osso). A conferência exata da grade de materiais é a trava DENTRO do programa (cada filho × a grade do pai; `std::abort` se diferir).
**Teste do testador:** `python3 analysis/sanidade_teste.py <pasta com I2, I3 e C3>` estraga UMA coisa por vez em cópias temporárias (md5 da origem, um gene, o cérebro na geração 0, a máscara, a linha `identidadeEtapa`, o corpo, uma origem proibida, a pista da rodada irmã, um corpo inviável, um id repetido) e exige FALHA com o nome certo; as rodadas sãs têm de dar OK.
**Controles do vigia:** I3_sN ↔ C3_sN, I4_sN ↔ C4_sN (o sufixo `x` das extensões acompanha o irmão).
**Extensão de 300 → 400 gerações (`--resume`):** `lancar.sh` aceita linhas com `--resume runs/<braço>/state_g299.ckpt`: a fumaça roda 3 gerações a mais que o checkpoint e FALHA se o checkpoint não existir. A pasta nova (`<braço>x`) é cópia da origem + as gerações novas; o programa recusa se a linha de comando não for a da origem (config.txt conferido chave a chave). Prova: `experiments/portao_retomada.sh` (3 + 2 gerações = 5 diretas, byte a byte).

## 3. Depois da rodada (já existiam)
- `experiments/terreno_analise.sh` e `experiments/sentidos_analise.sh` recusam rodar se o md5 do executável mudou; a análise usa a ferramenta compilada contra o núcleo congelado.
- `analysis/verificar_ciencia.py`: os números do site batem com os relatórios.
- Revisão do Auditor antes de qualquer conclusão.

## 4. No código (já existiam)
- `genese-tests` (todas as verificações passando antes de commit), determinismo nativo × WASM, portões de identidade byte a byte contra rodadas antigas, commit por etapa, tag antes de frente nova.

## 5. Ainda falta (pendências)
- Cópia de segurança de `runs/` (sem backup hoje).
- Integrar o vigia dentro do `fila.sh` (não dá para editar o `fila.sh` com uma fila rodando: o bash lê o script aos poucos).
- Sanidade da análise na CPU (todo genoma avaliado, inválidas por motivo) e conferência visual automática (foto do campeão a cada 100 gerações).

## 6. Laços de espera (lição de 29/11)
- `until ! pgrep -f "X"` escrito dentro de um `bash -c "..."` **nunca termina**: o próprio `bash -c` tem "X" na linha de comando e o `pgrep -f` acha a si mesmo. Em 29/11 havia 17 laços assim, de 1 a 6 dias, deixados pelos agentes e pelo orquestrador (todos mortos). Use o truque do colchete (`pgrep -f "[f]ila.sh ..."`), um arquivo de "fim", ou `ps -C <executável>`; e todo laço de espera precisa de um tempo máximo.

## 7. Ferramenta de análise compilada contra biblioteca congelada (lição de 02/12)
- Os scripts de análise compilam `analysis/terreno_cpu.cpp` com `-Icore` da árvore ATUAL contra a `libgenese_core.a` CONGELADA. Quando a árvore muda depois do congelamento (ex.: `Genome::fixedGrid`, da Natureza), a ABI quebra: `std::bad_alloc` em todo genoma (02/12, a análise de 4 braços da s14 "terminou" em segundos com código 0 enganoso). Correção no `incremental_analise.sh`: compilar com os fontes do commit do congelamento (`git archive <commit> core analysis/terreno_cpu.cpp`). O `sentidos_analise.sh` e o `terreno_analise.sh` têm o mesmo risco.
