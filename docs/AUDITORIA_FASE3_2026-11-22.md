# Auditoria severa: plano da fase 3, experimento de forma e estado do projeto (O Auditor, 2026-11-22)

> Pedido do Felipe: "precisamos de precisão e de um olhar severo". O objetivo dele é um trabalho espetacular, memorável e nada chato em dezembro.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Não alterei código nem lancei nada.
> Linhas de job prontas: `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/forma_jobs.txt`, reproduzidas na §2.6.

---

## 0. Veredito em meia página

**O plano da fase 3, como está no PROJETO_TECNICO, não cabe até dezembro.** Ele soma terreno, mundos de escadaria e "desafio", sentidos (controle de nível 2 com visão), corridas com curvas e Arena com coevolução e Elo, e ainda os experimentos E1 a E7. Pela minha conta (§1), isso dá de 25 a 40 dias de trabalho. Até a apresentação, sobram de 10 a 16 dias, que ainda precisam ser divididos com a fase 4 (site, README, vídeo).

**Escopo realista que recomendo:**
- **terreno cego com o protocolo certo** (o núcleo científico da fase 3);
- **corrida de fantasmas no site** (barata e muito visual);
- **o experimento de forma** (já especificado);
- **o E3 (MAP-Elites com eixos de forma)**, se sobrar GPU.

**Adiar** para depois de dezembro (o artigo): os sentidos e a visão. **Cortar:** a Arena.

**Os 3 riscos maiores hoje:**
1. **Uma semana de trabalho sem commit e 340 MB de resultados sem backup** (§3, G1).
2. **A queda radial (`--falloff`) não fica gravada no genoma.** A confirmação na CPU e o site desenhariam outro corpo: é a armadilha de "criaturas de outro mundo" de novo, e **bloqueia o experimento de forma** (§2.1).
3. **O PROJETO_TECNICO e o README prometem coisas que não existem** (E1 a E7, mundos, Arena) e não contam o que foi feito. O professor vai perguntar (§3, G3).

---

## 1. Revisão do plano da fase 3, item por item

### 1.1 Terreno com obstáculos (cego, controle atual)

**O que existe** [VERIFICADO]:
- **Física do chão como perfil H(x):** degrau, cerca, buraco, lombadas e gerador por semente com dificuldade crescente (`core/physics/terrain.hpp`, `TrackSpec`).
- **Contato na CPU e na GPU:** `solveTerrain`; `evaluateIndividualsOnTracks` (`gpu/gpu_eval.hpp:40–48`), com um terreno por criatura. Em double, é idêntico à CPU (DIARIO de 12/11; commit e076216).
- **Métricas da pista** em `evaluate.cpp:140–145` (obstáculos vencidos) e desenho da pista no visualizador (`main.js:120–137`).
- **Um mundo `track` de semente fixa** (`params.hpp:95`, semente 1) e `--track-seed` no `gpu-check` e no `sim_batch`.

**O que falta:**
1. **O protocolo de pista na evolução.** Hoje o `genese-evolve` só conhece pista **fixa** (`--world track` = semente 1). Faltam:
   - as pistas sorteadas por geração, as mesmas para todos (números aleatórios comuns, K = 2), com os pais **reavaliados** na pista nova (AUDITORIA_ESTRATEGIA §3; Pigozzi 2022 §4, segundo a ESPEC_TERRENO §4);
   - a semente da pista de cada avaliação gravada no `lineage`.

   A reavaliação dos sobreviventes que o Coder está terminando (`reevalSurvivors`, neat.hpp:185–198) é **o mesmo mecanismo**: a pista nova substitui a perturbação de frequência. **Sem a pista sorteada, a evolução decora a semente 1.**
