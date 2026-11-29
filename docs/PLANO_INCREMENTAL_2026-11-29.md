# Plano: evolução incremental (corpo → cérebro sem sentidos → + sentidos → + visão), O Auditor, 2026-11-29

> **Pedido.** O Felipe abriu esta frente a partir de uma fala do professor: em robótica evolutiva, libera-se um grau de liberdade ou sensor por vez e deixa-se adaptar antes do próximo.
> **Escopo: só planejar.** Não alterei código, não lancei nada, não usei a GPU e não fiz commit. Fiz apenas leituras, contas em Python sobre `runs/` e downloads de artigos.
> **Rótulos:**
> - **[VERIFICADO: fonte]**: conferi pessoalmente (arquivo:linha, número de log ou citação literal com a seção);
> - **[VERIFICADO por terceiros]**: li a afirmação num texto que cita o original, mas não li o original;
> - **[NÃO VERIFICADO]**: não consegui conferir;
> - **[INFERÊNCIA]**: raciocínio meu, explicado.
>
> **Arquivos de apoio:**
> - textos dos artigos (pdftotext): `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/pdfs_incr/`;
> - scripts das curvas e da linhagem: `.../scratchpad/incr/curvas.py` e `.../scratchpad/incr/linhagem.py`.

---

## 0. Em meia página

**O que a literatura diz.** A separação grossa "primeiro o corpo com controle simples, depois o cérebro com o corpo travado" tem bom apoio:
- Cheney 2016: travar a morfologia depois de 25 gerações não custou nota, e o controle continuou melhorando por milhares de gerações;
- Mertan & Cheney 2024: na coevolução, o controle fixo e sem sentidos vence o controle aprendível, e é exatamente o que vimos no SENS × TR;
- Kriegman 2018: o corpo se fixa (canaliza) e o controle continua sendo ajustado;
- Bongard 2011 (GECCO): primeiro o andaime morfológico, depois o ambiental, e a ordem importa.

**O que eu NÃO achei:** nenhum trabalho que libere **sensores um a um** e compare isso com liberar todos juntos. A evidência positiva de "evolução incremental" (Gomez & Miikkulainen; Rudin 2022) é sobre **dificuldade da tarefa**, não sobre sensores.

**Há evidência contrária ou de cautela:**
- Christensen & Dorigo 2006: o incremental não trouxe benefício numa tarefa integrada [por terceiros];
- POET 2019: um currículo feito à mão falha onde o POET resolve;
- Bongard 2011 (PNAS): uma troca brusca de etapa derruba a nota, e são precisas muitas gerações para reaprender;
- Stulp & Oudeyer 2017: o "congelar e liberar" de Bernstein pode surgir sozinho da otimização, sem ser imposto.

Logo, **"um sentido por vez" é uma hipótese a testar, não um fato a aplicar.**

**O desenho (por semente; s12, s13 e s14 partem das populações finais `TR_s1x/population_g539.jsonl`):**

| braço | parte de | o que muda | gerações | pergunta |
|---|---|---|---|---|
| I1 | — | o TR existente (corpo + ritmo cego) | 540 (feito) | linha de base |
| **I2** | I1 final | corpo travado + cérebro **sem sentidos** (mensagens, memória, relógio, identidade): `--brain-mask senses` | 300 | — |
| **I3** | I2 final | + tato, estiramento, velocidade, altura, equilíbrio, rumo: `--brain-mask vision` | 300 | — |
| **I4** | I3 final | + visão (sem máscara) | 300 | — |
| **C3** | I2 final | continua a etapa 2 (sem sentidos) | 300 | **sentir ajuda além da "onda mais rica"?** (I3 × C3) |
| **C4** | I3 final | continua a etapa 3 (sem visão) | 300 | **a visão ajuda?** (I4 × C4) |
| **F** | I1 final | corpo travado + **todos os sentidos de uma vez** | 900 | **um por vez × tudo junto?** (I4 × F) |
| C2 (secundário) | I1 final | corpo travado, só ritmo (sem cérebro) | 300 | o cérebro sem sentidos ajuda? (I2 × C2) |
| T1 (secundário) | `SENS_s1x` g539 | coevolução, tudo livre, continuada | 900 (total 1.440) | o "tudo ao mesmo tempo" literal (descritivo; s12 e s13) |

**Gerações por etapa: 300, número fixo, sem regra de parada.**
- As curvas do CF mostram que 2 de 3 corpos estabilizam em ~150–200 gerações, mas o 3º ainda sobe em 400.
- As janelas de 50 gerações oscilam ±0,5–1 m, então uma regra de "estabilizou" dispararia por ruído e quebraria o orçamento igual entre braços.
- 150 é pouco (§3).
- 400, igual ao CF, é melhor se houver GPU: +33% de custo.

**Custo de GPU** (2 rodadas ao mesmo tempo; 45 s/geração nos corpos de s12/s13, 85 s/geração nos de s14):
- mínimo (s12 e s13, braços primários): **~30 h**;
- **recomendado (3 sementes): ~58 h**;
- completo (+ C2, T1): **~76 h**.
- Código: 1,5 a 2,5 dias de Coder. Análise na CPU: ~1 a 1,5 h por braço, em paralelo com a GPU.

**Os 3 maiores riscos:**
1. **Prazo:** o recomendado termina por volta de 4–5/12 se o código ficar pronto em 1–2/12.
2. **A visão pode continuar inútil** nesta pista. No CF, a lesão da visão não derrubou a nota. Se o limite for físico (cerca de ~12–15 cm), I4 = C4 é o resultado esperado, e isso é um resultado.
3. **Fragilidade float × double com cérebro:** o CF_cerebro_s13 teve 80% de validade na CPU. A régua prevê um filtro simétrico.

---

## 1. Literatura: o que eu li e o que ela diz sobre a ideia do professor

### 1.1 Tabela

| trabalho | o que é incremental ali | resultado | rótulo |
|---|---|---|---|
| **Gomez & Miikkulainen** (1997, Adaptive Behavior 5:317–342), via a tese de Gomez (2003), cap. 5 e 7 | a **dificuldade da tarefa** (presa mais rápida; vara mais longa), com troca de etapa **quando a tarefa é resolvida** e "burst mutation" em volta do melhor | o direto falha; o incremental resolve tarefas mais difíceis e gasta menos avaliações | [VERIFICADO na tese de 2003; o artigo de 1997 não foi lido] |
| **Bongard 2011, PNAS** | o **corpo** muda de enguia para quadrúpede ao longo das fases | com mudança **durante a vida**, mais rápido e mais robusto; com mudança só **entre fases**, mais **lento** que nunca mudar | [VERIFICADO] |
| **Bongard 2011, GECCO** | andaime morfológico + ambiental | só há sinergia na ordem "primeiro morfológico, depois ambiental" | [VERIFICADO: resumo] |
| **Cheney et al. 2016, ALife** | experimento de **travar o corpo** em vários momentos | travar depois de ≥ 25 gerações não custa nota; o controle melhora até muito depois | [VERIFICADO] |
| **Cheney et al. 2018, J R Soc Interface** | proteção do estreante (tempo para readaptar o controle a um corpo novo) | já usada no projeto | [VERIFICADO: §B–C, sobre a readaptação] |
| **Kriegman, Cheney & Bongard 2018, Sci Rep** | evo-devo | os corpos canalizam e os controles continuam plásticos ("differential canalization") | [VERIFICADO: resumo] |
| **Mertan & Cheney 2024** (arXiv 2402.09231) | controle fixo (sem sentidos) × aprendível, na coevolução | o fixo vence em todos os cenários (10 rodadas, AFPO, 10.000 gerações) | [VERIFICADO: §3] |
| **Mertan & Cheney 2023, GECCO** | controle modular × global | o modular sofre menos com mutações de corpo (relevante para uma etapa 5) | [VERIFICADO: resumo] |
| **Christensen & Dorigo 2006** | por subtarefas e por ambiente | "no benefits" numa tarefa integrada | [VERIFICADO por terceiros: Duarte et al. 2012, §2] |
| **Wang et al. 2019, POET** | ambientes que evoluem | um currículo feito à mão não chega aos ambientes que o POET resolve | [VERIFICADO: §1] |
| **Rudin et al. 2022, CoRL** | currículo automático de terreno (sobe ou desce de nível pelo desempenho) | "essential to first train the policy on less challenging terrain" | [VERIFICADO: §3.1] |
| **Stulp & Oudeyer 2017** (arXiv 1712.05249) | o congelar e liberar de Bernstein | surge **espontaneamente** de um otimizador estocástico, sem etapa imposta | [VERIFICADO: §1] |
| **Lungarella & Berthouze 2002/2004** | congelar e liberar num robô | segundo os resumos, foi preciso **alternar** congelar e liberar, e não só liberar aos poucos | [NÃO VERIFICADO: o PDF não abriu; só li o resumo de um buscador] |
| **Wang et al. 2023, CuCo, ICLR** | o **espaço de desenho** cresce por etapas, e cada etapa herda a anterior | melhor que aprender do zero no tamanho final (RL, não evolução) | [VERIFICADO: resumo, na página do projeto; o artigo não foi lido] |

