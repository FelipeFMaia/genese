# Auditoria de escopo: braços alternativos para a diversidade de MORFOLOGIA no E2 (2026-11-12)

> Auditor (somente leitura). Pergunta do Felipe: existe um braço bem diferente, fora do professor e do AFPO, que outros trabalhos usam com bons resultados para a diversidade de forma em criaturas evoluídas?
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Os PDFs lidos estão em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/feab666a-0276-4282-9b0e-31f2e871dbad/scratchpad/pdfs/` (l11, c13) e em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/feab666a-0276-4282-9b0e-31f2e871dbad/scratchpad/pdfs5/` (me = Mouret & Clune 2015; bio = Medvet et al. 2021; telo = Pigozzi et al. 2023; mc25 = Mertan & Cheney 2025; mc24 = Mertan & Cheney 2024; meth = Methenitis et al. 2015; gra = Gravina et al. 2018).

## 1. Veredito (meia página)

**Sim, existe, e o projeto já tem metade dele pronta:** o **MAP-Elites com eixos de FORMA**. O `genese-zoo` atual usa eixos de tamanho × músculo (ou força × pés), e não de forma. É a única alternativa com evidência em robôs moles de voxels **3D, 10³, CPPN-NEAT** (Mouret & Clune 2015). Ela tem a confirmação independente de dois grupos (Medvet/Pigozzi 2021–2023 em 2D; Mertan & Cheney 2025) e é a mais barata de implementar sem mexer no `neat.cpp`, que está com o Coder. **Recomendo acrescentar exatamente 1 braço novo ao E2: "ME-forma".** O NSLC (Lehman & Stanley 2011) é a segunda melhor ideia, mas fica para a fase do artigo: precisa mexer no `runAfpo`, que está em mudança, e nunca foi testado com população de 25 nem com 13 mil avaliações.

Ressalva honesta: **nenhum trabalho que li mostra um algoritmo criando membros "do zero" com o nosso orçamento.** As pernas de Mouret & Clune saíram com cerca de **1,4 milhão** de avaliações; nós temos cerca de **13,7 mil** por rodada. O ME-forma vale também como **diagnóstico**. Se as casas "com pernas" do mapa continuarem vazias depois de 13,7 mil avaliações, o gargalo é a codificação (a CPPN que desenha planos), e não o algoritmo. Isso nenhum dos 4 braços atuais consegue separar.

**Os 3 riscos maiores:**
1. **Métrica circular.** Se os eixos do ME forem também a régua do E2, o ME ganha por construção. A régua precisa ter pelo menos uma medida que não seja eixo (§5).
2. **Orçamento cerca de 100 vezes menor que o da literatura** (§2.2). Isso exige uma grade pequena (12 × 12, e não 20 × 20) e expectativas modestas.
3. **Maldição do vencedor por casa.** Cada casa guarda o máximo de avaliações ruidosas na GPU; a nota de cada elite precisa ser confirmada na CPU.

## 2. Candidatos, com evidência

### 2.1 NSLC: Novelty Search with Local Competition (Lehman & Stanley, GECCO 2011)

- **O que é:** em vez de "andar mais longe que todo mundo", cada criatura tem dois objetivos num Pareto: (a) **novidade de forma**, a distância média até as k formas mais parecidas (na população e num arquivo histórico); (b) **competição local**, quantos desses k vizinhos ela supera em distância. Um bicho alto só compete com bichos altos.
- **Evidência:**
  - [VERIFICADO: l11, §4.1] população de 1.000, 500 gerações (500 mil avaliações), k = 15, 15 rodadas por braço. O espaço de forma tem só 3 números: altura, massa e número de juntas ativas. A codificação é de grafo, ao estilo de Sims, e não CPPN nem voxels.
  - [VERIFICADO: l11, §5, Fig. 3] cobertura do espaço de nichos: *"The best performing setups are novelty alone and local competition (p < 0.001)"*.
  - [VERIFICADO: l11, §5, Fig. 2] na distância máxima, o NSLC **empata com o "fitness alone"** e **perde para novidade + competição global**: *"novelty search with global competition discovers the most fit individuals (p < 0.001)"*.
  - [VERIFICADO: l11, §6] *"typical runs of fitness alone (figure 6b) and novelty with global competition (figure 6c) generally converge to a single body plan"*.
  - Os números absolutos estão só nos gráficos [NÃO VERIFICADO: não legíveis no pdftotext].