2. **A calibração dos obstáculos**, que nunca foi feita. Os intervalos da `TrackSpec` (degrau de 2 a 15 cm, cerca de 3 a 20 cm, buraco de 10 a 40 cm) estão marcados como [INFERÊNCIA] na própria ESPEC §4, com a ordem de "calibrar antes de fixar". É o mesmo erro dos "3 alturas sem base". Falta medir a curva "taxa de sucesso × altura do obstáculo" com a lagarta, o quadrúpede e os campeões da planície **girados para +x** (AUDITORIA_ESTRATEGIA §2).
3. **O teste de abuso do atrito de parede** (um corpo empurrando uma cerca consegue "subir" por ela?), a ESPEC §3 "riscos" [ABERTO].
4. **O teste em pistas inéditas:**
   - o `gpu-check` aceita **uma** `--track-seed` só (AUDITORIA_COMPLETA de 12/11) e a `confirmar_cpu.py` passa só `--world` (linha 101) [VERIFICADO];
   - faltam a confirmação com a pista de cada indivíduo e o banco fixo de ≥ 10 pistas de teste por nível de dificuldade.
5. **O WASM e o site:** `wasm/live.cpp` cria sempre `worldByName("plains")` (linha 43) [VERIFICADO]. O bicho ao vivo não anda na pista. São ~meio dia: passar a semente da pista e desenhar.

**Risco técnico: MÉDIO.** A física está pronta e testada. O que falta é protocolo e ferramenta, mas há muitas peças.

**Risco científico: ALTO.**
- (a) O controle cego (seno em malha aberta) pode simplesmente não passar cercas acima de alguns centímetros. Segundo a ESPEC §1, a EvoGym afirma isso sem experimento; o trecho foi citado pelo Literato e não reverifiquei [NÃO VERIFICADO].
- (b) Se os obstáculos forem fáceis demais, a evolução repete a catraca da planície; se forem difíceis demais, ninguém passa e a nota vira ruído. **É exatamente para isso que serve a calibração.**
- (c) A pergunta interessante, "o terreno faz surgir pernas?" (Strgar 2024, segundo o DIARIO de 11/11), exige a régua de forma **escrita antes** (ramificação, famílias com r = 50, pés), com a planície como controle.

**Custo:**
- código, calibração e testes: **2,5 a 3,5 dias**;
- campanha: 6 sementes × ~500 gerações com K = 2 pistas e pais reavaliados ≈ 3× o custo de uma rodada da planície, ou **~2 dias de GPU**.

**Recomendação: FAZER, e é a prioridade da fase 3.** Escopo: pista reta em +x, um perfil só (sem curvas, que um H(x) nem representa), quatro tipos de obstáculo calibrados.

### 1.2 Corridas

**O que existe:** a pista desenhada no visualizador e o modo ao vivo (WASM) na planície [VERIFICADO].

**O que falta:**
- o WASM com a pista (§1.1, item 5);
- várias criaturas **na mesma pista, em raias paralelas, sem interação** (uma "corrida de fantasmas": cada uma é a sua própria simulação, desenhada lado a lado);
- placar ao vivo.

Corridas "com curvas e rampas" (PROJETO §14, fase 3) exigem terreno 2D e um controle que sabe virar: **cortar as curvas**.

**Risco:** baixo. Não há física nova: são N simulações independentes no Worker.

**Custo:** **1 a 1,5 dia** (web), depois do WASM com pista.

**Recomendação: FAZER.** É o item mais memorável por real investido: "o campeão da planície contra o campeão da pista, na mesma pista, ao vivo no navegador do professor".

### 1.3 Sentidos (controle de nível 2) e visão

**O que existe:** **nada** no código. `core/control/` só tem `open_loop.hpp` [VERIFICADO]. Há o desenho na ESPEC §6 (grade de alturas presa ao corpo, rede de visão separada, rede por voxel com mensagens pelos 6 lados, de 600 a 1.000 genes).

**O que falta (tudo):**
- amostragem do mapa de alturas no referencial do corpo (precisa estimar a "frente" de um corpo mole);
- a rede por voxel e as mensagens;
- o segmento de genoma e o seu operador de variação;
- **o kernel da GPU com uma rede por voxel a cada passo de controle** (desempenho e memória compartilhada; ver o limite de 48 KB na §2.1);
- o WASM e o visualizador;
- o determinismo (`tanh` do `detmath`);
- os testes.

**Risco técnico: ALTO.** É o maior bloco de código novo do projeto, e no kernel mais sensível.