### 1.2 Citações que sustentam o desenho

**Gomez (2003), §5.1, regra de troca de etapa:**
> "if current task e_l is solved then l ← l+P else if ESP is stagnant then if P = Pmin then terminate else P ← P/2 [...] BURST-MUTATE()"

- A troca acontece quando a tarefa é **resolvida**. Nós não temos um "resolvido" binário, então não dá para copiar o critério.
- §5.3: "behaviors evolved incrementally [...] can, in principle, be found by direct search. However, such a search requires larger populations and more evaluations."
- §7.3: no direto, "all the individuals [...] perform equally poorly" e evolution "failed in every simulation". **O motivo do incremental ali é o *bootstrap*: a população inicial não tem gradiente.**
- [INFERÊNCIA] Esse problema **não existe** no nosso caso: o cérebro nasce mudo, idêntico ao cego que já anda.

**Bongard 2011, PNAS, "Impact of Morphological Change on Behavior":**
> "when one evolutionary phase terminates and a new one begins, the evolved neural networks experience a sudden change in motor-sensor relationships [...] This leads to a large overall decrease in the fitness of the evolved controllers (Fig. S1), and many generations are required to reevolve phototaxis in the new body plan."

- **Consequência direta para nós:** a troca de etapa **não pode** mudar o comportamento. Os pesos que ligam a entrada nova à rede começam em **zero** (§2.3).

**Bongard 2011, GECCO, resumo:**
> "synergy can be achieved, but only if morphological and environmental scaffolding are combined in a particular way: The robots must first undergo morphological scaffolding, followed by environmental scaffolding."

- [INFERÊNCIA] Se houver uma pista mais difícil, ela vem **por último** e não junto com o corpo (§4.2).

**Cheney et al. 2016, "Results":**
> "full optimization does not show a significant fitness improvement compared to morphologies optimized for 25 generations or more (at the 95% confidence level, as p ≥ 0.0604 for all freezing points ≥ 25 gens)"

> "the fitness resulting from control optimization after morphology freezing (26.520) significantly outperforming (p < 0.001) the fitness at the time of freezing (21.157)"

> "the convergence to the final (best of run) morphology occurs at generation 558. In comparison the mutation which leads to the best-ever controller occurs significantly later (p < 0.001) at generation 2926."

- **Para nós:** travar o corpo depois de 540 gerações de TR é defensável, e o controle precisa de **muitas** gerações (§3).

**Mertan & Cheney 2024, §3:**
> "The simplest controller, the fixed controller, significantly outperforms the learnable controller in all experimental settings. Moreover, populations with fixed controllers converge faster."

> "Having two interdependent parts of a solution creates a challenging optimization problem where the parts become more and more specialized for each other [...] fragile co-adaptation."

- [INFERÊNCIA] É a explicação mais provável para o SENS ter ficado abaixo do TR com o cérebro ignorado (RELATORIO_SENTIDOS §4).

**Kriegman 2018, resumo:**
> "Evolution discovers body plans robust to control changes, these body plans become genetically assimilated, yet controllers for these agents are not assimilated."

**Rudin 2022, §3.1:**
> "we find that it is essential to first train the policy on less challenging terrain before progressively increasing the complexity [...] If a robot manages to walk past the borders of its terrain, its level is increased [...] if [...] it moved by less than half of the distance required [...] its level is reduced again."

- O currículo é **automático e por desempenho**, não por calendário.

**POET 2019, §1:**
> "solutions found by POET for challenging environments cannot be found directly on those same environmental challenges by optimizing on them only from scratch; (2) neither can they be found through a curriculum-based process aimed at gradually building up to the same challenges"

**Duarte, Oliveira & Christensen 2012, §2, sobre Christensen & Dorigo:**
> "They found no benefits in using neither an incremental approach where the controllers were trained on different sub-tasks sequentially nor an incremental increase in environmental complexity over a non-incremental approach for their highly integrated task."

- [VERIFICADO por terceiros]. Duarte cita o artigo do ALife X (2006), "Evolving an integrated phototaxis and hole avoidance behavior for a swarm-bot". Há também um artigo do SAB 2006 com título parecido que não li.

**Stulp & Oudeyer 2017, §1:**
> "Bernstein established a motor development perspective based on staged learning processes where some degrees of freedoms were first frozen [...] and then progressively freed"

> "staged learning schedules with freezing and progressive freeing of degrees of freedom can self-organize spontaneously as a result of the interaction between certain families of stochastic optimization methods [...] with physical properties of the body"

### 1.3 Onde a literatura discorda (ou não fala) da ideia do professor

1. **O "um por vez" de Bernstein é sobre graus de liberdade motores.** O análogo no nosso caso é **travar o corpo** e depois liberar o controle (etapas 1 → 2), e isso tem apoio (Cheney 2016, Mertan 2024, Kriegman 2018). Já **liberar sensores um a um** não tem teste publicado que eu tenha encontrado [INFERÊNCIA: ausência de evidência na busca, não evidência de ausência].
2. **O motivo clássico do incremental (o *bootstrap*) não se aplica:** o nosso cérebro começa mudo, igual ao cego que já anda (Gomez §7.3).
3. **Trocas bruscas atrapalham** (Bongard 2011, PNAS). O desenho só funciona se cada etapa começar **idêntica bit a bit** ao fim da anterior.
4. **Currículos feitos à mão** às vezes não ajudam (Christensen & Dorigo, por terceiros) ou falham nos casos difíceis (POET). E o escalonamento pode emergir sozinho (Stulp & Oudeyer).
   - Por isso o desenho tem o braço **F** (tudo junto, corpo travado, mesmas gerações) e não aceita o incremental por princípio.
5. **Os critérios de troca** da literatura são "resolveu a tarefa" (Gomez, Bongard) ou "passou o nível" (Rudin). Nós não temos limiar natural e as curvas são ruidosas (§3), então usamos um **número fixo** de gerações, igual em todos os braços.

---

## 2. As etapas e as máscaras no código atual

### 2.1 O que já existe