- **Lição importante:** em **todos** os braços de Lehman havia um objetivo de **diversidade genotípica**, inclusive no "fitness alone" [VERIFICADO: l11, §4: *"Genotypic diversity is an objective in all variants"*], e mesmo assim o "fitness alone" convergiu para um plano de corpo só. Somar novidade à nota global (o candidato 4) também não bastou. O ingrediente que funcionou foi trocar a competição **global** pela **local**.
- **Custo no nosso código:** uma função de descritores de forma (compartilhada com o ME); a novidade por k vizinhos sobre a população mais o arquivo; o objetivo local; e generalizar `Obj`/`dominates`/`paretoSelect` (`neat.cpp`, HEAD :422–467) para um vetor de objetivos. **De 1 a 1,5 dia de código, dentro do `neat.cpp`, que o Coder está mudando agora** [INFERÊNCIA].
- **Orçamento:** as mesmas 13,7 mil avaliações, ~0,7 dia de GPU com 5 sementes. A novidade não custa simulação.
- **Risco:** com μ = 25, um k de 15 cobre 60% da população, ou seja, a competição "local" vira quase global [INFERÊNCIA]. Para funcionar, seria preciso μ maior (por exemplo, 50 por 250 gerações), e aí duas variáveis mudam ao mesmo tempo. Ninguém testou o NSLC nessa escala.

### 2.2 MAP-Elites com descritores de FORMA (Mouret & Clune 2015, mais as confirmações)

- **O que é:** um mapa (grade) de "tipos de corpo". Cada casa guarda só a melhor criatura daquele tipo; o filho entra se a casa estiver vazia ou se ele andar mais que o dono. A competição é só dentro da casa, uma forma de competição local sem população.
- **Evidência:**
  - [VERIFICADO: me, §6.2 e Métodos] robôs moles em VoxCad, **10 × 10 × 10, CPPN-NEAT**, nota = distância em 10 s; eixos = % de osso × % de voxels cheios; mapa de 128 × 128; **lote de 1.024 × 1.400 iterações, mais 4.096 iniciais (cerca de 1,44 milhão de avaliações)**. As rodadas estavam incompletas (7, 5 e 8 por braço). *"significantly higher reliability and coverage (p < 0.002)"*; na melhor distância, *"there is no significant difference between it and the other treatments (p > 0.05)"*. As pernas são **anedóticas**: *"a design with a red muscle hind leg, green muscle front leg"*, os bípedes "coelho" e "tartaruga".
  - [VERIFICADO: me, §6.2] o controle "EA+D", um NSGA-II com diversidade no espaço de traços como 2º objetivo (exatamente o candidato 4), explorou muito menos que o MAP-Elites, *"even though one has a diversity pressure"*.
  - [VERIFICADO: telo, §4, Fig. 12–13] (Pigozzi, Medvet et al., ACM TELO 2023; 2D, 30 mil avaliações, 10 rodadas, descritores de forma: nº de voxels, alongamento e compacidade, grade de 10³ casas): *"SE variants and ME foster diversity the most"*; *"ME is comparable to SE variants at promoting diversity, whereas its slightly lower effectiveness…"*; *"ES and GA exhibit the lowest median diversity"*.
  - [VERIFICADO: mc25, §4.2, Tab. 1, Fig. 4–5] (Mertan & Cheney 2025; voxels 3 × 3, 100 repetições de 10 mil gerações; eixos: nº de voxels ativos × passivos): o campeão do ME **não difere** do campeão do AFPO (*"statistically indistinguishable (p >> 0.05)"*), mas o ME para num ótimo local de verdade em 62 de 100 rodadas, contra 22 do AFPO e 43 da proteção do estreante.
  - **No próprio projeto** [VERIFICADO: DIARIO :263, `runs/zooGPU1/log.csv`]: o `zooGPU1` (16 mil avaliações, eixos de tamanho × músculo) encheu 300 casas, mas com "blocos, cunhas e solas dentadas". **Eixos de tamanho e material não criam formas novas.** Os eixos precisam medir **forma**.
