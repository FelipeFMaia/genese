# Auditoria pré-lançamento: sentidos e cérebro (O Auditor, 2026-11-27)

> Escopo pedido: (1) o código segue o plano `docs/PLANO_SENTIDOS_2026-11-27.md` nos pontos críticos; (2) o risco T9 (energia criada); (3) o equilíbrio que não distingue "de cabeça para baixo"; (4) as filas e a régua da campanha RECOMENDADA (piloto + CF + CO, sem ablações, A1 sem correção).
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Nada foi lançado, nenhum código foi alterado. Rodei na CPU, com `nice`: `build-coder/genese-tests testBrainSafety` (o teste usa 3 threads fixas, uma a mais que o combinado; durou menos de 2 min) e dois programas pequenos de balanço de energia no diretório temporário, ligados à `build-coder/libgenese_core.a`.

## Veredito: **APROVADO COM CONDIÇÕES**

O código segue o plano nos pontos que podem invalidar a campanha. Os portões passaram e o T9 não é uma brecha que a evolução possa explorar (medido abaixo). Não há motivo para mexer no executável congelado.

As condições tratam de três coisas: a **frase** que a campanha sem ablações consegue sustentar, a **ordem** de lançamento e uma **armadilha na análise**.

### Condições

| # | quando | condição | onde |
|---|---|---|---|
| **C1** | antes de lançar | **Reescrever a régua para a campanha sem ablações.** A primária do CF passa a ser "**o cérebro** (controle em malha fechada) ajudou", e não "os sentidos ajudaram". A frase sobre os sentidos só entra por um critério de lesão escrito antes (proposta abaixo). Registrar a aprovação **explícita** do Felipe a essa régua no DIARIO. Até aqui ele escolheu a campanha, mas a §5.1, item 5, pede a aprovação da régua. | `docs/PLANO_SENTIDOS_2026-11-27.md:580-606` (em especial a linha 582) |
| **C2** | lançamento | **Lançar só o piloto primeiro.** CF e CO saem depois de aplicada a regra da §5.2, porque as duas filas trazem `--brain completa` fixo. Se a "média" vencer, é preciso editar essas linhas. | `experiments/sentidos_piloto_jobs.txt:8-10`; `experiments/sentidos_CF_jobs.txt:9-15`; `experiments/sentidos_CO_jobs.txt:8-11` |
| **C3** | durante o piloto, custo zero | (a) `exeMd5=500b09191e63c2829a6aecb5c982e7a9` no `config.txt` das SENS_p11. A fila usa `$BIN`, e o GATE confere os arquivos congelados, não o `$BIN`. Um executável antigo, porém, recusa `--brain` e `--fixed-body` ("argumento desconhecido", `apps/evolve/main.cpp:246`), então o erro não passaria em silêncio. (b) A linha da geração 0 do `log.csv` das SENS_p11 tem de ser igual à do `runs/TR_p11`, sem `seconds`. É o "portão contra o TR_p11" que o plano pedia (§5.2, ressalva) e que o relatório do Coder não traz: o TR_p11 saiu de outro executável (`exeMd5=3e6a75ae…`). | `runs/SENS_p11_*/config.txt`, `runs/TR_p11/log.csv` |
| **C4** | antes de qualquer número da análise | **Não rodar `terreno_campanha.py` com a ferramenta padrão nas rodadas com cérebro.** O padrão é `runs/terreno_analise/terreno_cpu` [VERIFICADO: `analysis/terreno_campanha.py:52-53`], compilado em 26/11 às 17:55, antes dos sentidos. O leitor antigo de genoma não confere `"version"` [VERIFICADO: `git show antes-sentidos:core/genome/cppn.cpp`, sem nenhuma ocorrência de "version" em `fromJson`]. Ele avaliaria os SENS **cegos, sem aviso** [INFERÊNCIA: ignora a chave `brain`; é o risco R4 do plano]. Usar `TERRENO_CPU=runs/sentidos_analise/terreno_cpu_sentidos`, a ferramenta que o `experiments/sentidos_analise.sh` compila contra a biblioteca congelada, **nos dois braços** (TR e SENS), ou pôr no script a mesma conferência de md5. | `analysis/terreno_campanha.py:53` |

**Proposta para a C1, a lesão pré-registrada.** No CF, para cada corpo b, L_b = (intacto − visão de pista plana) ÷ intacto, média dos 5 escolhidos no banco 40–59, em CPU double.
- "**Ele usa a visão**" se L_b ≥ 20% nos 3 corpos (o mesmo limiar da primária).
- As lesões de tato e de mensagens zeradas tiram a rede da distribuição em que ela evoluiu, então ficam só **descritivas**.
- Sem isso, a frase honesta é: "o cérebro ajudou; não separamos se foi por sentir ou pela forma da onda".

## Achados