| peça | onde | o que faz | serve? |
|---|---|---|---|
| `--brain-mask senses` | `apps/evolve/main.cpp:319–320`; `brain_math.hpp:218, 299`; `brain.cpp:49, 52` | zera o tato, o estiramento, a velocidade, a altura, o equilíbrio, o rumo e a visão (a faixa e o latente). Ficam a identidade, o relógio, as mensagens e a memória | **etapa 2**, que é exatamente o "CF-sem-sentidos" do plano de sentidos §5.5. Nome honesto: "cérebro sem sentidos", e não "só mensagens" (o relógio, a memória e a identidade também entram) [VERIFICADO] |
| `--brain-mask vision` | idem; `brain.cpp:52` | zera só os números latentes da visão | **etapa 3**: "+ tato e os outros sentidos". Junta tato, propriocepção e vestibular numa etapa só, o que é sensato (§2.4) [VERIFICADO] |
| sem máscara | — | tudo ligado | **etapa 4** |
| `--fixed-body` | `main.cpp:331–349`; `neat.cpp` `runAfpo` | 25 cópias de **um** genoma **sem cérebro**; `bodyShare` = 0, sem imigrantes nem genocídio, `brainShare` = 0,5; trava que aborta se a grade de algum indivíduo mudar; `reserveFor` | **não serve** para começar de uma população: recusa genoma com cérebro (`main.cpp:338`) e só aceita um corpo [VERIFICADO] |
| `--brain-share` | `main.cpp:349` | fração das mutações para o cérebro | serve |
| lesões | `analysis/terreno_cpu.cpp:111–115` | `visao` (faixa plana), `tato`, `mensagens`, `delta` | servem. "Sentidos zerados" e "visão zerada" saem de graça editando `maskSenses`/`maskVision` no JSON do genoma, porque a máscara viaja no genoma (`cppn.cpp:412, 510`) [VERIFICADO] |
| populações salvas | `main.cpp:435–455` | id, idade, origem, pai, nota, `nEval`, `rawMean` e o genoma (17 dígitos) | os genomas saem exatos. **A nota, a soma acumulada e o percentil saem com 6 casas**, e a soma de percentis nem é gravada. Logo, **não dá para retomar o AFPO exatamente**. Isso decide o §2.2 [VERIFICADO] |

### 2.2 O que falta (o Coder faz; detalhes no §9)

1. **`--init-pop arquivo.jsonl`**: a população inicial é lida de um arquivo (25 indivíduos), com id, genoma e o pai como `parentId` de origem.
   - `reserveFor` com **todos** os genomas: é a lição do defeito do CF de 27/11.
   - `nextId_` = maior id + 1.
   - Corpo inviável (0 voxels ou 0 músculos) → é substituído por uma cópia do melhor vivo pelo `rawMean`, com id novo e origem "cópia (etapa)". Isso é declarado.
   - O md5 do arquivo vai no `config.txt`.
2. **`--freeze-body`** (o corpo travado **por indivíduo**, generalizando `--fixed-body`):
   - `bodyShare` = 0, sem imigrantes, sem genocídio;
   - trava: a grade de materiais de todo filho tem de ser **igual à do pai**, e a de todo indivíduo sem pai (síntese) tem de pertencer ao conjunto das grades da geração 0. Se não, aborta.
3. **Síntese com vários corpos:** o consenso da CPPN hoje junta os genes de **todos** (`neat.cpp:279–330`) e, com vários corpos, desenharia um **corpo novo** [VERIFICADO: os genes entram por maioria de inovação, sem olhar o corpo].
   - Proposta: com `--freeze-body`, a síntese usa **só o grupo mais numeroso de corpos idênticos** (mesma parte de corpo do genoma). Copia a parte de corpo desse grupo e faz o consenso do ritmo e a mediana do cérebro **no mesmo grupo**.
   - Alternativa mais simples: síntese desligada em **todos** os braços com o corpo travado, declarado.
   - [VERIFICADO: `linhagem.py`] Nas rodadas com cérebro, **todos os 25 indivíduos finais descendem de um indivíduo de síntese** (CF_cerebro_s12–s14, SENS_s12–s13). A síntese manda nas linhagens, e desligá-la mudaria muito a dinâmica em relação ao CF. **Recomendo a versão por grupo.**
4. **Transição de cérebro** (`--brain-release`), ao carregar a população:
   - genoma **sem** cérebro → ganha um cérebro mudo (`brainInit`, com fluxo = id), com o `BrainSpec` da etapa. Esse caso já é bit a bit igual ao cego (T3 do plano de sentidos);
   - genoma **com** cérebro → o `BrainSpec` do arquivo e o da etapa só podem diferir nas máscaras (senão, erro). As entradas **recém-liberadas** recebem pesos zero (§2.3). Na liberação da visão, a rede de visão é **reinicializada** (Xavier, fluxo separado), para começar como a do braço F;
   - máscara gravada em todo genoma e no `config.txt`.
5. **Pistas pareadas por tempo absoluto:** `--track-seed S --track-gen-offset G0`, com pista da geração g = `trackSeedForGeneration(S, G0 + g)`.
   - Hoje é `trackSeedForGeneration(cfg_.seed, generation_)` [VERIFICADO: `neat.cpp:728`].
   - Todos os braços que estão no mesmo "instante" G0 + g veem **a mesma pista**: I3 e C3 nas mesmas 300; o F vê, em 900 gerações, exatamente as pistas de I2, I3 e I4. É o mesmo pareamento que fez do TR um controle da SENS.
   - Sem as opções: o de sempre.
6. **Verificação de identidade na partida** (§6).
7. **Análise:** um script `experiments/incremental_analise.sh` com os bancos, as lesões e a seleção (§4). Mais `--track-set` no `terreno_cpu` para o banco difícil.

### 2.3 Ao liberar um sentido, os pesos começam em zero? **Sim, e só os da entrada nova.**

**Problema** [VERIFICADO: `brain.cpp:101–111`]: `brainMutate` soma ruído a **todos** os pesos, inclusive aos que ligam entradas mascaradas (sempre zero) à camada oculta e aos da rede de visão.
- Nas etapas mascaradas, esses pesos **derivam sem seleção**.
- Ao tirar a máscara, entrariam de uma vez com valores nunca testados. É a "sudden change" de Bongard 2011.

**Regra proposta:**
- **2 → 3:** zerar, na camada oculta (`W1[h][j]`), as colunas das 6 entradas locais (tato, estiramento, velocidade × 3, altura) e das 8 globais (equilíbrio × 6, rumo × 2).
- **3 → 4:** zerar as colunas dos `latent` números da visão (8 na `media`) e reinicializar a rede de visão (conv + densa) com `brainInit`, num fluxo próprio da etapa.

**Por que isso dá identidade bit a bit:**
- uma entrada x finita vezes um peso +0 dá ±0, e somar ±0 a um acumulador não nulo não muda nada [INFERÊNCIA: IEEE 754];
- o único caso de borda é um acumulador exatamente −0, que viraria +0 e então tanh(±0) = ±0. Isso não muda nenhuma nota, mas o **teste** tem de ser de nota e de hash de posições, não de igualdade de estado interno;
- a visão global entra por `G[h] = globalPart(...)`, que soma pesos × entradas e, com pesos zero, dá o mesmo [INFERÊNCIA; confirmar no teste].

**Por que não "zerar tudo da entrada nova", incluindo a rede de visão:** com as colunas da camada oculta em zero, a primeira mutação nelas já tem efeito, porque as entradas são diferentes de zero (a visão reinicializada gera latentes diferentes de zero). É a "zero convolution" do ControlNet [NÃO VERIFICADO: lembrança, como no plano anterior]. Se a rede de visão também fosse zerada, o latente seria tanh(viés) e quase constante: uma rede quase morta.

