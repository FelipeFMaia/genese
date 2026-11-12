# Auditoria completa do que já foi feito (O Auditor 1, 2026-11-12)

> Complementa, sem repetir: `AUDITORIA_ESTRATEGIA_2026-11-12.md`, a réplica (`AUDITORIA_ESTRATEGIA_REPLICA_2026-11-12.md`) e o consenso (`AUDITORIA_CONSENSO_2026-11-12.md`). O que está lá (o rejuvenescimento no AFPO, a nota caótica e a maldição do vencedor, os recordes falsos, a Lua, o n das comparações, Nadizar, o terreno, os sentidos e o plano) **não é repetido aqui**.
> Verificações feitas: `./build/genese-tests` com `nice` → **64 verificações, 0 falhas** [VERIFICADO, 12/11]; leitura focada de `core/`, `apps/evolve`, `gpu/check_eval.cpp`, `wasm/live.cpp`, `experiments/confirmar_cpu.py`, `CMakeLists.txt`, `.gitignore` e `README.md`. Os arquivos `gpu/physics_gpu.cuh` e `gpu/gpu_eval.cu` estão sendo alterados pelo Coder: o que cito deles vem do `git show HEAD`.

## 1. Veredito geral

A engenharia é boa e disciplinada: o determinismo é levado a sério e foi verificado, os testes cobrem física, genoma e evolução, e a confirmação na CPU é sistemática. Os problemas novos estão em três lugares. **(1) Uma escolha de física não documentada** (o amortecimento global) muda a interpretação dos mundos gelo e Lua. **(2) Parâmetros do corpo que não são gravados no genoma** (`centerFalloff`) e um site que só conhece a planície podem repetir o erro da força errada. **(3) A entrega da disciplina** (estatística, gráficos, README, vídeo) ainda não começou e não tem dono.

**Os 3 maiores riscos novos:** o amortecimento (F1); os dados de `runs/` sem cópia de segurança (F5); a entrega (F8).

## 2. Achados

### F1 — ALTO: o amortecimento global de 0,8 s⁻¹ atua sobre a velocidade ABSOLUTA, como um "ar viscoso" não documentado

- **O que é:** a cada sub-passo, v = (x − x_anterior)·(1 − 0,8·h)/h para **todos** os pontos [VERIFICADO: params.hpp:57; soft_body.cpp:600, 621]. Isso freia também a translação do centro de massa e o voo, e não só a vibração interna. Nem o PROJETO_TECNICO nem o DIARIO mencionam esse amortecimento [VERIFICADO: `grep -i "amortec\|damping"`, sem resultados]. A GPU faz o mesmo [VERIFICADO: `git show HEAD:gpu/physics_gpu.cuh`, `dampOverH`].
- **Ordem de grandeza** [INFERÊNCIA: contas]: a desaceleração devida ao amortecimento é de 0,8·v.
  - **Gelo** (μd = 0,05): o atrito freia no máximo 0,49 m/s²; a 0,36 m/s (o campeão faz 7,2 m em 20 s), o amortecimento freia 0,29 m/s². Os dois têm a mesma ordem de grandeza: **o "gelo" é em boa parte um fluido viscoso**.
  - **Lua:** num voo de 0,5 s, a velocidade horizontal cai e^(−0,4) ≈ 33%. Na Lua de verdade, não há ar. A analogia com os astronautas da Apollo (DIARIO) fica ainda mais fraca.
  - **Planície:** a 1,6 m/s, o amortecimento dá 1,3 m/s², contra 9,8 m/s² de atrito possível. Efeito pequeno.
- **Impacto:** não invalida a planície. Muda a leitura de "gelo" e "Lua", e de qualquer mundo de baixo atrito ou baixa gravidade (o oceano da fase 3).
- **Recomendação:** (1) documentar no §4.1 do PROJETO_TECNICO; (2) teste barato na CPU: reavaliar os campeões dos três mundos com o amortecimento aplicado só à velocidade **relativa ao centro de massa** (v − v_cm), o que exige uma opção nova em `SimParams`. ~1 h de código e minutos de CPU. Se a diferença for grande, adotar essa versão para os mundos novos (o que muda os hashes, logo precisa da aprovação do Felipe).

### F2 — MÉDIO: `centerFalloff` não é gravado no genoma; a confirmação, o inspect e o site o ignoram