- **Custo no nosso código:** (a) descritores de forma num arquivo **novo** (`core/body/shape_metrics.*`, para não colidir com o `voxel_grid.cpp`, que está modificado); (b) `Descriptors::Shape` em `map_elites.cpp` (:19–36); (c) opções para usar o **genoma separado** e `varyGenomeSeparated` (corpo ou ritmo), cruzamento = 0 e nota = distância sem desconto, para ficar comparável ao AFPO; (d) gravar os descritores no log. **De 0,5 a 1 dia**, fora do `neat.cpp` [INFERÊNCIA; `map_elites.cpp` e `apps/zoo` não aparecem como modificados no `git status`].
- **Orçamento:** as mesmas ~13,7 mil avaliações [VERIFICADO: `runs/L500_s4/log.csv` e `runs/M_plains_s7/log.csv`, coluna `evaluations` = 13.669 e 13.783]. Com lotes de 64 a 256, a GPU deve render **mais** por avaliação do que com os lotes de 26 do AFPO [INFERÊNCIA; medir]. Fica em ~0,7 dia ou menos.
- **Risco:** métrica circular (§5); maldição do vencedor por casa; casas com pernas podem ficar vazias (o que, por si, é um resultado).

### 2.3 ALPS (Hornby 2006)

- **O que é:** a população é dividida em camadas por idade genética; os novatos só competem com novatos, e entram aleatórios de tempos em tempos.
- **Evidência para forma:** não conheço nenhuma em criaturas de voxels [NÃO VERIFICADO: não baixei o artigo]. O AFPO (Schmidt & Lipson 2010) é da mesma família de "idade como proteção" e já é o nosso braço de base [NÃO VERIFICADO no texto desta sessão].
- **Veredito:** **não acrescentar.** Seria redundante com o AFPO, que já sofre do mesmo problema: a idade não tem nenhuma ligação com a forma. É o que o próprio Lehman diz: [VERIFICADO: l11, §3.2] *"genotypic age and fitness level have no inherent link to an individual's means of functionality (e.g. its particular strategy or morphology)"*.

### 2.4 NSGA-II/AFPO com um objetivo explícito de diversidade (de forma ou de genótipo)

- **O que é:** um 4º objetivo no Pareto atual, a distância média até as outras formas (ou até os outros genomas).
- **Evidência:** contrária ou fraca. O EA+D de Mouret & Clune explorou muito menos que o MAP-Elites (§2.2), e em Lehman a novidade somada à nota global continuou convergindo para um plano de corpo só (§2.1).
- **Custo:** baixo (~0,5 dia, mas no `neat.cpp`).
- **Veredito:** **não como braço do E2.** É o mais barato, mas é o que tem a pior evidência.

### 2.5 Especiação por MORFOLOGIA (Medvet, Bartoli, Pigozzi & Rochelli, GECCO 2021, o "SE-s")

- **O que é:** a cada geração, k-means em vetores de forma (k = 10); o melhor de cada espécie com 5 ou mais membros passa intacto; as vagas de filhos são divididas entre as espécies pelo posto do representante.
- **Evidência:**
  - [VERIFICADO: bio, Tab. 2] 2D, grade de 5 × 5, codificação direta, 30 mil avaliações, 10 rodadas. Biodiversidade (ISI) da população final: GA 1,0; CMA-ES 1,5 a 2,0; especiação 3,7 a 4,7. ISI só da forma: GA 1,0 contra 1,9 a 2,3 da especiação, e a distância também subiu (SE-s Ho: 280 ± 50 contra 117 ± 120 do GA).
  - **Mas** a especiação por forma (SE-s) não deu mais diversidade de forma que a especiação por **genótipo** (SE-g): ISI de forma 2,0/2,0 contra 2,3/2,1. O ganho vem do **mecanismo de cotas por espécie**, e não da medida de forma.
  - [VERIFICADO: bio, §5.2] o colapso do GA deles lembra o nosso: *"a good individual often mates with itself generating a duplicate, that rapidly fills the population"*.