**Assimetria declarada:** no braço F, as colunas dos sentidos começam aleatórias (Xavier) com a saída em zero, como no CF; na cadeia, começam em zero com a saída já evoluída. É inevitável, porque com a saída evoluída qualquer coluna aleatória injetaria ruído.

### 2.4 Por que não separar "tato" dos outros sentidos (uma etapa a mais)

- Custaria +300 gerações por semente e mais um controle, e exigiria uma máscara nova (só tato).
- O ganho científico é pequeno: na lesão do CF, o tato sozinho mudou 0,5–12% [VERIFICADO: RELATORIO_SENTIDOS §3].
- [INFERÊNCIA] Fica para depois, se a etapa 3 mostrar efeito.

### 2.5 O AFPO na troca de etapa

| item | proposta | motivo |
|---|---|---|
| nota e avaliações acumuladas | **zeradas**: todos são **reavaliados** na pista da geração 0 da etapa | não dá para retomar com exatidão (§2.1). A máscara muda o ambiente da rede, e a média antiga foi feita noutro regime |
| idade | **0 para todos** | sem mutação de corpo, a idade só é herdada e todos envelhecem juntos: o objetivo fica neutro. As idades heterogêneas do TR só manteriam uma proteção de corpos novos que não existem mais. Igual em todos os braços com o corpo travado |
| energia (3º objetivo) | **mantida**, como no TR e no CF | não mexer em mais uma variável. Os braços I_k, C_k e F com o corpo travado têm as mesmas regras, então a comparação entre eles é justa |
| linhagem | `parentId` da geração 0 = o próprio id na etapa anterior (mesmo id, origem "herdado (etapa k−1)") | costurar as linhagens entre etapas |
| recorde | recomeça (as 5 pistas fixas de validação são as mesmas) | — |
| imigrantes e genocídio | desligados nas etapas travadas | trariam corpos novos |
| `brainShare` | 0,5 (ritmo 0,5), como no CF | — |

**Ressalva [INFERÊNCIA]:** com vários corpos e a energia como objetivo, um corpo pequeno e de baixa energia pode ocupar uma vaga para sempre (parente do A1). Isso preserva diversidade de corpos (bom para uma etapa 5), mas gasta vagas.
- Medir: as vagas ocupadas por corpos com nota abaixo da mediana por mais de 100 gerações.
- Opção a decidir pelo Felipe: `--afpo-objectives dist,age` nas etapas travadas (§8, pergunta 3).

---

## 3. Quantas gerações por etapa

### 3.1 O que as curvas que já temos mostram

**Medida:** a mediana, por janela de 50 gerações, da nota de validação (5 pistas **fixas**, GPU float) dos candidatos a recorde auditados (~45 por janela).
- É uma série num banco fixo, sem a monotonia do recorde.
- Ainda tem o viés do vencedor, porque só os do topo são validados, mas esse viés é igual ao longo do tempo.
- Fonte: `runs/<r>/audit.csv`, `media_validacao` [VERIFICADO: `scratchpad/incr/curvas.py`].

| janela | CF cérebro s12 | CF cérebro s13 | CF cérebro s14 | CF cego s12 | CF cego s13 | CF cego s14 |
|---|---|---|---|---|---|---|
| 0–49 | 5,01 | 5,35 | 4,86 | 5,88 | 5,21 | 4,26 |
| 50–99 | 5,24 | 6,73 | 5,71 | 5,33 | 5,17 | 4,52 |
| 100–149 | 5,86 | 6,85 | 5,79 | 5,97 | 5,39 | 4,55 |
| 150–199 | **6,36** | **8,10** | 5,52 | 5,44 | 5,33 | 4,60 |
| 200–249 | 6,31 | 7,54 | 5,97 | 5,43 | 5,63 | 3,74 |
| 250–299 | 6,40 | 8,09 | 5,70 | 5,26 | 5,85 | 4,05 |
| 300–349 | 7,04 | 8,99 | 5,81 | 5,23 | 5,99 | **5,45** |
| 350–399 | 6,02 | **9,37** | 5,89 | 5,55 | 5,25 | 5,39 |
| s/geração (em par) | 42,0 | 82,7 | 78,7 | 45,3 | 90,2 | 84,3 |

**Leitura [INFERÊNCIA a partir da tabela]:**
- **s12 com cérebro:** sobe até ~150–200 e depois fica em torno de 6,3–7,0, com uma queda de 1 m entre janelas vizinhas (7,04 → 6,02). Isso é o tamanho do ruído.
- **s14 com cérebro:** sobe em 100 gerações (91% do ganho da série em 100–149) e fica estável.
- **s13 com cérebro:** **ainda sobe em 400** (8,99 → 9,37; o `best_raw_mean` mediano vai de 12,1 a 14,6 m na última janela).
  - Em 150–199 estava em ~69% do ganho total da série; em 300–349, em ~91%.
- **Saltos tardios no cego:** o CF_cego_s14 salta +1,4 m em g300; o recorde do TR_s13 salta em g400–449; o TR_s14 sobe na última janela.
- **Terreno com coevolução** (TR, SENS): as séries não têm tendência limpa, oscilando 1,3–3,9 m sem estabilizar [VERIFICADO: `curvas.py` em TR_s12–14 e SENS_s12–13].
- **Literatura:** o controle continua melhorando por milhares de gerações (Cheney 2016: o melhor controle na geração 2.926 de 5.000; Mertan 2024: 10.000 gerações) [VERIFICADO].

### 3.2 Critério: número fixo, com diagnóstico pré-registrado

- **150 não basta:** 1 de 3 corpos estava em ~70% do ganho, e a literatura mostra o controle melhorando por muito mais tempo.
- **300 por etapa** pega ~90% do ganho da série nos 3 corpos do CF [INFERÊNCIA: tabela acima]. **400** (igual ao CF) é a versão "sem economia", com +33% de custo.

**Por que não uma regra adaptativa ("pare quando estabilizar"):**
1. As comparações I_k × C_k e I4 × F exigem o **mesmo** número de gerações nos dois braços. Uma parada por braço cria um orçamento desigual.
2. O ruído entre janelas (±0,5–1 m) é do tamanho das tendências, então "100 gerações sem melhora" dispara por acaso.
3. Há saltos tardios.
4. O critério de Gomez e de Rudin ("resolveu" / "passou o nível") não tem análogo aqui.

**Diagnóstico pré-registrado** (relatado, não decide nada): a inclinação da série de validação nas últimas 100 gerações de cada etapa (Theil-Sen) e se o intervalo de 95% por bootstrap exclui zero. Se exclui (ainda subindo) em 2 de 3 sementes de uma etapa, o relatório diz "não estabilizou em 300" e a próxima campanha usa 400.

### 3.3 Custo

**Premissas** [VERIFICADO: segundos/geração do `log.csv`]:
- **45 s/geração** por rodada, com 2 rodadas na GPU, para as populações de s12 e s13. TR: 40,9–44,3; CF s12: 42–45. A mediana de voxels na g539 é 115 (s12) e 114 (s13).
- **85 s/geração** para s14: CF s13/s14 com corpos de ~500 voxels deu 79–90; a mediana na g539 do TR_s14 é 515 voxels.
- [INFERÊNCIA] Se a seleção concentrar s13 nos corpos maiores (até 417 voxels na g539), o custo sobe para ~60 s.

Horas de GPU (relógio) = rodadas-geração × s ÷ 2 ÷ 3.600.