- `centerFalloff` existe só em `BodySpec` [VERIFICADO: cppn.hpp:225]. `stampRunGenes` grava só `bilateral` e a força [VERIFICADO: neat.cpp:19–24]. O `genese-gpu-check` monta o `BodySpec` com a grade 10 e o piso 0, sem falloff [VERIFICADO: check_eval.cpp:37–38]; o `LiveCreature` do WASM também [VERIFICADO: live.cpp:50–51].
- **Impacto:** hoje, nenhum (todas as rodadas têm `centerFalloff=0.000`) [VERIFICADO: `config.txt`]. Mas a primeira rodada com `--falloff` seria confirmada e mostrada com **outro corpo**, sem aviso. É o mesmo tipo de erro da força fixa, que já foi pego uma vez.
- **Recomendação:** gravar no genoma, como a simetria (~30 min). O mesmo vale para a **grade**: o `gpu-check` assume 10, e só o `confirmar_cpu.py` avisa.

### F3 — MÉDIO: o modo ao vivo (WASM) só conhece a planície

- `LiveCreature(...) : world_(worldByName("plains"))` [VERIFICADO: live.cpp:43]. Um campeão da Lua, do gelo ou da pista, mostrado ao vivo no site, anda **no mundo errado**, e a nota final não bate. Antes do site, o mundo (e a semente da pista) precisa ir no cabeçalho do replay ou do genoma.

### F4 — MÉDIO: a queda da GPU para a CPU é silenciosa e muda a precisão no meio da rodada

- Se o avaliador em lote falha ou recusa, `evaluateAll` cai para a CPU [VERIFICADO: neat.cpp:55–60], com um aviso único no `.out`. Os scripts de GPU usam `--threads 1` [VERIFICADO: `experiments/*.sh`]. Uma rodada de terreno lançada no binário de GPU, antes do porte, rodaria em **1 thread da CPU**: ~24 s por avaliação, ou **~4 dias** para 500 gerações [INFERÊNCIA: 13.800 avaliações × 24 s]. Uma falha no meio também troca float por double dentro da mesma rodada.
- **Recomendação:** criar uma opção `--require-gpu` (abortar em vez de cair) e usá-la em todos os scripts noturnos.

### F5 — MÉDIO: os dados das rodadas não têm cópia de segurança

- `runs/` está no `.gitignore`, com o comentário "regeneráveis" [VERIFICADO]. São 18 MB. Na prática, não são regeneráveis: custam dias de GPU, e a GPU em float só reproduz a si mesma. Os resumos do DIARIO não bastam para refazer as análises da réplica (silhuetas, populações).
- **Recomendação:** um `tar` diário de `runs/*/{config.txt,log.csv,best.jsonl,population.jsonl,confirmacao_cpu.csv}` para fora do WSL (Drive ou um release do GitHub). Minutos.

### F6 — MÉDIO: a confirmação na CPU ainda não está pronta para pistas sorteadas

- O `confirmar_cpu.py` passa o `--world` do `config.txt` [VERIFICADO: confirmar_cpu.py:100]; o `gpu-check` aceita uma única `--track-seed` [VERIFICADO: check_eval.cpp:46–47]. Com pista sorteada por geração, a confirmação precisa das sementes **de cada indivíduo** (gravadas no `best.jsonl` e no `population.jsonl`) e de um conjunto fixo de pistas de teste. Precisa estar pronto **antes** da primeira rodada com terreno.

### F7 — MÉDIO: não há teste automático de GPU × CPU

- Os 64 testes são só da CPU [VERIFICADO: tests/test_core.cpp, seções 1 a 17]. A comparação GPU × CPU é manual (`sim_batch.cu`, `genese-gpu-check`). Com o terreno sendo portado agora, um teste de regressão (lagarta, quadrúpede e 2 genomas evoluídos, em plano e em pista, com tolerância declarada) evita que a GPU se afaste da CPU em silêncio.

### F8 — ALTO (prazo): a entrega da disciplina não começou

- O README tem 89 linhas, com o vídeo como "a ser gravado" [VERIFICADO: README.md:87–89]. A pasta `analysis/` prevista no §3 e no §12 **não existe** [VERIFICADO: `ls`]: nenhum gráfico com mediana, IQR ou Mann-Whitney foi produzido. Os experimentos E1 a E7 do §12 não foram executados como especificados. Os integrantes do grupo ainda não estão definidos (§15).
- **Recomendação:** um dono e uma data (a partir de ~24/11, como no consenso); criar `analysis/` já com o primeiro gráfico do E2. Sem isso, o "rigor" fica só no DIARIO.

### F9 — BAIXO