**Risco científico: ALTO.** Evoluir de 600 a 1.000 pesos junto com a morfologia, com o nosso orçamento (~13 a 40 mil avaliações por rodada, contra ~125 mil por rodada em Cheney 2018, segundo o ESTUDO_EVOSORO), pode não superar o controle cego. E "não superou" não é um resultado que se apresente bem.

**Custo:** **6 a 10 dias de código** + 2 a 4 dias de GPU + a revisão.

**A questão da convolução contra a MLP** (a preferência do Felipe): o desenho só faz sentido com uma grade 2D de alturas. Com o terreno atual, um **perfil 1D** H(x), uma "imagem" 1D de ~20 amostras à frente não justifica convolução. Uma MLP pequena basta, e é o que Miki 2022 usa para o codificador exteroceptivo (segundo a ESPEC §6, conferido pelo Literato). A convolução entra na versão 2 (terreno 2D) [INFERÊNCIA].

**Recomendação: ADIAR para depois de dezembro** (é a espinha do artigo, não da apresentação). Se sobrar tempo depois do terreno cego, existe uma versão mínima e defensável: **reflexo local**, com toque e altura do chão sob o voxel como entradas, uma MLP compartilhada de ~50 pesos que modula a amplitude, e o braço cego como controle. São ~3 dias. **Só se a campanha do terreno cego mostrar um teto claro** (ninguém passa de uma certa altura de cerca); aí o reflexo tem uma pergunta para responder.

### 1.4 Arena (sumô, coevolução, Elo)

**O que existe:** nada. Não há colisão entre corpos moles [VERIFICADO: nenhuma menção em `soft_body.*`; o PROJETO §15 chama isso de "o maior risco técnico da fase 3"].

**O que falta:**
- colisão corpo mole × corpo mole (detecção de ponto contra face entre dois corpos, no Jacobi, na GPU e no WASM);
- o desenho do jogo (empurrar para fora de um ringue);
- a coevolução (populações que se avaliam entre si, sem nota fixa: ciclos, "corrida armamentista" e todos os problemas conhecidos);
- o Elo.

**Risco técnico e científico: MUITO ALTO.** **Custo:** 8 a 15 dias.

**Recomendação: CORTAR** da apresentação. Se o Felipe quiser um aceno, uma "luta de exibição" no site, sem evolução e sem colisão real, seria enganosa. Não recomendo.

### 1.5 Outros itens da fase 3 e do PROJETO §12

| Item | O que existe | Recomendação | Motivo |
|---|---|---|---|
| Mundos `ocean`, `stairs`, `gauntlet` | Não existem (`params.hpp:93–96` só tem plains, ice, moon e track) [VERIFICADO] | **Cortar** (stairs e gauntlet viram tipos de obstáculo da pista) | O oceano exige física nova (arrasto, empuxo) |
| E1 (CPPN × codificação direta) | A codificação direta não existe (PROJETO §6.3 "não implementada") | **Cortar** e tirar do PROJETO | Não ajuda o objetivo; custaria ~2 dias |
| E3 (MAP-Elites com eixos de forma) | O `genese-zoo` existe, com eixos `body` e `gait`; a ramificação já existe (`shape_metrics`) | **Fazer, se sobrar GPU** (1 a 1,5 dia de código, 1 dia de GPU) | É a alavanca mais direta para a "variedade de modelos" (RELATORIO_E2 §7) e gera o **mosaico do zoológico** para o site |
| E4 (coevolução × corpo fixo) | Não | Adiar | — |
| E5 (reflexos) | Depende de §1.3 | Adiar | — |
| E6 (matriz entre mundos) | Planície, gelo e Lua com **1 semente** cada (DIARIO de 11/11) | **Opcional e barato:** cruzar os campeões existentes na CPU (3 × 3, sem GPU) | Visual ("o campeão da Lua no gelo"), mas apresentar como **demonstração**, e não como resultado (n = 1) |
| E7 (2D × 3D) | O modo `dims = 2` é mencionado no PROJETO §5 [NÃO VERIFICADO no código] | Cortar | — |