| bloco | rodadas-geração por semente (G = 300) | s12 | s13 | s14 | total |
|---|---|---|---|---|---|
| **primário:** I2, I3, I4, C3, C4, F | 900 + 600 + 900 = 2.400 | 15,0 h | 15,0 h | 28,3 h | **58 h** |
| C2 | 300 | 1,9 | 1,9 | 3,5 | 7 h |
| T1 (SENS continuado) | 900 | 5,6 | 5,6 | — (não há SENS_s14) | 11 h |
| variante "pista difícil" (I4-dif, C4-dif) | 600 | 3,8 | 3,8 | 7,1 | 15 h |

- **Mínimo** (primário em s12 e s13): **~30 h**.
- **Recomendado** (primário nas 3): **~58 h**.
- **Completo** (+ C2 + T1): **~76 h**.
- Com G = 400: ×4/3 (recomendado ~78 h).
- **Dependências:** a cadeia é sequencial (I2 → I3 → I4). C3 depende de I2 e C4 de I3; o F e o C2 só dependem do TR e podem começar já. Com 2 vagas na GPU, uma toca as cadeias e a outra o F e os C's. [INFERÊNCIA] O empacotamento chega perto do total acima.

---

## 4. Pistas e comparações entre as etapas

### 4.1 Banco comum (o mesmo para todos os braços e todas as etapas)

| banco | pistas | para quê |
|---|---|---|
| **seleção** | `bank:80-84` (5, CPU double) | escolher os 5 de cada braço entre os genomas distintos (por conteúdo) das 3 últimas populações salvas (g280, g290, g299) |
| **teste (primário)** | `bank:100-119` (20 inéditas) | a nota da régua |
| ponte com o CF e o TR | `bank:40-59` | pôr a cadeia, o CF_cerebro e o TR na mesma tabela (secundária: esse banco já foi usado em relatórios) |
| **difícil** | `bank:120-139` com `--track-set stepMin=0.179,fenceMin=0.174,holeMin=0.44,bumpMin=0.146` (as metades de cima das faixas calibradas) | "andar bem não basta" (secundária) |
| plana | K = 3 | o especialista perde a planície? |

- **I1 também passa pelo mesmo procedimento** (seleção nas g520, g530 e g539 do TR). Assim, **todas as etapas ficam na mesma tabela**: I1, I2, I3, I4, C2, C3, C4, F, T1 × {teste, ponte, difícil, plana}. É o "comparar todas as etapas entre si" pedido.
- **Filtro de validade simétrico (novo, declarado):** na seleção, só entram genomas com ≥ 4 de 5 simulações válidas na CPU. Contra a fragilidade do CF_cerebro_s13 (80%).

### 4.2 A pista muda por etapa?

**Recomendação: no desenho primário, NÃO.**
- Mudar a pista junto com o sentido novo (etapa 4) mistura duas variáveis, e a comparação I4 × I3 deixa de dizer o que causou o quê.
- A ordem de Bongard (2011, GECCO) é "corpo primeiro, ambiente depois": o lugar natural de uma pista difícil é **depois** da visão liberada, e não como gatilho dela.

**Variante "pista difícil" (opcional):**
- I4-dif e C4-dif, ambos a partir de I3, com a spec difícil nas 300 gerações da etapa 4. A comparação I4-dif × C4-dif isola a visão **sob a pista difícil**.
- **Antes de gastar GPU nela, um pré-teste na CPU (~1 h):** os 5 do TR e os 5 do CF_cerebro de cada corpo no banco difícil.
  - Se vencem ~0 obstáculos (chão), a pista difícil só bloqueia todo mundo e não pode mostrar uso da visão (risco R2 do plano de sentidos: o teto físico de ~12–15 cm). Aí a variante não vale.
  - [INFERÊNCIA] Só vale a pena se o melhor cego passar uma fração não trivial (por exemplo, 10–50%) das cercas difíceis, porque aí há espaço para "olhar e se preparar" fazer diferença.

### 4.3 Controles: o que cada um isola

| comparação | isola | por quê |
|---|---|---|
| **I3 × C3** | o sentido novo × mais gerações (sentidos locais) | mesma população inicial, mesmas pistas por geração, mesmas regras; só a máscara difere. **Responde também à pergunta aberta do relatório de sentidos** ("sentir × onda mais rica"), porque o C3 é o "cérebro sem sentidos" com o mesmo orçamento |
| **I4 × C4** | a visão × mais gerações | idem |
| **I4 × F** | um por vez × tudo junto, com o corpo travado | mesmo começo (TR g539), mesmo total (900), mesmas pistas por geração (deslocamento) |
| I2 × C2 | o cérebro sem sentidos × só o ritmo (corpo travado) | é a versão de população do CF cego × cérebro, sem os sentidos |
| I4 × T1 | o professor literal: etapas × tudo livre o tempo todo | **descritiva**: o corpo de T1 continua evoluindo (duas diferenças ao mesmo tempo); só s12 e s13 |

**O CO atual (SENS × TR) não serve como o "tudo de uma vez" com o mesmo total:** tem 540 gerações, contra 1.440 da cadeia. O T1 o estende reaproveitando a população g539 com as mesmas regras de troca (reavaliação), para que as duas pontas sofram o mesmo "corte" no instante 540.

### 4.4 Lesões em cada etapa (os 5 escolhidos, banco de teste, CPU double)

| braço | lesões |
|---|---|
| I2, C3 | δ = 0 (cérebro desligado); mensagens zeradas |
| I3, C4 | as acima + tato zerado + **sentidos zerados** (`maskSenses` = 1 no JSON) |
| I4, F (e I4-dif, C4-dif) | as acima + **visão de pista plana** (pré-registrada) + visão zerada (`maskVision` = 1 no JSON) |

Leitura:
- "Usa o sentido novo" = a lesão do sentido liberado na etapa derruba ≥ 20% em 3 de 3 sementes.
- Zerar uma entrada tira a rede da distribuição em que ela evoluiu. A lesão de visão plana é a principal porque dá uma faixa plausível.

---

## 5. Régua pré-registrada (descritiva; aprovar ANTES de lançar)

**Unidade:** a semente s ∈ {12, 13, 14}, cada uma com outra população inicial (outros corpos).

**Medida:** M(braço, s) = média dos 5 escolhidos (§4.1) no banco de teste `bank:100-119`, CPU double, regra V2, pista espelhada, |dx|, inválida = 0.

**Critério comum** (resolve a ambiguidade da campanha anterior, em que plano e DIARIO divergiam): um efeito "aparece" se, **ao mesmo tempo**:
- (i) D > 0 nas **3 de 3** sementes;
- (ii) a **mediana** dos ganhos relativos é ≥ 20%;
- (iii) a validade dos 5 do braço tratado no banco de teste é ≥ 90% em cada semente.

O limiar de 20% é o mesmo do plano de sentidos §5.7: a distância entre o 1º e o 5º escolhidos no TR [VERIFICADO por mim em 27/11].

| id | pergunta | D | "aparece" se | frase permitida |
|---|---|---|---|---|
| **P1** | sentir ajuda além da onda? | M(I3) − M(C3) | (i)–(iii) **e** a lesão "sentidos zerados" em I3 derruba ≥ 20% nas 3 | "liberar os sentidos locais melhorou o bicho e ele os usa" |
| **P2** | a visão ajuda? | M(I4) − M(C4) | (i)–(iii) **e** a lesão de visão plana em I4 derruba ≥ 20% nas 3 | "liberar a visão melhorou e ele olha" |
| **P3** | um por vez × tudo junto? | M(I4) − M(F) | (i)–(iii) → "incremental melhor"; o espelho → "tudo junto melhor"; senão, "sem diferença detectável com n = 3" | — |
| P0 (sec.) | cérebro sem sentidos × só ritmo | M(I2) − M(C2) | idem, descritiva | — |
| T (sec.) | professor literal | M(I4) − M(T1) | só descritiva (n = 2, duas diferenças) | — |