### 1. [ALTO] A objeção da "onda mais rica" é grande, e a campanha sem ablações não a responde
- **Evidência [VERIFICADO: programa `e.cpp` no diretório temporário, quadrúpede feito à mão, planície, 8 s, mesmo `SimParams`].** Um δ adversário (±2 alternando a cada decisão, ou seja, onda quase quadrada a 7,5 Hz dentro do clip ±A) injeta **11.190 J** de trabalho líquido muscular, contra **874 J** do seno cego a 2 Hz e 1.505 J a 4 Hz. São 12,8 vezes mais trabalho com a **mesma** amplitude.
- **Impacto.** O cérebro pode ganhar distância só com a forma da onda, e o plano já previa isso (§3.1, ressalva). O braço "CF-sem-sentidos" era o controle dessa objeção, e o Felipe o cortou.
- **Recomendação.** A condição C1. Ela não custa GPU: as lesões rodam na CPU (~1 h por braço, segundo o plano).
- Recomendo também acrescentar ao CSV do `analysis/terreno_cpu.cpp` (que é código de análise, não o congelado) o **trabalho muscular** e o **custo de transporte** (já calculados em `EvalResult`, PROJETO §4.4). Assim, a apresentação poderá dizer quanto do ganho veio com mais trabalho.

### 2. [MÉDIO → resolvido] T9: não é uma brecha que a evolução possa explorar
Pergunta (2). Reproduzi o T9 [VERIFICADO: `genese-tests testBrainSafety`, 2 verificações, 0 falhas]:
- quadrúpede, saída 0,3: 0,677 J;
- quadrúpede, saída 1,0: 2,559 J;
- lagarta: negativa.

Depois medi o que o teste não mede [VERIFICADO: programas `b.cpp` e `b2.cpp`, mesmos genomas e sementes do teste].

**(a) O "pior" é um pico transitório no começo, e não uma bomba de energia.** Nos dois piores casos (escala 1,0 e escala 3,0, semente 1), o máximo é atingido antes de t = 4 s e não cresce depois. O balanço E − E₀ − W fica cada vez **mais negativo**, ou seja, o sistema dissipa:

| caso | t = 4 s | t = 8 s | t = 12 s | t = 16 s |
|---|---|---|---|---|
| escala 1,0 | −201 J | −412 J | −621 J | −830 J |
| escala 3,0 | −37 J | −79 J | −116 J | −154 J |

**(b) O pico não se converte em locomoção.** O caso de 3,08 J **não anda** (0,002 m em 8 s). O que anda mais (1,01 m) cria 0,47 J, o mesmo que o cego (0,49 J).

**(c) Escala.** O pico de 0,4 a 3 J é de 0,03% a 0,6% do trabalho líquido dos músculos (400 a 1.400 J em 8 s). O δ adversário quase quadrado cria **0,40 J**, menos que o cego.

**Conclusão [INFERÊNCIA a partir de (a) a (c)].** É um erro de medida, limitado no tempo, num estado tensionado. Não é energia de graça acumulável, e não pede mitigação no executável.
- O detector V2 (centro de massa > 5 m/s) não foi feito para pegar isso e não precisa pegar.
- O relatório do Coder (§E1–E2, achado 2) diz que "a validação em pistas inéditas é a defesa". Isso não vale para um artefato numérico, que existe igual na CPU double. O argumento certo é (a) a (c).
- **Recomendação (BAIXO, depois da campanha):** trocar o critério do T9 de "pior pico" para "balanço no fim + inclinação" (`tests/test_core.cpp:2382`) e rodar os 100 corpos que o plano pedia (o teste roda 8).

### 3. [BAIXO] O equilíbrio não distingue "em pé" de "de cabeça para baixo"
Pergunta (3).
- **Evidência.** `g[0]` e `g[1]` são as projeções horizontais de û [VERIFICADO: `core/control/brain_math.hpp:210-211`]. Em pé, os dois valem (0, 0); de cabeça para baixo também. Além disso, 30° e 150° de inclinação dão o mesmo par (sen 30° = sen 150°).
- **Importa pouco nesta campanha [INFERÊNCIA].** A informação não se perdeu: cada voxel recebe a sua identidade de repouso Y e o próprio tato e altura sobre o chão (`localSenses`). "Voxel do topo tocando o chão" significa "virado", e as mensagens espalham isso pelo corpo.
- Mudar agora alteraria o `BrainSpec` e invalidaria os portões e o congelado. **Não mexer.**
- Para a próxima versão, acrescentar û_y como 9º sentido global, e registrar a limitação no texto.

### 4. [BAIXO] A síntese faz a mediana de cérebros sem correspondência entre si
Cada indivíduo novo tem a camada oculta aleatória do próprio fluxo (`brainInit` com fluxo = id) [VERIFICADO: `core/evo/neat.cpp`, `makeRandom`]. Na CO, a mediana elemento a elemento de redes sem parentesco é uma rede sem sentido.
- É inofensivo: é um candidato por geração e segue o plano §3.9.
- Fica como nota para a interpretação da linhagem ("origem = síntese").