- **Custo:** ~1 dia (k-means determinístico com o PCG32, cotas), no `neat.cpp`.
- **Veredito:** **não no E2.** O TELO 2023 mostra que o MAP-Elites dá a mesma diversidade (§2.2), e o ME já existe no projeto. Fica como candidato para o artigo.

### 2.6 Novidade de COMPORTAMENTO (Methenitis et al. 2015; Gravina, Liapis & Yannakakis 2018)

- **Evidência:**
  - [VERIFICADO: meth, §3.3, §7] VoxCad, CPPN-NEAT, população de 30, 1.000 gerações, 10 rodadas; a novidade de trajetória "contribuiu para uma variedade maior de morfologias", mas **sem medida quantitativa de forma** [VERIFICADO: não achei nenhuma métrica de forma no texto].
  - [VERIFICADO: gra, §4.4] em 3³ a 10³, com 90 rodadas: *"novelty search and objective search tend to explore fewer bins"* nos eixos de forma (% cheio × % de osso). Detalhe: a simulação durou só 0,4 s [VERIFICADO: gra, §4.1].
- **Veredito:** **não.** A novidade de comportamento **não** produz diversidade de forma. Se a meta é forma, o descritor tem de ser de forma.

### 2.7 Ajuste do ritmo para cada corpo novo ("aprender durante a vida"; Mertan & Cheney 2025)

- **O que é:** cada corpo mutado ganha K tentativas de ritmo (frequência e fase) antes de receber a nota, e fica com a melhor.
- **Evidência:** [VERIFICADO: mc25, Resumo] os algoritmos *"regularly undervalue individuals with newly mutated bodies"*. A cura que eles sugerem (aprender durante a vida, otimização em dois níveis) é **discussão**, não teste deles [VERIFICADO: mc25, §6]. É o mesmo mecanismo que a proteção do estreante tenta atacar.
- **Custo:** K vezes mais avaliações por filho de corpo; com orçamento fixo, menos gerações.
- **Veredito:** **não no E2.** É uma boa ideia para depois, se o E2 mostrar que o problema é a subavaliação dos corpos novos (por exemplo, se o "corrigido + limiar" ganhar).

## 3. Achado colateral (MÉDIO): o DIARIO cita Medvet 2021 ao contrário do que os dados dele mostram

- [VERIFICADO: `docs/DIARIO.md:424`] *"Bate com Medvet 2021 (a representação pesa mais que o algoritmo)"*.
- [VERIFICADO: bio, Resumo] o resumo de fato diz *"the representation matters more than the EA"*. **Mas a conclusão do mesmo artigo diz o contrário:** *"Our experimental results showed that the EA plays a more important role than representation in determining biodiversity"* [VERIFICADO: bio, §6]. A Tab. 2 apoia a conclusão (ISI de 1,0 a 4,7 conforme o algoritmo, contra diferenças pequenas entre He e Ho). A extensão no TELO 2023 corrige: *"EA and environment matter more than representation"* [VERIFICADO: página do autor, resumo].
- **Impacto:** a citação apoia exatamente a conclusão errada para esta decisão. A literatura sugere que o **algoritmo** pesa muito na diversidade, o que reforça a ideia de testar um braço diferente.
- **Correção:** ~5 minutos no DIARIO.
- A mesma linha diz que em Lehman 2011 "sem pressão por diversidade, converge para uma forma". **É impreciso:** havia pressão por diversidade **genotípica** e mesmo assim convergiu (§2.1). O que faltava era a pressão de **forma** com competição local.

## 4. Recomendação

**Acrescentar 1 braço: "ME-forma"** (MAP-Elites com eixos de forma), 5 sementes, as mesmas sementes dos outros braços, na planície, 10³, 20 s, ~13,7 mil avaliações, GPU e confirmação na CPU. São 5 rodadas, cerca de +0,7 dia de GPU ou menos.