**Secundárias, sempre relatadas:**
- tabela etapa × banco (teste, ponte 40–59, difícil, plana);
- obstáculos vencidos por pista; maior cerca e maior degrau;
- trabalho por metro;
- concordância float × double dos 5 (validade e nota);
- perfil de lesões;
- número de corpos distintos na população ao longo das etapas;
- diagnóstico de estabilização (§3.2).

**Estatística:** com n = 3, o teste de sinal tem p mínimo de 0,125. **Nada é "significativo"; tudo é "consistente em 3 de 3, ganho mediano X%".**

**Sementes e custo:** 3 sementes (as populações dos TR_s12–s14). Recomendado ~58 h de GPU e ~25–40 h de CPU de análise [INFERÊNCIA: ~1–1,5 h por braço × 27 braços-semente, em paralelo com a GPU].

**Antes de lançar:**
- o Felipe aprova esta régua e as escolhas da §8 (G = 300 ou 400; síntese por grupo; energia);
- os portões da §9 passam;
- o executável é congelado com md5;
- a fila passa por `experiments/lancar.sh`.

---

## 6. Sanidade: o que o `analysis/sanidade.py` precisa ganhar

Todas são ativadas pelas chaves novas do `config.txt` (`initPop`, `freezeBody`, `brainRelease`, `trackSeed`, `trackGenOffset`). Sem elas, nada muda.

| # | verificação | FALHA | AVISO |
|---|---|---|---|
| S1 | md5 do arquivo de origem = `initPopMd5` | difere | — |
| S2 | **geração 0 = população de origem:** para cada indivíduo da g000, a CPPN, a frequência, a força e os demais genes globais são idênticos aos do arquivo (comparação do JSON sem o bloco do cérebro); os ids batem | difere | — |
| S3 | **cérebro na g000:** sem cérebro na origem → as camadas de saída inteiras em 0. Com cérebro → todos os pesos iguais aos da origem, exceto as colunas recém-liberadas (exatamente 0) e, em 3 → 4, a rede de visão (reinicializada) | difere | — |
| S4 | **máscara certa em todo genoma** de toda população salva = a do `config.txt` (`brain.maskSenses`, `brain.maskVision`) | difere | — |
| S5 | **identidade funcional na partida:** a linha `identidadeEtapa=OK n=25` no `.out`/`config.txt` (§9, E3) | ausente ou diferente de OK | — |
| S6 | **corpo travado:** em toda população salva, (voxels, músculos, osso) e `bodyHash` de cada indivíduo ∈ conjunto da g000; origens sem "imigrante", "genocídio" nem "mutação (corpo)" | qualquer violação | — |
| S7 | **pistas pareadas:** com `--controle` do braço-irmão, a coluna `track_seed` igual geração a geração (F × cadeia: comparar pelo deslocamento) | difere | — |
| S8 | nenhum corpo inviável na g000 | > 0 | — |
| S9 | ids únicos e > maior id da origem | violação | — |
| S10 | diversidade: corpos distintos | — | 1 antes da geração 50 (informativo) |
| S11 | mutações de cérebro presentes (já existe) | — | 0 após 30 gerações |

**Sobre "a geração 0 da etapa N com a mesma nota da final da N−1":** a forma literal **é impossível**:
- a nota da final é uma média acumulada de percentis em pistas antigas;
- a da g000 é a de uma pista nova.

A versão certa é a S5: na partida, cada indivíduo é avaliado na pista da g000 **duas vezes**, com o genoma como estava na etapa anterior (máscara antiga, sem as colunas zeradas, ou sem cérebro) e com o genoma da etapa nova. As notas têm de ser **iguais bit a bit** (GPU float nos dois casos). Mais um portão offline na CPU double (§9, portão P2).

---

## 7. Riscos

| # | risco | sev. | mitigação |
|---|---|---|---|
| R1 | Prazo: código em 1–2/12 e campanha recomendada até ~4–5/12, em cima do site, do README e do vídeo | ALTO | rodar o mínimo (s12, s13) primeiro; o F e o C2 podem começar antes da cadeia |
| R2 | Visão inútil nesta pista (teto físico): I4 ≈ C4 | ALTO | é um resultado, se bem medido (lesão). O pré-teste do banco difícil decide se a variante vale |
| R3 | float × double com cérebro: validade baixa na CPU | ALTO | filtro simétrico na seleção; critério (iii); concordância relatada. Opção: `--gpu-replicas 2` (dobra a GPU) |
| R4 | Defeito de identidade na troca (o equivalente do `--fixed-body` de 27/11) | ALTO | S2–S6, portões P1–P3, trava que aborta |
| R5 | A síntese por grupo muda a dinâmica em relação ao CF | MÉDIO | igual em todos os braços travados; declarado |
| R6 | Energia como objetivo segura vagas de corpos ruins | MÉDIO | medir; a opção da §8 |
| R7 | Conclusões com n = 3 | MÉDIO | régua descritiva; nada de "significativo" |
| R8 | A cadeia é sequencial: uma falha em I2 atrasa I3 e I4 | MÉDIO | vigia, fumaça, lançador |

---

## 8. Perguntas abertas

1. **G = 300 ou 400 por etapa?** 400 iguala o CF e o s13 ainda subia em 400; custa ~+20 h no recomendado.
2. **Síntese nas etapas travadas:** por grupo de corpo (recomendado) ou desligada em todos os braços travados?
3. **Energia como 3º objetivo nas etapas travadas:** manter (recomendado: menos variáveis mudando, preserva corpos) ou trocar por (distância, idade)?
4. **3 sementes ou o mínimo de 2?** E C2 e T1 entram?
5. **Pista difícil:** rodar o pré-teste na CPU (~1 h) antes de decidir a variante?
6. **Etapa 5 (reliberar o corpo):** proponho decidir **depois** de ver P1–P3. Base: Mertan & Cheney 2023 (controles modulares toleram melhor a mudança de corpo; o nosso cérebro por voxel é modular) e a proteção de Cheney 2018. Controle: C5 = continuar I4 travado.
7. **A direção do projeto:** esta frente responde a uma pergunta que a banca entende ("o professor tem razão?") e, com C3, fecha a pergunta "sentir × onda". Mas não gera "cara de bicho" nem variabilidade de forma (o corpo fica travado). Vale os ~58 h de GPU em vez de, por exemplo, a ablação "sem sentidos" no CF (~8 h) e mais tempo para o site e o vídeo?

---

## 9. Prompt para o Coder (pronto para colar)