### 5. O código segue o plano nos pontos críticos (pergunta 1)
- **Atuação residual.** `scaleWithDelta` implementa exatamente `1 + A·(rampa·clip(sen+δ, min(−1,sen), max(1,sen)))`, com δ = 2·tanh(z) [VERIFICADO: `core/control/open_loop.hpp`, diff; `brain.cpp` grava `2.0 * out[0]`, e `out[o] = btanh(acc)`]. O ramo novo de `updateMuscleScales` interpola com frac = (sub0 + j + 1)/total, e o ramo cego é a linha antiga [VERIFICADO: diff de `soft_body.cpp`]. A GPU (`muscleScaleB`/`muscleScaleAtDelta`) é cópia literal [VERIFICADO: diff de `physics_gpu.cuh`].
- **Mensagens.** O voxel recebe no lado d a saída que o vizinho na direção d escreveu no lado d^1, com buffer duplo por paridade da decisão. A memória é lida do buffer anterior [VERIFICADO: `core/control/brain.cpp`, `think`]. Isso confere com a §3.5.
- **Fábrica.** `evaluateOne`, `robustNotes` e o avaliador da GPU passam por `makeCreature`/`DeviceBrain` [VERIFICADO: diff de `neat.cpp` e `gpu_eval.cu`]. Os `controllerFor` que sobraram estão só em zoo, trackcal, reeval e inspect, e encerram o programa com cérebro [VERIFICADO: grep]. Nenhum caminho da evolução na GPU avalia cego em silêncio.
- **Mutação em 3 partes.** Um só `u`: corpo se u < 0,5; cérebro se u ≥ 1 − brainShare (só com cérebro); senão, ritmo. A idade não zera na mutação de cérebro [VERIFICADO: diff de `cppn.cpp`]. No CF, `--fixed-body` põe bodyShare = 0, brainShare = 0,5, sem imigrantes e sem genocídio, **depois** de ler os argumentos [VERIFICADO: `apps/evolve/main.cpp:332-347`].
- **Portões e testes.** Não reexecutei os portões da GPU (proibido usar a GPU). Confio nos md5 do relatório do Coder (portões 1, 2 e antigo; T4 com 12/12 bit a bit em double) [NÃO VERIFICADO por mim]. O md5 do congelado confere com `experiments/sentidos.md5`, nos 4 arquivos [VERIFICADO: `md5sum`].

### 6. As filas batem com a campanha recomendada (pergunta 4)
- **Piloto.** Linha do `TR_p11` + `--brain completa|media`, semente 11, 100 gerações [VERIFICADO: o `config.txt` do TR_p11 difere do TR_s12 só em nome, semente, gerações, savePopAt e proveniência].
- **CO.** SENS_s12 e s13, 540 gerações, a linha do TR_s13 em `terreno_s13_s14_jobs.txt` mais `--brain completa`, com os mesmos argumentos (só a ordem de `--track-spec` muda) [VERIFICADO].
- **CF.** 3 corpos × 2 braços, 400 gerações, sementes 112, 113 e 114, iguais nos dois braços de cada corpo [VERIFICADO]. Os três genomas são **idênticos** (JSON) aos ids 5715, 11986 e 14494 das populações do TR, sem bloco de cérebro [VERIFICADO: comparação com `runs/TR_s1x/population_g*.jsonl`]. Os ids conferem com `runs/terreno_analise_seguinte.out` (linhas 8, 49, 115, 126, 137).
- As pistas do banco de teste (`testTrackSeed`) têm marca própria, separada das de validação [VERIFICADO: `core/evo/neat.hpp:91-93`].
- **As ablações não estão em nenhuma das 3 filas** [VERIFICADO].
- Há um GATE de md5 em cada fila [VERIFICADO].

## Economias indevidas
- **O corte das ablações** (achado 1). A economia é razoável **só** se a frase for rebaixada (C1). As lesões não custam GPU e recuperam parte da resposta.
- **T9 com 8 corpos em vez de 100.** Sensata para a suíte, mas o plano pedia 100. Vale fazer uma vez, fora da suíte.

## O que está bem feito
- O caminho cego é provado intocado por byte a byte em três portões, e não por argumento.
- O cérebro mudo é igual ao cego também na GPU float (48/48).
- O leitor novo recusa versões desconhecidas, e os avaliadores sem suporte encerram o programa.
- Os corpos do CF são exatamente os genomas das populações.
- As filas são coerentes, uma a uma, com a linha do TR.

## Perguntas
1. O Felipe aceita a frase "o cérebro ajudou" como primária, com "ele usa a visão" condicionada à lesão (C1)?
2. Se o piloto mostrar ganho só no início e a "média" empatar, a regra fica com a completa. Os 25% da regra foram aprovados também?
3. Para a apresentação, o trabalho muscular entra junto da distância (achado 1)? Sem ele, um revisor pergunta: "o bicho anda mais porque gasta 10 vezes mais?".

## Plano
1. C1 (texto e aprovação) → lançar **só** o piloto → C3 na primeira hora.
2. Aplicar a regra da §5.2 → CO + CF.
3. Análise com C4 → lesões na CPU → só então qualquer número.