Desenho, para não confundir variáveis:
- o mesmo genoma **separado** e a mesma mutação (corpo **ou** ritmo, `varyGenomeSeparated`); cruzamento 0 (o AFPO não cruza); a mesma força fixa (0,20), o mesmo piso (0,10), o mesmo `centerFalloff` (0) e os mesmos custos de material, que entram só no relatório;
- a nota da casa = **distância** (o 1º objetivo do AFPO), sem desconto;
- **500 aleatórios iniciais.** É quase o mesmo número de aleatórios que o AFPO recebe numa rodada (25 iniciais + 1 imigrante por geração ≈ 524) [INFERÊNCIA], o que deixa a comparação justa nesse ponto;
- **grade de 12 × 12 = 144 casas**, e não 20 × 20. Com 13,7 mil avaliações, isso dá ~95 avaliações por casa, parecido com Mouret & Clune (1,44 milhão ÷ 16.384 ≈ 88) [INFERÊNCIA a partir de VERIFICADO: me, Métodos]. Uma grade de 20 × 20 deixaria ~34 por casa, um mapa raso. Esta economia tem motivo; não é reflexo.
- **eixos de forma, a calibrar na CPU antes da GPU:**
  - **X = ramificação** (1 − volume ÷ casco convexo). A cunha e a cúpula são convexas (≈ 0); pernas criam reentrâncias. Já foi medida em rodadas: de 0,04 a 0,32 [VERIFICADO: DIARIO :422, :500].
  - **Y = "vão sob o corpo"**: a fração das colunas da pegada que têm espaço vazio entre o chão e o corpo. É ≈ 0 para cunha, cúpula e sola serrilhada (dentes de 1 voxel), e alto para quadrúpedes. Alternativa: o número de componentes da fatia horizontal a 25% da altura.
  - Os dois são estáticos (vêm só da grade, sem física), baratos e determinísticos.

**Por que não o NSLC agora:** exige mudar o `runAfpo`, que está com o Coder. Com μ = 25, a "competição local" vira quase global. E o MAP-Elites dá a mesma ideia de competição local com o código que já existe. **Plano B para o artigo:** NSLC com μ = 50, numa rodada separada, se o ME-forma mostrar que a forma responde ao algoritmo.

## 5. Régua do E2: definir antes, igual para os 5 braços

O MAP-Elites guarda um **mapa** e o AFPO uma **população de 25**. Comparar "silhuetas distintas na população final" favorece o ME de saída. Proposta:
1. **Conjunto comparável:** de cada rodada, os **25 corpos distintos** (por silhueta) de maior distância **confirmada na CPU**, tirados de tudo o que a rodada guardou. No AFPO, isso exige gravar os genomas dos melhores distintos ao longo da rodada, e não só a população final.
2. **Medidas que não são eixo do ME:** nº de silhuetas distintas acima de um limiar de distância (por exemplo, ≥ 50% da mediana dos campeões de todos os braços, um número a fixar antes); **diversidade de Hamming** da ocupação, com os corpos alinhados pelo centro de massa; e uma **classificação cega** "tem membros? sim/não" dos 25 retratos de cada rodada, embaralhados entre os braços (Medvet rotulou 5.200 robôs à mão [VERIFICADO: bio, §3.2]).
3. **Medidas que são eixo** (ramificação, vão): reportar, mas com a ressalva de que favorecem o ME.
4. **Distância:** a melhor confirmada na CPU (média de perturbações), por causa da maldição do vencedor por casa.
5. **Estatística:** com 5 braços há 10 pares. Declarar 1 ou 2 comparações principais (por exemplo, ME-forma × "corrigido + limiar") e corrigir as demais por Holm. Com 5 × 5, o menor p do Mann-Whitney é 0,008 [VERIFICADO: CONSENSO §2, item 5].

## 6. Ordem de implementação