```
Você é O Coder do projeto Gênese (SSC0713, ICMC-USP), em /home/felipe/faculdade/periodo6/sistemasEvolutivosAplicadosARobotica.
Leia, nesta ordem: CLAUDE.md, PROJETO_TECNICO.md (§4.2 determinismo, §13 convenções), docs/PLANO_INCREMENTAL_2026-11-29.md
(ESTE plano; §2, §5, §6 e §9 são a especificação), docs/PLANO_SENTIDOS_2026-11-27.md §3.8–3.9 e §4.3, docs/SANIDADE.md,
e as entradas de 27 a 29/11 do docs/DIARIO.md (em especial o defeito do --fixed-body de 27/11 e a correção reserveFor).

OBJETIVO: implementar a EVOLUÇÃO INCREMENTAL (etapas que começam da população final da anterior), sem mudar nenhum
bit do caminho existente. Nada é lançado por você.

REGRAS (obrigatórias)
- NÃO lance campanhas nem filas (nada de experiments/fila.sh, lancar.sh com filas reais, nenhuma rodada > 45 gerações).
  Portões curtos na GPU (os listados abaixo) são permitidos SÓ se `pgrep -fa genese` mostrar a GPU livre; nunca mate processos.
- NÃO altere o comportamento do caminho existente: sem as opções novas, log.csv, lineage.csv, audit.csv, populações,
  config.txt e JSON têm de sair BYTE A BYTE iguais. Opções novas só com chave nova no config.txt (ausente = desligado,
  leitor em core/evo/run_config.hpp).
- NÃO toque em core/math/detmath.hpp, nos executáveis congelados (runs/bin_*), em experiments/*.md5 existentes nem em runs/.
- Determinismo: sem -ffast-math, sem libm no caminho da simulação, RNG PCG32 próprio, ordem fixa (PROJETO §4.2).
- Comentários e mensagens em PORTUGUÊS, código muito bem comentado (exigência do professor); cada função nova com propósito.
- Commit POR ETAPA (E1…E7), mensagem em português descrevendo o que foi feito e o que foi verificado com números.
  NENHUMA atribuição ao Claude: sem "Co-Authored-By", sem "Claude-Session", sem "Generated with". Antes do E1: `git tag antes-incremental`.
- Regra de contexto: se passar de ~450 mil tokens, PARE, escreva docs/PASSAGEM_CODER_INCREMENTAL_<AAAA-MM-DD>.md
  (o que está feito, commits, o que falta, números dos testes, armadilhas) e encerre.
- Toda afirmação no relatório com número verificado; o que não testou, diga que não testou.

ETAPAS DE CÓDIGO

E1 — `--init-pop arquivo.jsonl` (só AFPO; exige --track-per-gen se o arquivo veio de rodada em pista)
  - Lê `pop` indivíduos (erro se o número de linhas ≠ --pop). Corta cada linha em "genome": (como o --fixed-body).
  - Indivíduo: genoma exato (17 dígitos), id = o do arquivo, origin = "herdado", parentId = o próprio id (costura de linhagem),
    age = 0, evaluated = false (todos reavaliados na geração 0, nota e acumulados zerados).
  - Corpo inviável (0 voxels ou 0 músculos, pela expressão do genoma): substituído por cópia do vivo de maior "rawMean"
    do arquivo, id novo, origin = "cópia (etapa)"; contar e registrar no config.txt (initPopReplaced=N).
  - tracker_.reserveFor com as ligações de TODOS os genomas e o maior id de nó; nextId_ = maior id + 1.
  - config.txt: initPop=<caminho>, initPopMd5=<md5>, initPopReplaced=N.
  - Teste (genese-tests): carregar runs/TR_s12/population_g539.jsonl (copiar para tests/data se preciso, ou um arquivo
    sintético pequeno); 400 mutações de ritmo em cadeia em cada um sem colisão de inovação/id e sem mudar o corpo
    (espelhar testFixedBody).

E2 — `--freeze-body` (generaliza --fixed-body para vários corpos; exige --init-pop)
  - bodyShare = 0, predationRandom = false, genocide = false; com cérebro, brainShare = 0,5 (como o CF).
  - Trava: antes de avaliar, todo filho tem a grade de MATERIAIS igual à do pai; todo indivíduo sem pai (síntese) tem grade
    pertencente ao conjunto das grades da geração 0. Senão: mensagem e std::abort() (como a trava do CF).
  - Síntese por GRUPO (decisão a confirmar com o orquestrador; se ele disser "desligar", basta predationSynthesis=false nos
    braços travados): o grupo = o maior conjunto de indivíduos com a PARTE DE CORPO do genoma idêntica (empate: o grupo com o
    menor id mínimo). Consenso do ritmo e mediana do cérebro só dentro do grupo; a parte de corpo é copiada do membro de menor id.
    Determinístico. Ativa só com --freeze-body.
  - config.txt: freezeBody=1, synthGroup=1 (ou 0).
  - Teste: população sintética com 3 corpos; 200 gerações curtas na CPU (grade pequena permitida SÓ no teste, anunciada)
    → nenhum corpo fora do conjunto; síntese sempre com corpo do grupo.

E3 — transição de cérebro (`--brain media` + `--init-pop` + `--brain-mask` da etapa)
  - Genoma SEM cérebro → brainSpec da etapa + brainInit(spec, w, seed, id) (cérebro mudo).
  - Genoma COM cérebro → exigir spec idêntico ao da etapa exceto maskSenses/maskVision (senão erro). Liberações:
      senses→vision (2→3): zerar em W1 (camada oculta) as colunas das entradas 0..5 (sentidos locais) e as 8 colunas dos
        sentidos globais (equilíbrio e rumo) — use os índices do layout (numLocalInputs, kBrainGlobalSenses), não números fixos;
      vision→nenhuma (3→4): zerar as `latent` colunas da visão em W1 e REINICIALIZAR conv + densa da visão com Xavier
        (mesma regra do brainInit) num fluxo próprio: Rng(seed * K ^ "BRAINVIS", id).
      Liberar mais de um degrau de uma vez (senses→nenhuma) = as duas regras. Mascarar de novo (o contrário) = erro.
  - IDENTIDADE NA PARTIDA (obrigatória quando há --init-pop): antes da geração 0, avaliar os 25 na pista da g000 duas vezes
    no MESMO avaliador (GPU float na evolução): (a) genoma como veio do arquivo (sem cérebro, ou com a máscara antiga e sem
    zerar/reinicializar), (b) genoma da etapa. Exigir notas e validade IGUAIS BIT A BIT; gravar no config.txt
    identidadeEtapa=OK n=25, ou abortar com a lista dos diferentes. Essas simulações NÃO entram em `evaluations`.
  - config.txt: brainRelease=<mascara_antiga>-><mascara_nova> (ou none->senses etc.).
  - Testes: (1) para cada transição (none→senses, senses→vision, vision→nenhuma), com 4 genomas (TR_s12 g539 para a 1ª;
    genomas do CF_cerebro_s12 g399 com a máscara antiga gravada no JSON para as outras): G com a máscara antiga e G' = transição(G)
    com a máscara nova → nota, validade e hash das posições IGUAIS bit a bit (20 s, pista calibrada espelhada, regra V2), na CPU
    double, na GPU double e na GPU float (cada avaliador contra si mesmo). (2) colunas zeradas exatamente 0 e o resto bit a bit igual.

E4 — pistas pareadas: `--track-seed S --track-gen-offset G0`
  - Pista da geração g = trackSeedForGeneration(S, G0 + g). Sem as opções: trackSeedForGeneration(cfg_.seed, g) (o de sempre).
  - As pistas de validação não mudam.
  - config.txt: trackSeed=S, trackGenOffset=G0; o trackSeedRule passa a dizer a fórmula usada.
  - Teste: com S = seed e G0 = 0, track_seed do log idêntico ao de antes.

E5 — sanidade e análise
  - analysis/sanidade.py: verificações S1–S11 do §6 deste plano (só ativas com as chaves novas); --controle compara track_seed.
    Rodar contra as rodadas existentes (TR_s12, CF_cerebro_s12, SENS_s12): mesmo resultado de antes (nenhuma FALHA nova).
  - analysis/terreno_cpu.cpp: `--track-set campo=valor,...` (como no genese-evolve) para o banco difícil.
  - experiments/incremental_analise.sh (+ .py): para um braço, (1) genomas distintos das 3 últimas populações; (2) seleção em
    bank:80-84 com filtro ≥ 4/5 válidas; (3) os 5 melhores em bank:100-119, bank:40-59, banco difícil bank:120-139 com a spec do
    §4.1 e plana K=3; (4) lesões do §4.4 (as de máscara por edição do JSON: maskSenses/maskVision=1); (5) concordância float×double
    com runs/bin_incremental/genese-gpu-check --track-seeds nos 5 (pistas 100-109). Recusa rodar se o md5 do executável não bater.
    Usa o terreno_cpu compilado contra a biblioteca CONGELADA de runs/bin_incremental.

E6 — portões (com os números no relatório)
  P1 identidade do caminho antigo: sem nenhuma opção nova, experiments/portao_prefixo_sentidos.sh contra runs/TR_s12 (41 gerações)
     byte a byte; uma linha do CF (CF_cerebro_s12, 3 gerações) idêntica à do runs/bin_sentidos_cf; genese-tests sem falhas;
     tests/determinism_wasm.sh idêntico.
  P2 transição: I2 de 3 gerações a partir de runs/TR_s12/population_g539.jsonl (--init-pop --freeze-body --brain media
     --brain-mask senses --track-seed 12 --track-gen-offset 540): identidadeEtapa=OK; S1–S11 OK. Depois I3 de 3 gerações a partir
     da população final desse I2 (máscara vision) e I4 de 3 gerações a partir do I3: identidadeEtapa=OK nos dois. Na CPU double,
     5 indivíduos de cada transição em 2 pistas: nota(antes) == nota(depois) bit a bit.
  P3 controles: C2 (sem --brain), F (--brain media sem máscara, a partir do TR) e T1 (a partir de runs/SENS_s12/population_g539.jsonl,
     SEM --freeze-body, máscara nenhuma, sem release) 3 gerações cada: sanidade OK; no T1 os imigrantes e as mutações de corpo
     continuam existindo.
  P4 custo: segundos por geração de I2 com população do TR_s14 (corpos grandes) em 5 gerações, para atualizar a tabela de custo.

E7 — congelar e preparar (NÃO lançar)
  - runs/bin_incremental/ (genese-evolve-gpu, genese-gpu-check, terreno_cpu e a biblioteca) + experiments/incremental.md5.
  - experiments/incremental_jobs_s12.txt, _s13, _s14: linhas no formato da fila (nome | argumentos), com GATE md5. A linha base é a
    do CF/TR (--gpu --threads 1 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20
    --min-fill 0.10 --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1
    --speed-rule v2 --track-spec calibrated --save-pop-at 0,10,…,290,299) mais:
      I2_s1x: --init-pop runs/TR_s1x/population_g539.jsonl --freeze-body --brain media --brain-mask senses --seed 2001x --track-seed 1x --track-gen-offset 540 --gens 300
      C2_s1x: --init-pop runs/TR_s1x/population_g539.jsonl --freeze-body --seed 2001x --track-seed 1x --track-gen-offset 540 --gens 300
      F_s1x:  --init-pop runs/TR_s1x/population_g539.jsonl --freeze-body --brain media --seed 2001x --track-seed 1x --track-gen-offset 540 --gens 900 (save-pop a cada 10 e 299, 599, 899)
      I3_s1x: --init-pop runs/I2_s1x/population_g299.jsonl --freeze-body --brain media --brain-mask vision --seed 3001x --track-seed 1x --track-gen-offset 840 --gens 300
      C3_s1x: igual ao I3 mas --brain-mask senses
      I4_s1x: --init-pop runs/I3_s1x/population_g299.jsonl --freeze-body --brain media --seed 4001x --track-seed 1x --track-gen-offset 1140 --gens 300
      C4_s1x: igual ao I4 mas --brain-mask vision
      T1_s1x (só 12 e 13): --init-pop runs/SENS_s1x/population_g539.jsonl --brain media --seed 2001x --track-seed 1x --track-gen-offset 540 --gens 900
    (o --track-seed 1x mantém as pistas da mesma família do TR_s1x; confira que trackSeedForGeneration(12, 540) é a pista que o
     TR_s12 teria visto na geração 540 — documente, não precisa ser.) As dependências (I3 depois de I2 etc.) ficam explícitas
     em comentário; o orquestrador monta a ordem.
  - docs/RELATORIO_CODER_INCREMENTAL_<data>.md com: o que foi feito, os testes e portões com números e md5, o que não foi testado.
  - Entrada no docs/DIARIO.md e roadmap/§15 do PROJETO_TECNICO.md atualizados.

CRITÉRIOS DE PRONTO
  - genese-tests: todas as verificações passando (5043 atuais + as novas), determinism_wasm.sh idêntico.
  - P1–P4 passando, com números no relatório; S1–S11 implementadas e exercitadas (um caso de FALHA provocado de propósito
    para cada uma das S2, S3, S4, S6 e S7, num diretório temporário fora de runs/).
  - Executável congelado e md5; filas preparadas e NÃO lançadas.
  - Um commit por etapa, sem atribuição ao Claude; árvore limpa em core/, gpu/, apps/, wasm/, experiments/ no fim.

O QUE NÃO FAZER
  - Não lançar a campanha nem nenhuma fila; não usar a GPU com outra rodada viva; não matar processos.
  - Não "corrigir" nada fora do escopo (A1, energia, wallFrictionScale, percentis): mudança de comportamento só atrás de opção.
  - Não mudar o formato do log.csv nem das populações quando as opções novas estão desligadas.
  - Não reduzir grade, duração, população nem orçamento; testes em escala menor só dentro do genese-tests, anunciados.
  - Não commitar com Co-Authored-By/Claude-Session; não commitar runs/ nem arquivos com segredos.
```