### 1.6 Ordem e calendário propostos

Hoje é 22/11 (domingo). A apresentação é em dezembro, com data indefinida. Assumo a semana de 8/12, mas o plano aguenta uma data em 1 a 3/12 cortando o item 6.

| Quando | Coder (código) | GPU | CPU | Orquestrador e web |
|---|---|---|---|---|
| **22–23/11** | (0) **commit e backup**; falloff no genoma (§2.1); terminar a reavaliação dos sobreviventes | validação da reavaliação (~14 h), depois **o experimento de forma** (~14 h) | S2-f da campanha longa (em andamento) | relatório da campanha longa |
| **23–26/11** | protocolo de pista (§1.1, itens 1 a 4) | livre ou E3 (se o Coder tiver tempo de código para ele: 1 dia) | **calibração dos obstáculos** (CPU, 2 a 4 h); S3 do experimento de forma | site: estrutura e telas (fase 4) |
| **26–28/11** | WASM com pista (½ dia); corrida de fantasmas com o orquestrador | **campanha do terreno cego** (~2 dias), régua pré-registrada | confirmação e S2-f | site |
| **28/11–2/12** | E3 (se não feito) **ou** o reflexo mínimo (só com teto demonstrado) | E3 (1 dia) | S2-f, teste em pistas inéditas | site, mosaico, linha do tempo |
| **3/12** | **congelar a ciência** | — | — | — |
| **3–7/12** | revisão dos comentários | — | — | README, vídeo, ensaio |

**Antes de gastar GPU no terreno, precisam estar verificados:**
- (i) a identidade do executável novo com todas as opções desligadas (portão de 40 gerações contra a E2_lim_s6);
- (ii) a calibração com a curva "sucesso × altura" (escolher a faixa em que os campeões atuais falham ~50%);
- (iii) a confirmação na CPU com a pista de cada indivíduo;
- (iv) o teste de abuso da parede;
- (v) a régua escrita.

---

## 2. Experimento de forma: especificação exata

### 2.1 Pré-requisito bloqueante: a queda radial não fica gravada no genoma [VERIFICADO]

- `centerFalloff` é um parâmetro de `BodySpec` (cppn.hpp) aplicado em `expressBody` (cppn.cpp:517). **Ele não vai para o JSON do genoma**, ao contrário da força fixa e de `bilateral`, que vão (`"ampFixed"`, `"bilateral"` no `population.jsonl`).
- **Quem desenha o corpo de novo SEM a queda:**
  - `experiments/confirmar_cpu.py` (passa só `--duration` e `--world` ao `gpu-check`, linha 101);
  - `gpu/check_eval.cpp` (nenhuma menção a falloff);
  - `wasm/live.cpp` (linhas 49–52: `BodySpec` padrão);
  - o visualizador ao vivo.
- **Quem desenha COM a queda:** os replays do `evolve` (usam o `cfg`) e o `genese-reeval` (lê `centerFalloff` do `config.txt`) [VERIFICADO: apps/reeval/main.cpp:148].
- **Consequência:** uma rodada com `--falloff 8` teria a confirmação na CPU, o site e o modo ao vivo **simulando outro bicho**. É o mesmo tipo de armadilha da "força errada na reavaliação" e das "criaturas de outro mundo".
- **Correção (Coder, ~1 a 2 h):**
  - gravar `"falloff"` no genoma (como `bilateral`);
  - `expressBody` usa o do genoma quando presente;
  - genomas antigos sem o campo = 0, portanto idênticos;
  - teste: um genoma com falloff 8 expressa o mesmo corpo no `evolve`, no `gpu-check`, no `reeval` e no WASM (`determinism_wasm.sh`);
  - portão de identidade com a opção desligada.

### 2.2 Pergunta e braços