| # | O quê | Onde | Custo | Antes da GPU |
|---|---|---|---|---|
| 1 | Descritores de forma (ramificação, vão, ocupação para Hamming) | `core/body/shape_metrics.*` (novo) + teste | ~0,5 dia | Rodar na CPU sobre o quadrúpede, a lagarta e o bloco feitos à mão (o quadrúpede tem de dar vão alto; o bloco, 0), sobre 500 CPPNs aleatórias e sobre as populações finais existentes. **Se as 9 populações finais caírem em 1 ou 2 casas de 12 × 12, os eixos medem o atrator; se não caírem, trocar os eixos.** Minutos de CPU. |
| 2 | `Descriptors::Shape`, genoma separado, cruzamento 0, log dos descritores | `map_elites.cpp`, `apps/zoo` | ~0,5 dia | O teste `genese-tests` passa; uma rodada curta **anunciada como calibração** (CPU, poucas centenas de avaliações) grava o mapa e os descritores |
| 3 | Gravar os melhores corpos distintos com genoma em **todos** os braços | AFPO (depois que o Coder terminar o `neat.cpp`) | ~0,3 dia | Necessário para a régua do §5 |
| 4 | Régua e script de análise escritos **antes** das rodadas | `analysis/` | ~0,3 dia | O limiar de distância é fixado antes de olhar os dados |
| 5 | E2 com 5 braços × 5 sementes | GPU | ~3,2 a 3,7 dias no total | Confirmação na CPU no próprio script |
| 6 | (Artigo) NSLC com μ = 50; ajuste do ritmo por corpo novo | `neat.cpp` | 1 a 2 dias | Só se o ME-forma mostrar que a forma responde ao algoritmo |

## 7. Perguntas abertas

1. **Felipe:** o que você quer do E2: "o algoritmo que anda mais longe" ou "o algoritmo que dá mais tipos de bicho que andam razoavelmente"? Em Lehman e em Mouret, quem diversifica **empata ou perde** na distância máxima. A régua decide o vencedor.
2. **Felipe:** aceita um mapa de 12 × 12 em vez de 20 × 20 (motivo no §4)? E o mapa final do ME-forma pode virar a tela do Zoológico do site?
3. **Orquestrador:** o "vão sob o corpo" separa mesmo a sola serrilhada de uma perna? Isso tem de ser medido no passo 1, e não suposto.
4. **Orquestrador:** se as casas "com pernas" ficarem vazias no ME-forma, o projeto aceita que o gargalo é a **codificação** e abre a discussão do híbrido estilo Karl Sims (PROJETO_TECNICO §15) antes de gastar mais GPU com algoritmos?
5. **Orquestrador:** o AFPO hoje grava os genomas de todos os corpos distintos que passaram pela população? Sem isso, a régua do §5 não pode ser aplicada.

## Fontes

- Lehman & Stanley, *Evolving a Diversity of Virtual Creatures through Novelty Search and Local Competition*, GECCO 2011 (PDF local `l11`).
- Mouret & Clune, *Illuminating search spaces by mapping elites*, arXiv 1504.04909: https://arxiv.org/pdf/1504.04909
- Medvet, Bartoli, Pigozzi & Rochelli, *Biodiversity in Evolved Voxel-based Soft Robots*, GECCO 2021: https://medvet.inginf.units.it/publications/2021-c-mpbr-biodiversity/
- Pigozzi, Medvet, Bartoli & Rochelli, *Factors Impacting Diversity and Effectiveness of Evolved Modular Robots*, ACM TELO 2023: https://medvet.inginf.units.it/publications/2023-j-pmbr-factors/
- Mertan & Cheney, *Evolutionary Brain-Body Co-Optimization Consistently Fails to Select for Morphological Potential*, arXiv 2508.17464: https://arxiv.org/pdf/2508.17464 ; *Investigating Premature Convergence…*, EuroGP 2024: https://arxiv.org/pdf/2402.09231
- Methenitis, Hennes, Izzo & Visser, *Novelty Search for Soft Robotic Space Exploration*, GECCO 2015: https://staff.fnwi.uva.nl/a.visser/publications/EvolutionaryRoboticsGecco2015.pdf
- Gravina, Liapis & Yannakakis, *Fusing Novelty and Surprise for Evolving Robot Morphologies*, GECCO 2018: https://mail.antoniosliapis.com/papers/fusing_novelty_and_surprise_for_evolving_robot_morphologies.pdf