---

## Fontes

- Gomez, F. (2003). *Robust Non-linear Control through Neuroevolution*, tese, UT Austin, cap. 5 e 7 — https://www.cs.utexas.edu/users/nn/downloads/papers/gomez.phdtr03.pdf
- Gomez & Miikkulainen (1997), Adaptive Behavior 5:317–342 (não lido; registro em https://scilit.com/publications/7e361ff6ad0a6e233d91b82d4df76e21)
- Bongard (2011), PNAS — https://faculty.washington.edu/minster/bio_inspired_robotics_2018/papers/bongard_morphological_change_accelerates_evolution_robust_behavior_pnas2011.pdf
- Bongard (2011), GECCO — https://groups.csail.mit.edu/EVO-DesignOpt/gecco2011Proceedings/proceedings/p179.pdf
- Cheney, Bongard, SunSpiral & Lipson (2016), ALife — https://meclab.w3.uvm.edu/papers/2016_ALife_Cheney.pdf
- Cheney et al. (2018), J R Soc Interface — https://arxiv.org/pdf/1706.06133
- Kriegman, Cheney & Bongard (2018), Sci Rep — https://arxiv.org/pdf/1711.07387
- Mertan & Cheney (2023), GECCO — https://arxiv.org/pdf/2306.09358v1
- Mertan & Cheney (2024) — https://arxiv.org/pdf/2402.09231
- Duarte, Oliveira & Christensen (2012), sobre Christensen & Dorigo (2006) — https://mediawiki.isr.tecnico.ulisboa.pt/images/5/59/Erlars2012.pdf
- Wang et al. (2019), POET — https://arxiv.org/pdf/1901.01753
- Rudin et al. (2022) — https://arxiv.org/pdf/2109.11978
- Stulp & Oudeyer (2017) — https://arxiv.org/pdf/1712.05249
- Lungarella & Berthouze (2002); Berthouze & Lungarella (2004) — https://web-archive.southampton.ac.uk/cogprints.org/2663/index.html (não lido)
- Wang et al. (2023), CuCo, ICLR — https://yuxing-wang-thu.github.io/assets/html/cuco (resumo)