- **Pergunta:** a queda radial tira os corpos das paredes da grade **e** muda a forma (mais protuberâncias, mais "cara de bicho") sem custar distância?
- **Motivo:** 32% dos melhores corpos do E2 enchem a caixa 10³ inteira, e todos encostam nas duas paredes em pelo menos um eixo (RELATORIO_E2 §10). A calibração de 10/11 sugere que a queda "só arredonda o envelope" (DIARIO de 10/11). Esta é a hipótese nula honesta.
- **Braço SH_f8:** a configuração da LG_lim (limiar 0,004, síntese no Pareto, genocídio com paciência de 50, recorde K = 3, piso 0,10, força 0,20, custos 1 / 0,35 / 0,2) + **`--falloff 8`**, sementes 12 a 17, 500 gerações.
- **Controle:** as **LG_lim_s12 a s17 cortadas em B = 12.999 avaliações** (já existem, gratuitas). Mesmo algoritmo e mesmas sementes. Com a queda, a população inicial muda (outros genomas passam o filtro de viabilidade), então não é pareado na geração 0; analisar como amostras independentes.
- **Por que k = 8:** os únicos valores calibrados são 0, 4, 8 e 12 [VERIFICADO: DIARIO de 10/11, 3.000 CPPNs aleatórias].
  - k = 4 quase não muda a casca (48% → 38%).
  - k = 12 deixa só 8% dos corpos viáveis e enche apenas 0,38 da grade (bolinhas).
  - k = 8 corta a casca para 27% e as faces planas de 4,7 para 2,2, com 19% viáveis com piso de 25%. Com o piso de 0,10 e a mutação "até ficar viável", isso não é um problema.
  - **Um braço só,** por custo. Um segundo k (4) custaria +14 h e fica como opção.
- **Por que não 12³ ou 14³:** **a GPU não aceita.** O kernel coloca a criatura inteira na memória compartilhada, com um teto de 48 KB, e a grade 10³ cheia já usa ≈ 47,9 KB [VERIFICADO: gpu/gpu_eval.cu:97–100, `throw "criatura grande demais para a memória compartilhada"`]. Um corpo de 12³ (até 2.197 pontos) passa disso. Grade maior exige um kernel com memória global (~1 a 2 dias do Coder) e muda a escala física do bicho. **Adiar**, e registrar a limitação no PROJETO.

### 2.3 Régua (escrever no DIARIO e fazer o commit ANTES de lançar)

- **Orçamento:** corte em B = 12.999 avaliações; janela de 6.500 a 12.999.
- **Verificação do tratamento** (tem de dar SH_f8 < controle, senão o tratamento falhou): a fração dos voxels na casca externa da grade e a fração dos corpos que encostam nas duas paredes em algum eixo, entre os bons dos snapshots da janela. É verdade quase por construção; serve só para provar que a queda agiu.
- **PRIMÁRIA:** a **ramificação** (1 − V ÷ V_casco, `shape_metrics`) dos 5 melhores corpos de silhuetas distintas até g_B, pelo **protocolo S3 em dois estágios** (o mesmo do E2, §6 do RELATORIO_E2, com o S3 também nas LG_lim até g_B). Mann-Whitney exato bilateral, α = 0,05, HL com IC.
- **SECUNDÁRIAS:**
  - famílias de forma com r = 50 entre os bons (janela B);
  - a SD;
  - os pés (CPU) dos 5 melhores;
  - **a distância S2-f no B** (o maior valor médio da população mais próxima de g_B). Pergunta: a queda custa distância?
- **SECUNDÁRIA subjetiva** (a "cara de bicho", que é o objetivo de verdade):
  - Juntar os retratos dos 5 melhores corpos de cada rodada (12 rodadas, 60 retratos, mesma câmera e mesma iluminação, sem cor de material). Embaralhar, sem o nome do braço.
  - O Felipe e mais um integrante dão a nota "parece um bicho?" de 1 a 5.
  - Média por rodada, mesmo teste.
  - O sorteio e a chave ficam com o orquestrador até as notas estarem dadas.
- **Leitura declarada antes:**
  - a ramificação não muda e a distância cai → a queda **só arredonda** (confirma o 10/11): descartar para a campanha final;
  - a ramificação sobe ou a nota subjetiva sobe, sem perda de distância → **adotar no terreno**;
  - "não significativo" ≠ "sem efeito": reportar sempre o HL e o IC.