- Os anti-trapaças conferem a velocidade só no **fim de cada quadro** (não a cada sub-passo) e o volume a cada 6 quadros [VERIFICADO: evaluate.cpp:57, 114–120]. É uma escolha razoável de custo; documentar.
- A entrada `d` vai de 0 a 1 (d ÷ √3) [VERIFICADO: cppn.cpp:502]. O evosoro usa [−1, 1] (ESTUDO §1). Inofensivo; documentar.
- Os replays dos marcos têm **10 s**, e a avaliação tem 20 s [VERIFICADO: apps/evolve/main.cpp:18]. Quem compara a nota gravada com o replay vê números diferentes.
- `newGeneration` não é chamado no AFPO (neat.cpp:289); falta a linhagem (id do pai); `bodyChanged` fica verdadeiro mesmo quando as tentativas se esgotam (réplica, cppn.cpp:589–608).
- Documentos desatualizados: PROJETO §12 (8³), §13 ("54 verificações", hoje são 64), §9 e §14 ("≤ 1% na maioria"), cabeçalho "última revisão 2026-11-10".
- Mudanças do Coder não commitadas em `gpu/` e o `experiments/simetria.sh` fora do git [VERIFICADO: `git status`].

## 3. Economias indevidas (novas)

- **A medição de forma ainda é feita "no olho" e por números soltos.** Falta uma ficha de forma padronizada (silhueta, ramificação, apêndices, pés, simetria), calculada para toda população final, **e para CPPNs aleatórias como linha de base**. É barata (sem física) e decide quase todas as afirmações sobre forma.
- **A confirmação na CPU usa 1 avaliação por genoma.** Com a nota caótica (consenso, achado 2), isso deveria ser uma média de ≥ 5 perturbações nos campeões finais. São minutos de CPU por rodada.

## 4. O que está bem feito (com evidência)

- **Determinismo:** `-O2 -fno-fast-math -ffp-contract=off` [VERIFICADO: CMakeLists.txt:19–23]; nenhuma função transcendental da libm no núcleo (o grep só encontra `det::`) [VERIFICADO]; nada de `unordered_map`, `rand()` nem `random_device` em `core/` e `apps/` [VERIFICADO]; avaliação paralela entre indivíduos, cada simulação numa thread, independente do nº de threads (neat.cpp:62–75; teste [11]).
- **Testes:** 64/64, incluindo o terreno plano bit a bit igual ao chão antigo e o AFPO reproduzível [VERIFICADO: execução].
- **Força e simetria gravadas no genoma** (neat.cpp:19–24) e **mundo certo na confirmação** (confirmar_cpu.py:100): erros antigos realmente corrigidos.
- **A queda para a CPU com aviso** quando a GPU não conhece o terreno (gpu_eval.cu, HEAD:151–155): o contrário do erro silencioso. Ver F4 para o próximo passo.
- Cabeçalhos de arquivo em português, explicando o papel de cada um, como pede o professor [VERIFICADO: amostra de 10 arquivos].

## 5. Conclusões do DIARIO que pedem ressalva (além das do consenso)

1. **Três mundos:** "no gelo, a catraca não funciona e o corpo desliza" — parte do freio é o amortecimento (F1), e o tamanho mínimo está confundido com o objetivo de energia (consenso).
2. **"Sanidade da física: não há sinal de trapaça"** (10/11): correta quanto à velocidade, mas o amortecimento global precisa ser declarado ao comparar com Voxelyze e Cheney.
3. **Rodada A, sensibilidade caótica** (§15): medida com a física antiga em 6³. Hoje, a evidência atual é a do `confirmacao_cpu.csv` (consenso, achado 2); trocar a referência.
4. **10/11, "proteção sem limiar, igual à nossa, nada a mudar":** o texto de Cheney é ambíguo, e o limiar de 20% é dito ótimo em 10³ (consenso §1).

## 6. Perguntas abertas

1. O amortecimento de 0,8 s⁻¹ foi escolhido por estabilidade ou por realismo? Sem ele, a física é estável?
2. O site vai re-simular (WASM) as criaturas de todos os mundos? Então F3 é pré-requisito.
3. Quem é o dono da entrega (README, comentários, vídeo) e qual é a data da apresentação?
4. Onde fica a cópia de segurança de `runs/`?

## 7. Plano (o que entra no plano do consenso)

Nos **dias 1 e 2** do consenso, acrescentar (todos baratos, CPU ou código curto): F2 (falloff e grade no genoma), F4 (`--require-gpu`), F5 (backup), a ficha de forma com linha de base aleatória e o teste do amortecimento (F1). **Antes da primeira rodada com terreno:** F6 (sementes de pista por indivíduo e pistas de teste fixas) e F7 (regressão GPU × CPU no terreno). **Antes do site:** F3 (mundo no replay e no WASM). **A partir de 24/11:** F8.
