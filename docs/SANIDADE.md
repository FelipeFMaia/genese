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