### 2.4 Custo

- 6 rodadas × ~13,6 mil avaliações ≈ 82 mil avaliações ≈ **~14 h de GPU** a ~1,6 avaliação/s [VERIFICADO: a vazão do E2]. Os corpos com a queda são menores (preenchimento médio de 0,46 contra 0,66 na calibração), então pode ser menos.
- O S3 do controle (LG_lim até g_B) e o do SH_f8: ~4 a 6 mil simulações por estágio 1 + ~2 mil no estágio 2. São **~2 a 3 h** de CPU com 4 threads.

### 2.5 Divisão da GPU com a validação da reavaliação

- **Pode compartilhar, sem distorcer nada.** O resultado de cada rodada não depende do que roda ao lado: os portões de identidade do E2 passaram com outras rodadas na GPU [VERIFICADO], e a espera pela GPU agora "dorme" (`cudaEventBlockingSync`, gpu_eval.cu:103) e não queima CPU.
- **Mas compartilhar não acelera:** a vazão total da GPU é a mesma, ~1,6 avaliação/s com 2 ou 3 rodadas [VERIFICADO no E2]. As duas juntas levam ~27 a 28 h, com ou sem paralelo.
- **Recomendo uma fila só, em blocos e com P = 2:** primeiro o bloco da validação (o Coder precisa do resultado antes de fechar o protocolo do terreno), depois o bloco de forma. O fim é o mesmo; a resposta da validação sai ~14 h antes.
- **Executável:** o novo, com a queda no genoma e a reavaliação, **congelado** (por exemplo, `runs/bin_fase3/`, com md5 em `experiments/forma.md5`). Antes de tudo, o portão de 40 gerações contra a E2_lim_s6.
  - Se a fila for uma só, o portão de identidade vale para os dois blocos.
  - O experimento de forma tem as opções novas desligadas, exceto `--falloff`. Por isso o controle LG_lim (executável 922c2a63) continua comparável, **desde que o portão passe**.

### 2.6 Linhas de job (formato da fila; lançar com `BIN=<executável novo congelado>`)

O bloco da validação (do Coder) entra antes das linhas `SH_*`, depois do portão.

```
GATE md5sum --status -c experiments/forma.md5
ID2_lim_s6_g40 | --gpu --threads 1 --snapshot-every 50 --name ID2_lim_s6_g40 --seed 6 --selection afpo --grid 10 --pop 25 --gens 40 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --save-pop-at 0,10,20,30
BARRIER
GATE experiments/portao_prefixo.sh ID2_lim_s6_g40 E2_lim_s6 40
# (bloco da validação da reavaliação dos sobreviventes, linhas do Coder)
SH_f8_s12 | --gpu --threads 1 --snapshot-every 50 --name SH_f8_s12 --seed 12 --gens 500 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 3 --protect-threshold 0.004 --falloff 8 --save-pop-at 0,10,...,490
(o mesmo para as sementes 13, 14, 15, 16 e 17; o texto completo, com o --save-pop-at por extenso, está em forma_jobs.txt no scratchpad)
```

**Depois de lançar:** conferir o `config.txt` da SH_f8_s12 (`centerFalloff=8.000`, `protectThreshold=0.004`, reavaliação desligada) **e** que o `population_g000.jsonl` traz `"falloff"` no genoma.

---

## 3. Olhar severo sobre o projeto inteiro (ranqueado por gravidade)

### G1, CRÍTICO (operacional): uma semana sem commit e os resultados sem backup
- **O último commit é 2f4c29c, de 15/11 às 08:37** [VERIFICADO: `git log`].
  - Desde então: **13 arquivos modificados** (`neat.cpp`/`.hpp`, `gpu_eval.cu`, `apps/evolve`, os testes, o PROJETO, o DIARIO, o `fila.sh`…) e **~12 sem rastreio** (`apps/reeval/`, `core/body/shape_metrics.*`, `analysis/`, três relatórios, os scripts de portão).
  - **Toda a régua do E2, a S2/S2-f/S3 e a reavaliação existem só no disco do WSL** [VERIFICADO: `git status`].
