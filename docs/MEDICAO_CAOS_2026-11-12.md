# Medição do caos da nota (12/11/2026)

**Pergunta (AUDITORIA_CONSENSO §3):** a nota de um bicho muda muito com uma perturbação mínima? Se mais de ~20% dos genomas tiverem CV > 10%, a seleção inteira é ruidosa e o E2 deveria usar a média de K = 3 em TODA avaliação.

**Protocolo.** 5 rodadas (T2_a20_f10_s6, M_plains_s7, S_nobi_s8, S_nobi_s9, S_bi_s7) × 10 genomas da `population.jsonl` final (os 5 de maior nota gravada + 5 sorteados entre os outros 20, PCG32 de semente fixa) = **50 genomas × 10 avaliações = 500 simulações de 20 s na CPU** (double), com a configuração do `config.txt` de cada rodada (10³, planície, força 0,20, piso 10%). Avaliação 0 = exata; 1 a 9 = o mesmo corpo deslocado em x/z de 0,5 a 1 mm (as mesmas translações de `--robust-record`). Nota inválida (anti-trapaça) = 0. Dados: `runs/caos_2026-11-12.csv` (uma linha por genoma: média, desvio, CV, mín/máx, as 10 notas, métricas da avaliação exata). Código: `experiments/caos/`.

## Resultado

| Grupo | n | CV mediana | CV p75 | CV p90 | CV > 10% | CV > 25% | mín/máx (mediana) |
|---|---|---|---|---|---|---|---|
| Todos | 50 | 0,000 | 0,002 | 0,041 | **6% (3)** | 6% (3) | 1,00 |
| Top 5 por rodada | 25 | 0,000 | 0,000 | 0,014 | 0% (0) | 0% | 1,00 |
| Sorteados | 25 | 0,000 | 0,009 | 0,434 | 13% (3) | 13% (3) | 1,00 |

(2 genomas sempre inválidos têm média 0 e CV indefinido; ficam fora do CV.) Por rodada, CV > 10%: T2 1 de 10, S_nobi_s8 1, S_nobi_s9 1, M_plains 0, S_bi_s7 0. IC de Wilson 95% para 3/50: **2% a 16%**.

- **A maioria é estável:** 34 dos 48 genomas com CV definido têm CV < 0,1% (33 abaixo de 0,05%); as notas saem idênticas até a 4ª casa na maioria. Só 10 têm CV > 1% e 6 têm CV > 3%. Os top 5 de T2 oscilam 1 a 3% (notas entre 26,2 e 29,9 m para o mesmo bicho).
- **Os 3 caóticos (CV > 10%)** têm CV de 0,53 a 0,91 e são todos **"frágeis", não "ruidosos"**: perturbação os torna inválidos. T2 #13604 (GPU 28,7 m): a avaliação exata é inválida ("voxel invertido", nota 0); 2 de 10 inválidas; nas válidas, 28,2 a 29,1 m. S_nobi_s8 #13782: 4 de 10 inválidas ("velocidade impossível"), válidas de 3,4 a 5,9 m. S_nobi_s9 #13835: 1 de 10 inválida, válidas de 0,8 a 4,7 m (a única de fato ruidosa).
- **Inválidas (anti-trapaça):** 27 de 500 avaliações (5,4%), em 5 genomas; 4 delas são a avaliação exata. Dois genomas (S_nobi_s8 #13784 e #13786, 829 e 915 voxels) são inválidos nas 10 vezes ("velocidade impossível"), ou seja, estavelmente zero. Só **3 genomas (6%) mudam de válido para inválido com a perturbação**, e um deles tinha nota de GPU 28,7 m.
- **Onde se concentra (Spearman do CV com as métricas da avaliação exata, n = 50):** corpos **pequenos** (voxels ρ = −0,64; músculos −0,54), pouco ou nenhum pé no chão (terço inferior de pés: 21% com CV > 10%; os outros terços, 0%) e nota baixa (terço inferior: 21%). Tempo no ar (ρ = +0,27), tombamento e rotação não explicam. Com apenas 3 casos, é indicativo, não prova.
- A nota exata na CPU bate com a gravada pela GPU (razão mediana 1,00) para a maioria, mas há exceções grandes nos sorteados (M_plains #13769: GPU 10,7 e CPU 29,2 m).

## Decisão

**Regra combinada não é acionada:** 6% (3/50, IC até 16%) < 20% dos genomas com CV > 10%. **Para a seleção, a nota de uma avaliação só basta; o E2 NÃO precisa de K = 3 em toda avaliação.** Manter K = 3 apenas no recorde (`--robust-record 3`).

**Ressalvas honestas.** (1) As populações finais já passaram por centenas de gerações de seleção e os top 5 de M_plains são quase-clones (mesma nota até a 4ª casa), de modo que a amostra subestima o caos dos *candidatos a recorde* (maldição do vencedor): os recordes falsos da T2 (geração 346: GPU 29,0 m; CPU 2,27 / 14,9 / 6,5 m, média 7,9) mostram que, entre os candidatos, o caos existe e é grande. Isso é exatamente o que o `--robust-record` cobre. (2) A medição usa a CPU; a diferença GPU × CPU (float × double) não está aqui e é uma perturbação maior que 1 mm. (3) A fragilidade (voxel invertido/velocidade) não é pega pela média de K; ela exigiria a confirmação na CPU no fim da rodada, que já existe.

**Custo, se mesmo assim se quisesse K = 3 em toda avaliação.** O custo é proporcional a K: 3× o tempo de GPU. O plano do E2 (16 rodadas, 500 gerações × 25 ≈ 13,7 mil avaliações por rodada) estima ~2,5 a 3 dias de GPU; com K = 3, **~7,5 a 9 dias (+5 a 6 dias)**, o que estoura o cronograma. K = 2: ~5 a 6 dias. Além disso, a GPU hoje não aplica a translação (só a CPU); seria preciso implementá-la e validá-la.