- **`runs/` (340 MB)** não vai para o git (por decisão do PROJETO §8.3) e **não tem cópia** [VERIFICADO: `du`]. Um disco virtual do WSL corrompido apagaria todos os dados do E2 e da campanha longa.
- **Ação hoje:**
  - commit (o Felipe decide a mensagem; sem atribuição ao Claude, segundo a regra dele);
  - `tar --zstd` de `runs/` (sem os replays, que são regeneráveis) para o disco do Windows (`/mnt/c/...`) **e** para uma nuvem.
  - Custo: 15 min.

### G2, ALTO: a queda radial fora do genoma
- Ver a §2.1. Bloqueia o experimento de forma. Qualquer uso futuro de `--falloff`, inclusive no terreno, cai na mesma armadilha.

### G3, ALTO: os documentos de defesa estão desatualizados e prometem demais
- **README** [VERIFICADO: leitura completa]:
  - ainda diz "Fase 2 em andamento", não menciona o AFPO, a proteção com limiar, o E2 e a replicação, a S2-f e o caos;
  - não documenta a **adaptação da predação por síntese para o NEAT**, que o PROJETO §8.2 manda explicitamente "documentar no README de entrega";
  - não tem resultados nem figuras;
  - o vídeo ainda é "a ser gravado";
  - diz que a GPU "difere ~1%", o que hoje se sabe ser enganoso (caos: até 12× em 1 a 4% dos campeões).
- **PROJETO_TECNICO:**
  - "Última revisão: 2026-11-10";
  - a §12 lista E1 a E7 como o plano experimental, e **só o E2 (na forma AFPO) foi feito**. E1, E4, E5 e E7 nem têm código;
  - a §8.4 lista 7 mundos, e existem 3 + a pista;
  - a §14 ainda promete a Arena.
  - Se o professor ler o documento, a primeira pergunta é "cadê o E1?".
- **Ação:** reescrever a §12 com "feito / adiado / cortado" e o porquê, a §14 com o escopo da §1.6, e o README com os resultados. **~1 dia**, na fase 4, mas a §12 e a §14 hoje (1 h).

### G4, ALTO: a proveniência das rodadas é incompleta
- O `config.txt` não grava o hash do git nem o md5 do executável [VERIFICADO: `apps/evolve/main.cpp`, sem "git" nem "md5"]. Hoje a proveniência depende de portões manuais e de arquivos `.md5` soltos, com código não commitado.
- **Ação:** gravar `git describe --dirty` (via CMake) e o md5 do binário no `config.txt`. ~30 min. Para o artigo, isso é obrigatório.

### G5, MÉDIO: o que a apresentação pode afirmar e o que não pode
- **Pode:** E2 + replicação (§7 do RELATORIO_CAMPANHA_LONGA); "a física é determinística entre a CPU e o navegador, bit a bit" (testado); "a GPU tem o mesmo resultado esperado que a CPU, sem viés, mas a nota de alguns corpos é caótica" (com a medida).
- **Não pode:**
  - "os operadores do professor melhoram o algoritmo": a P1 deu nula;
  - "o limiar dá corpos mais animais": o S3 não mostra isso;
  - "o terreno faz pernas" (ainda não testado);
  - qualquer número da GPU.
- **Os operadores do professor exigem uma narrativa honesta e diplomática:**
  - **Mutação variável:** em uso o tempo todo (sem experimento isolado).
  - **Predação randômica:** é o imigrante; em uso.
  - **Síntese e genocídio:** testados (P1). Não são a causa da fixação. O genocídio continua disparando e foi recalibrado com dados (paciência de 50 = p90 entre recordes).
  - Apresentar como "investigamos o efeito de cada operador com o rigor de um experimento controlado", o que é **mais** do que o professor pediu.

### G6, MÉDIO: os testes e a cobertura
- O `genese-tests` passa (3.397 verificações, segundo o DIARIO de 19/11) e há teste de determinismo nativo × WASM [VERIFICADO: `tests/determinism_wasm.sh` existe]. Não rodei a suíte hoje.
- Faltam, do B1 da AUDITORIA_E2: a regressão de identidade da evolução com hash gravado (hoje só existem portões manuais) e o teste da queda no genoma (G2).
- A ESPEC do terreno exige "terreno plano = chão antigo bit a bit" [VERIFICADO no DIARIO de 11–12/11; não rodei].

### G7, MÉDIO: comentários
- Todos os `.cpp`/`.hpp`/`.cu` de `core/`, `apps/`, `gpu/` e `wasm/` começam com um bloco de cabeçalho [VERIFICADO: varredura das 3 primeiras linhas].
- Não revisei a qualidade de cada função. **Recomendo uma passada de revisão** dos arquivos mais novos e densos (`neat.cpp` com as opções do E2 e a reavaliação, `gpu_eval.cu`, `apps/reeval`) na fase 4, com a pergunta "um colega do grupo consegue explicar isto ao professor?" (o PROJETO §0 exige a defesa pessoal).

### G8, MÉDIO: a forma dos bichos (o núcleo visual)
- Os campeões são **cunhas e blocos com sola serrilhada** que enchem a caixa [VERIFICADO: RELATORIO_E2 §10; DIARIO de 11/11]. A pele Catmull-Clark e o material de gelatina (transmission 0,22, clearcoat, bloom, sombras suaves, environment map; `main.js:161, 255–259`) já são bonitos, mas não salvam um bloco.
- **As alavancas, nesta ordem:**
  - o experimento de forma (§2);
  - o terreno (a literatura diz que é o terreno que pede pernas);
  - o E3 (variedade).

### G9, BAIXO
- O Three.js vem de CDN (`index.html:76–77`). **Se a sala não tiver internet, o site não abre.** Embutir a versão fixa (0.170.0) no repositório.
- Os replays antigos (`proto1`, `zoo1`) não são reproduzíveis.
- `web/viewer/data/index.json` é reescrito por várias rodadas ao mesmo tempo.

### O que falta para ser **visualmente memorável** (ranqueado por impacto ÷ custo)
1. **A corrida de fantasmas ao vivo** (WASM + pista): o professor vê os campeões de "espécies" diferentes disputando uma pista com cercas e buracos, no navegador. Custo: 1,5 a 2 dias (§1.1 e §1.2).
2. **A linha do tempo da evolução:** os snapshots a cada 10 gerações já existem. Uma animação que "morfa" o campeão da geração 0 à 1.499 (a LG_lim_s17 chega a ~36 m), com a distância subindo num gráfico ao lado. Custo: ~1 dia (web), **zero GPU**. Isso é o "algoritmo evolutivo" visível, que é o tema da disciplina.
3. **O caos como história** ("o bicho-fantasma"): o mesmo bicho anda 1,75 m ou 21 m conforme um bilionésimo no ritmo. Dois bichos idênticos lado a lado, divergindo ao vivo, é uma cena memorável e cientificamente honesta. Custo: ½ dia (web; o WASM já tem a perturbação de frequência disponível no núcleo).
4. **Os três mundos** (o pulo na Lua, o deslize no gelo): já existem, com 1 semente cada. Apresentar como **demonstração**, e não como resultado.
5. **O mosaico do zoológico** (E3): precisa do E3. Fica como bônus.
6. **Os "bloopers"** (corpos frágeis que estouram no anti-trapaça, a S_nobi_s8): ½ dia de edição para o vídeo.

---

## 4. Perguntas abertas

1. **Felipe:** a data da apresentação. Se for em 1 a 3/12, corto o E3 e o reflexo e congelo a ciência em 28/11.
2. **Felipe:** aceita **cortar a Arena e adiar os sentidos** para o artigo? É a decisão que mais protege dezembro.
3. **Felipe:** quem do grupo faz a nota cega "parece bicho?" (§2.3)? Precisa de 2 pessoas que não saibam qual braço é qual.
4. **Orquestrador:** o commit e o backup (G1) podem ser feitos hoje?
5. **Coder:** a queda no genoma (§2.1) e o hash/md5 no `config.txt` (G4) antes de congelar o executável da fila de 22–23/11?
