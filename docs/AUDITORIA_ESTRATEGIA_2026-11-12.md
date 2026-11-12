# Auditoria das estratégias das próximas etapas (O Auditor, 2026-11-12)

> Escopo: etapa 1 de 3 (estratégia). Não é a auditoria completa do código.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]** (com o que faltou), **[INFERÊNCIA]** (com o raciocínio).
> Fontes conferidas: `core/evo/neat.cpp`, `core/evo/neat.hpp`, `core/genome/cppn.cpp`, `core/physics/terrain.cpp`, `core/physics/soft_body.cpp` (contato com o terreno), `runs/*/config.txt`, `log.csv`, `population.jsonl` e `confirmacao_cpu.csv` das rodadas L500, T1–T3, M_*, S_bi_*, e os textos de Cheney 2018 (`c18.txt`), Lehman 2011 (`l11.txt`), EvoGym (`eg.txt`), Pigozzi 2022 (`att.txt`), Nadizar 2023 (`nd.txt`), Rudin 2022 (`r.txt`), Miki 2022 (`m.txt`) e Matthis 2018 (`m2.txt`).

---

## 1. Veredito geral

A direção está certa: terreno, sentidos e controle distribuído são o caminho que a literatura indica para sair da "catraca", e a física do terreno foi feita com cuidado (o chão plano continua idêntico bit a bit, o contato é por ponto e não depende da ordem). Mas **há um problema anterior a tudo isso, e ele não estava na lista**: o algoritmo que roda hoje com o nome de "AFPO com proteção (Cheney 2018)" não é o AFPO de Cheney. Dois operadores do professor, aplicados **depois** da seleção de Pareto, desfazem o mecanismo de idade: a **síntese** injeta a cada geração um clone do campeão com idade 0 no lugar do indivíduo de menor nota, que no AFPO costuma ser justamente o estreante protegido, e o **genocídio** (paciência de 20 gerações) apaga 20 dos 25 indivíduos de 13 a 17 vezes por rodada. As populações finais estão quase monomórficas. Isso pode explicar sozinho o "atrator da cunha" e contamina todas as conclusões tiradas das rodadas AFPO desde o passo 5.

**Os 3 maiores riscos:**
1. **Protocolo evolutivo confundido** (achado C1): as conclusões "a forma é um atrator da representação", "a proteção não teve efeito" e "força e piso não mudam a forma" podem ser efeito do protocolo, e não da CPPN nem da física.
2. **Nota caótica**: cerca de 10% dos genomas mudam mais de 25% entre GPU e CPU, e há casos de 29,0 m → 2,3 m (achado A1). Com pista sorteada, isso se soma ao ruído do terreno. Sem uma nota robusta, as comparações de "recorde" (31,5 contra 29,2 m) não querem dizer nada, e a maldição do vencedor fica garantida.
3. **Ambição × prazo** (achado A4): terreno + sentidos + rede por voxel + coevolução + radiação + Arena, em ~3 semanas de GPU, com n = 1 a 3 sementes por braço. O risco é chegar a dezembro com tudo pela metade e nenhum resultado com estatística.

---

## 2. Achados (do mais grave ao menos grave)

### C1 — CRÍTICO: síntese e genocídio, dentro do AFPO, anulam a proteção do estreante e confundem todas as rodadas AFPO

- **O que é.** Em `runAfpo`, a seleção de Pareto (distância ↑, idade ↓, energia ↓) escolhe os μ = 25 sobreviventes [VERIFICADO: neat.cpp:523]. **Depois** dela:
  - a **síntese** substitui, a cada geração, o indivíduo de **menor nota** pelo consenso da população, com idade 0 (o valor padrão de `Individual::age`) [VERIFICADO: neat.cpp:546–550; neat.hpp:130];
  - o **genocídio** troca os 20 piores por aleatórios quando a melhor nota fica 20 gerações sem subir; depois disso o contador zera e o genocídio volta a cada 20 gerações enquanto não houver melhora [VERIFICADO: neat.cpp:533; neat.hpp:91–92].
- **Evidência nos dados:**
  - **Genocídios por rodada de 500 gerações:** L500 s4/s5/s6 = 9/17/16; T1/T2/T3 = 15/13/15; M planície/Lua/gelo = 15/17/15 [VERIFICADO: `grep -c genocid runs/*/log.csv`]. Na M_plains_s7, foram 5 seguidos, a cada 20 gerações, de 414 a 494.
  - **População final quase monomórfica:** o corpo mais comum (mesmo nº de voxels) ocupa 15 a 22 das 25 vagas em 9 de 10 rodadas (L500_s6: 22/25; M_ice: 22/25; M_moon: 19/25); a exceção é a T1, com 4/25, logo depois de um genocídio [VERIFICADO: `population.jsonl`]. A "variabilidade" que o AFPO deveria manter (rápido e caro convivendo com lento e barato, DIARIO 6/11) não está lá no fim.
  - **O campeão da M_plains_s7 (31,5 m) é um indivíduo de origem "síntese"**, e há de 2 a 5 indivíduos de síntese em cada população final [VERIFICADO: `population.jsonl`]. A síntese de uma população convergida é o próprio campeão; ela entra com idade 0, ou seja, **rejuvenesce a linhagem dominante a cada geração**.
  - **Os imigrantes quase nunca sobrevivem:** aparecem em 1 de 10 populações finais [VERIFICADO]. [INFERÊNCIA] Um imigrante (idade 0, nota baixa) é dominado por qualquer filho do campeão com mudança de corpo (idade 0 pela proteção, nota alta), desde que esse filho gaste no máximo a mesma energia.
  - **O corpo do campeão congela cedo:** a última mudança no nº de voxels do campeão foi na geração 16 (L500_s5), 99 (L500_s6), 96 (M_ice) e 138 (M_plains) [VERIFICADO: `log.csv`, coluna `best_voxels`]. Daí em diante, só o ritmo é ajustado.
- **Agravante:** "mudança de corpo" é qualquer voxel que mude de material [VERIFICADO: cppn.cpp:602], e muitas "mutação (corpo)" das populações finais têm exatamente o mesmo nº de voxels do campeão. A proteção zera a idade de quase-clones. Isso é fiel ao Cheney 2018 sem limiar, mas lá não havia síntese nem genocídio, e eram 5.000 gerações.
- **Impacto.** Invalida como estão escritas: (a) "a proteção não mostrou efeito claro" (passo 5): nos dois braços a síntese injetava idade 0 e o genocídio recomeçava a população; (b) "nem a força nem o piso tiraram a evolução do atrator" e "a cunha é um atrator geral": uma explicação alternativa, igualmente compatível com os dados, é a convergência forçada pelo protocolo; (c) o braço de simetria em andamento herda o mesmo protocolo.
- **Recomendação (testar antes, e é barato):**
  1. Corrigir o desenho, sem apagar os operadores do professor: no AFPO, a síntese e o genocídio devem **passar pela seleção de Pareto**, e não substituir depois dela. Por exemplo: o indivíduo de síntese entra no conjunto de candidatos com a **idade do mais velho de quem ele copia** (ele não é novidade), e o genocídio vira "imigração em massa" (os aleatórios entram como candidatos, sem expulsar ninguém à força), com paciência muito maior (≥ 100 gerações).
  2. **Experimento E2 de verdade** (que é exatamente o que a disciplina quer ver): AFPO puro (`--no-synth --no-genocide`, com a mutação variável e os imigrantes mantidos) × o protocolo atual × o protocolo corrigido, **5 sementes por braço**, 500 gerações, planície. Medir: distância (CPU), nº de corpos distintos na população final, trocas de corpo do campeão, ramificação e "pés". **Custo:** 15 rodadas ≈ 5 lotes de 3 ≈ 2,5 dias de GPU. Sem isso, nenhuma conclusão sobre forma deveria ir para a apresentação.
  3. Gravar a **linhagem** (id do pai) em `best.jsonl` e `population.jsonl`. Hoje `origin` só registra a última operação, e não dá para saber de quem um indivíduo descende.

### A1 — ALTO: a nota é caótica; a GPU e a CPU discordam muito mais do que o documentado

- **Evidência** [VERIFICADO: `confirmacao_cpu.csv`, erro = |GPU − CPU| ÷ GPU, genomas com nota > 0,5 m]:

| Rodada | n | mediana | 90º percentil | casos > 25% | pior caso |
|---|---|---|---|---|---|
| T2_a20_f10_s6 | 61 | 3,7% | 34% | 7 | campeão da ger. 346: 29,0 m (GPU) → 2,27 m (CPU) |
| L500_s5 | 56 | 0,9% | 42% | 9 | 13,8 → 2,75 m |
| T1_a06_f25_s6 | 55 | 0,8% | 31% | 6 | — |
| M_moon_s7 | 52 | 6,2% | 32% | 11 | campeão final 13,5 → 9,8 m |
| M_plains_s7 | 91 | 2,2% | 23% | 4 | um da população: 10,7 → 29,2 m |

  O DIARIO fala em "4,1% em média" (p5B_s1) e o PROJETO_TECNICO em "≤ 1% na maioria das criaturas". A mediana é baixa, mas a cauda é grossa, e é na cauda que a seleção trabalha (a seleção pega o máximo).
- **Leitura** [INFERÊNCIA]: não é "erro da GPU". A dinâmica é caótica para uma fração dos genomas (o DIARIO já tinha visto isso na rodada A, arredondando pesos em 1e-6). A nota da CPU é **uma amostra** dentre muitas possíveis, e não "a verdade". O site só reproduz a CPU porque ela é determinística.
- **Impacto:** maldição do vencedor (campeões escolhidos por um pico de sorte), recordes não comparáveis e conclusões de n = 1 sem sentido. No terreno, soma-se ao ruído do sorteio da pista.
- **Recomendação:** (1) **medir antes de decidir**, na CPU: 50 genomas das populações finais × 10 microperturbações (por exemplo, a posição inicial deslocada em 1 mm, ou uma fase global somada de 1e-3 rad), com o coeficiente de variação por genoma. Custo: ~50 × 10 × 24 s ÷ 4 threads ≈ 50 min de CPU. (2) **Nota robusta** na evolução: média (ou quantil de 25%) de K = 3 avaliações perturbadas. Custo: 3× por avaliação; no terreno, ela sai quase de graça (ver decisão 3). (3) Toda nota reportada vem da CPU, como média de ≥ 10 perturbações ou pistas, com intervalo de confiança.

### A2 — ALTO: a "descoberta do pulo na Lua" não se sustenta

- **Evidência** [VERIFICADO: `runs/M_moon_s7/confirmacao_cpu.csv`, coluna `no_ar_cpu`]: o campeão da **geração 0** na Lua já fica **86,5%** do tempo no ar (gerações 5 e 6: 68% e 87%); o campeão final, 54,7%. **A evolução diminuiu o tempo no ar.** Na planície acontece o mesmo: de 11 a 15% (gerações 0 a 2) para 3%. No gelo, 0% desde o início.
- **O que se sustenta:** os "pés" na planície subiram de 1,35 (geração 0) para 7,06 (final) [VERIFICADO]. Isso é adaptação de verdade, mas com n = 1.
- **Recomendação:** reescrever a leitura em DIARIO:452. Na Lua, qualquer corpo pulsando passa a maior parte do tempo no ar; a evolução **domou** o pulo (de 87% para 55%). Para dizer que ela "escolheu" alguma coisa, é preciso comparar com a linha de base aleatória, como foi feito para a simetria. Também "no gelo, o corpo encolhe até o mínimo" está confundido com o **objetivo de energia** (que empurra todo corpo para o mínimo quando a distância quase não discrimina): falta um braço sem o objetivo de energia antes de atribuir isso ao gelo.

### A3 — ALTO: o desenho dos sentidos e do controle (decisão 4) está superdimensionado para evolução e copia escalas de RL

- Rudin 2022 usa **108 amostras ao redor da base** [VERIFICADO: r.txt:243], mas treina com PPO, 4.096 robôs e lotes de 98.304 passos × 1.500 atualizações [VERIFICADO: r.txt:340–341]. Miki 2022 usa um codificador recorrente com atenção treinado por imitação e RL [VERIFICADO: m.txt:32–33]. Esses números de sensores vêm de métodos com gradiente e ~10⁸ amostras; **não se transferem** para uma evolução que recebe ~10⁴ notas escalares por rodada [INFERÊNCIA].
- Nadizar 2023: 625 parâmetros é o **máximo** testado, com morfologia **fixa** (bípede de 10 voxels), 20.000 avaliações por rodada, e "o número |θ| de parâmetros afeta a eficiência da busca" [VERIFICADO: nd.txt:864, 908, 1053–1058]. A ESPEC §6 usa "acima do maior valor visto (625)" como argumento **a favor** de 600 a 1.000 genes. É o contrário do que o artigo indica.
- Pigozzi 2022: morfologias fixas (bípede, pente), 20.000 avaliações, a atenção com 73 parâmetros no bípede [VERIFICADO: att.txt:250, 410]. Nenhum dos dois coevolui o corpo.
- Cheney 2018: com controlador neural em malha fechada, a coevolução anda **13,9 a 31,3 voxels**, contra **60,7** com o seno em malha aberta; e ali o limiar de 20% na proteção passa a ser necessário [VERIFICADO: c18.txt:416–425].
- **Recomendação:** ver a decisão 4 (§7). Em resumo: controle **residual** sobre o seno (começando em zero), poucos parâmetros (~100 a 250), percepção 1D na versão 1 do terreno e, primeiro, cérebro evoluído sobre corpos **fixos**.

### A4 — ALTO: o escopo até dezembro não cabe com rigor

- [INFERÊNCIA, a partir do custo VERIFICADO no DIARIO: 3 rodadas de 500 gerações ≈ 11 a 13 h de GPU] De 12/11 a ~5/12 há ~23 dias, ou seja, ~45 lotes de 3 rodadas na planície, ou ~22 lotes no terreno com reavaliação (2×). Com a GPU dividida com o desenvolvimento, conte com metade: **~30 a 60 rodadas no total**. Isso dá 4 a 6 comparações com 5 sementes por braço, não mais.
- Arena (colisão entre dois corpos moles, sentido do adversário, coevolução com Elo) é física nova de alto risco, e o DIARIO de 10/11 já diz isso. **Recomendação:** Arena só como demonstração no site, com criaturas já evoluídas e colisão simplificada, ou depois de dezembro. Não como resultado científico.

### M1 — MÉDIO: o braço de controle da simetria tem n = 1 (o tratamento tem n = 3)

- `experiments/simetria.sh`: S_bi_s7, s8 e s9 (bilateral) contra **só** a M_plains_s7 como controle [VERIFICADO]. As sementes 8 e 9 não têm par. A "mesma semente" também não dá a mesma população inicial em espaço de corpo (a geração 0 da S_bi_s7 tem o melhor com 186 voxels; a da M_plains_s7, com 894) [VERIFICADO: `log.csv`]. Isso não é um defeito (os genomas são os mesmos), mas precisa ser dito.
- E a rodada usa o protocolo de C1. **Recomendação:** deixe-a terminar (é custo afundado e serve de piloto), mas **não tire conclusões dela**. Refaça a simetria com o protocolo corrigido: 5 sementes × (bilateral, controle), ≈ 3,5 lotes ≈ 1,7 dia.

### M2 — MÉDIO: as conclusões da triagem e dos três mundos pedem ressalva explícita de n = 1

- Triagem: mesma semente nos três braços (o DIARIO já ressalva) e n = 1 por braço. Três mundos: n = 1 por mundo, e a Lua com erro GPU × CPU médio de 21,5% [VERIFICADO: `M_moon_s7.confirmacao.txt`]. Com o C1 por cima, a força da evidência é a de um **piloto**. Os textos do DIARIO estão razoavelmente ressalvados, exceto o A2.

### M3 — MÉDIO: terreno — a pressão seletiva pode ir para o "tamanho", e não para as "pernas"

- Obstáculos com tamanho absoluto (cerca de até 20 cm, buraco de até 40 cm), enquanto os corpos variam de 100 a 1.000 voxels (até ~1 m de altura) [VERIFICADO: terrain.cpp; piso de 10%]. [INFERÊNCIA] Uma cunha de 1 m rola por cima de uma cerca de 20 cm e cobre um buraco de 40 cm. O terreno pode só selecionar corpos grandes, e não membros.
- A dificuldade cresce com a **distância** ao longo da pista [VERIFICADO: terrain.cpp, `sized()`]. A nota Δx mistura velocidade e habilidade: quem é rápido no trecho fácil ganha, e só os melhores chegam a ver obstáculos difíceis.
- **Os campeões da planície andam em qualquer direção.** A nota na pista é o avanço em +x [VERIFICADO: DIARIO 11–12/11]. Calibrar com eles exige **girá-los** para que a direção natural deles aponte para +x; senão, a calibração mede a direção, e não a habilidade [INFERÊNCIA].
- **Recomendação:** ver a decisão 2 (§7).

### B1 — BAIXO: inconsistências de documento (para a auditoria completa)

- PROJETO_TECNICO §12 ainda prevê E1–E4 em **8³** (D4 diz 10³). §9 e §14 falam em "≤ 1% na maioria" (ver A1). `InnovationTracker::newGeneration` só é chamado no AG de espécies (neat.cpp:289), e não no AFPO [VERIFICADO]: no AFPO, a divisão de uma mesma ligação ganha sempre o mesmo nó, para sempre. Provavelmente é inofensivo; conferir na auditoria completa.

---

## 3. Economias indevidas (e economias sensatas)

| Item | Hoje | Sugestão | Motivo |
|---|---|---|---|
| Sementes por braço | 1 a 3 | **≥ 5** (ideal 10) em toda comparação que vá para a apresentação | Com n = 3, nem Mann-Whitney chega a p < 0,05 (com 3 contra 3, o menor p bilateral é 0,1) [INFERÊNCIA: tabela exata do U]. |
| Controle da simetria | n = 1 | igual ao tratamento | M1 |
| Nota | 1 avaliação | K = 3 perturbações (ou pistas comuns) | A1 |
| Linhagem | só `origin` | id do pai em tudo | sem ela, não há "árvore da vida" no site nem análise de radiação |
| Paciência do genocídio | 20 gerações | ≥ 100, ou genocídio como imigração | C1 |
| **Sensata:** μ = 25 | — | manter por enquanto | com a GPU saturada por 3 rodadas, mais sementes valem mais que μ maior [INFERÊNCIA] |
| **Sensata:** perfil 1D H(x) na versão 1 | — | manter | isola a pergunta "terreno → membros?" sem misturar navegação lateral |
| **Excesso (o contrário de economia):** 100 a 150 amostras de visão e 600 a 1.000 genes | — | 8 a 16 amostras 1D e ~100 a 250 genes | A3: o tamanho prejudica a busca; nada indica que ajude |

---

## 4. O que está bem feito

- **Física do terreno:** o terreno plano dá o chão antigo **bit a bit**, há teste de parede de 40 cm e de buraco, e o contato é por ponto e independente de ordem [VERIFICADO: DIARIO, teste 17; soft_body.cpp:561–598]. O argumento contra o tunelamento confere: 25 m/s × 1/2400 s = 1,04 cm por sub-passo, menos que uma célula de 5 cm.
- A **trava de segurança** (a GPU recusa terreno em vez de simular no plano em silêncio) é exatamente o tipo de cuidado que faltava antes.
- A **ESPEC escrita antes do código, com rótulos**. As citações que conferi batem: Pigozzi §4 (sorteio a cada avaliação e reavaliação dos retidos; 10 terrenos inéditos) [VERIFICADO: att.txt:270–275, 302–303]; Nadizar (16 terrenos inéditos, evolução no plano) [VERIFICADO: nd.txt:1053–1056]; EvoGym (o controle periódico impede tarefas não periódicas) [VERIFICADO: eg.txt:123, 384–386]; Matthis (2 a 4 passos à frente) [VERIFICADO: m2.txt:283]; Lehman 2011 (convergência para uma morfologia) [VERIFICADO: l11.txt:14–15].
- A medição da simetria **contra a linha de base aleatória** foi o desenho certo, e deveria ser o padrão para toda afirmação do tipo "a evolução escolheu X" (ver A2).
- A confirmação na CPU de todos os campeões e da população final é o que permitiu achar A1 e A2.

---

## 5. Conclusões do DIARIO que não se sustentam ou pedem ressalva

1. **"Na Lua, a evolução descobriu o pulo"** (DIARIO:452): falsa como está escrita (A2).
2. **"A proteção do estreante não mostrou efeito claro"** (passo 5): o teste não foi limpo (C1).
3. **"Nem a força nem o piso tiraram a evolução do atrator; a cunha é um atrator geral"**: há uma explicação rival não testada (C1). Também falta a linha de base da ramificação e da "cunha" em CPPNs aleatórias, como foi feito para a simetria.
4. **"No gelo, o corpo encolhe até o mínimo"**: confundido com o objetivo de energia (A2).
5. **"Erro GPU × CPU ≤ 1% na maioria" / "4,1% em média"**: verdade na mediana e enganoso na cauda (A1).
6. **"AFPO preserva variabilidade"**: não se vê nas populações finais (C1).

---

## 6. Perguntas abertas

1. **Felipe:** os operadores do professor são obrigatórios em **todas** as rodadas, ou podem ser um braço experimental (E2)? Mostrar que a síntese, aplicada fora da seleção, mata a proteção do AFPO, e como adaptá-la para não matar, é um resultado bom para a disciplina.
2. **Orquestrador:** com a correção de C1, a "cunha" continua? Se sim, aí sim a explicação pela representação ganha força.
3. **Felipe:** o que conta como sucesso em dezembro: "um bicho com pernas", "um resultado estatístico limpo" ou "um site lindo"? Os três ao mesmo tempo não cabem com rigor (A4). Sugiro: 2 resultados limpos (E2 e terreno → forma) + o site.
4. Qual é a medida oficial de "tem pernas"? Sem um número definido **antes** das rodadas (ramificação, nº de apêndices, pés), "apareceram pernas" vira julgamento no olho.
5. A Arena é para dezembro ou para o artigo?
6. A nota robusta usa a média ou um quantil? A média premia o "às vezes brilhante"; o quantil de 25% premia o confiável. Para obstáculos, o quantil faz mais sentido [INFERÊNCIA].

---

## 7. Recomendações por decisão (1 a 7), com custo

| # | Decisão | Recomendação | Custo |
|---|---|---|---|
| 1 | Diagnóstico das formas e desenho dos experimentos | **Mudar o desenho.** As conclusões valem como piloto, não como resultado. Primeiro o E2 do C1 (AFPO puro × atual × corrigido, 5 sementes). Em paralelo, na CPU: linha de base da ramificação e da "cunha" em 3.000 CPPNs aleatórias (como na simetria). Corrigir A2. A simetria: terminar a rodada atual como piloto; refazer com 5 × 5 no protocolo corrigido. | E2: ~2,5 dias de GPU; linhas de base: minutos de CPU; simetria: ~1,7 dia |
| 2 | Terreno | **Manter a física; testar antes os parâmetros da pista.** (a) Calibrar na CPU, com os campeões **girados para +x** e com os bichos feitos à mão, em pistas de **um tipo de obstáculo** e **dificuldade fixa** (por exemplo, cercas de 5, 10, 15, 20, 30 cm), gerando curvas de "taxa de sucesso × altura" como as de Miki (degraus > 32 cm, VERIFICADO m.txt:188). Escolher a faixa em que as cunhas atuais falham ~50%. (b) Medir os obstáculos também em relação à altura do corpo (M3). (c) Trocar a "dificuldade por distância" por uma **dificuldade por geração**, ajustada ao desempenho da população (currículo de Rudin, VERIFICADO r.txt:210), com a nota = avanço em pista de dificuldade conhecida. (d) Teste de abuso do atrito de parede: um corpo empurrando a parede consegue "subir" por ela? | Calibração: ~2 a 4 h de CPU; código: ~meio dia |
| 3 | Protocolo de pista sorteada no AFPO | **Mudar o como, manter o quê.** Usar **pistas comuns por geração**: K = 2 ou 3 pistas sorteadas por geração, as **mesmas para todos** (pais, filhos, imigrantes); pais reavaliados nelas; a nota do pai = média das pistas que ele já viu (as últimas 5, por exemplo). Números aleatórios comuns reduzem a variância das **diferenças**, que é o que a seleção usa, e a média resolve o ruído caótico (A1) junto com o do terreno. A idade não muda. Teste final: ≥ 10 pistas inéditas por nível de dificuldade, na CPU, e razão de generalização (Nadizar). | (2μ + 2)·K por geração: 2× (K = 1, como Pigozzi) a 3× (K = 2 com reavaliação). Ou seja, 1 lote de 3 rodadas de 500 gerações ≈ 1 a 1,5 dia de GPU |
| 4 | Sentidos e controle | **Mudar.** (a) Versão 1: o terreno é 1D, então a grade 2D é redundante. Use uma **faixa 1D de 8 a 16 alturas** relativas ao corpo, densa perto (EvoGym usa 11 colunas, segundo o Literato [NÃO VERIFICADO por mim no apêndice]), **à frente e atrás** (a catraca anda em qualquer sentido em relação aos próprios eixos; Rudin amostra **ao redor** da base). (b) **Convolução: sim, mas pelo motivo certo.** Não por ser visão computacional, e sim porque o compartilhamento de pesos derruba os parâmetros (uma MLP de 150 → 16 entradas e saídas já tem ~2.400 pesos, e sozinha estoura os 1.000 genes) e porque um detector de cerca deve ser o mesmo a 50 cm ou a 1 m. Proposta: conv 1D, 2 a 4 filtros de tamanho 3 a 5, sem pooling global (a distância importa), latente de 4 a 8 números. (c) Controle **residual**: s = A·sin(2πft + φᵢ) + Δ(rede), com a saída começando em **zero**. O bicho cego atual vira o ponto de partida, e o E5 (cego × com sentidos) fica limpo. Controle direto só como braço posterior (Cheney 2018: o neural direto anda 1/4). (d) Rede por voxel com mensagens por lado: manter, mas pequena (~100 a 250 parâmetros no total); a atenção local de Pigozzi (73 parâmetros) é uma alternativa igualmente boa. (e) Otimizador: os pesos como **terceira parte do genoma** (corpo / ritmo / cérebro), com mutação gaussiana dentro do AFPO e o **limiar de 20%** na proteção (Cheney 2018). CMA-ES completo em 1.000 dimensões não é recomendável [INFERÊNCIA: matriz de 10⁶ e aprendizado lento da covariância com ~10⁴ avaliações]. Se quiser CMA-ES, use-o só no experimento de corpo fixo. (f) **Ordem:** primeiro o cérebro sobre **3 corpos fixos** (os campeões cegos), como em Pigozzi e Nadizar; depois a coevolução. (g) Falta no desenho: o referencial do corpo (como definir "frente" num corpo mole: a rotação de casamento de forma), a frequência de controle (Pigozzi age a cada ~0,33 s, VERIFICADO att.txt:280–281; Nadizar testou 60 e 4 Hz) e o ruído nos sensores (Pigozzi usa). | Código: 3 a 5 dias; corpo fixo: 3 corpos × 5 sementes × 2 braços ≈ 5 lotes ≈ 3 a 5 dias de GPU com pista |
| 5 | Radiação adaptativa | **Manter o objetivo, mudar o desenho.** "O mesmo ancestral" exige um **ancestral comum evoluído**: rodar uma população na planície (por exemplo, 250 gerações), gravá-la e ramificá-la em planície (controle), gelo, Lua e pista, com 5 sementes de mutação por ramo. Medir a divergência dos descritores de corpo e a **matriz de transplante recíproco** (casa × fora; é o E6, e na CPU sai barato). É um desenho clássico de evolução experimental e muito defensável. A Arena fica fora disso para dezembro (A4). | 4 ramos × 5 sementes × 250 gerações ≈ 7 lotes ≈ 3 a 4 dias de GPU |
| 6 | Empurrões (simetria, ancestral semeado, molde) | **Manter, sempre com controle de mesmo n.** O experimento das "cobras" (pernas que somem no plano e ficam na pista) é o mais bonito e publicável da lista (seleção relaxada / órgãos vestigiais). Problema prático: a CPPN não "recebe" um corpo pronto. É preciso **ajustar uma CPPN ao molde** (evolução só de forma, sem física, em minutos) ou usar o molde como máscara. Definir a medida de "perna" antes. Só depois do E2 e da calibração da pista. | Ajuste da CPPN: ~meio dia de código; experimento: 2 braços × 5 sementes ≈ 3,5 lotes com pista ≈ 2 a 3 dias |
| 7 | Orçamento e sequência | **Prematuro: "treino extensivo nos mapas" agora.** Mas uma rodada **cega na pista**, com controle no plano e 5 sementes, não é prematura: ela responde "o terreno, sozinho, cria membros?" (a lacuna que o Literato apontou) e é o braço "cego" do E5. Ela deve vir **depois** do E2 (C1) e da calibração. Mais gerações (1.000) só no braço vencedor. | ver o plano abaixo |

---

## 8. Plano recomendado (ordem, e o que verificar antes de gastar GPU)

**Hoje e amanhã (CPU, sem GPU nova):**
1. Deixar a S_bi_* terminar (piloto). Enquanto isso:
2. Corrigir C1 no código (síntese e genocídio como candidatos do Pareto; a síntese herda a idade; linhagem gravada). Teste: AFPO reproduzível; o braço "puro" com `--no-synth --no-genocide` idêntico ao de hoje sem esses operadores.
3. Medição do caos (A1): 50 genomas × 10 perturbações na CPU (~1 h).
4. Linhas de base aleatórias para a ramificação e a "cunha" (minutos).
5. Calibração da pista na CPU com campeões girados para +x e com os bichos feitos à mão (M3, decisão 2).
6. Corrigir o DIARIO (A2 e as ressalvas da §5) e a §15 do PROJETO_TECNICO.

**GPU, nesta ordem** (cada bloco só começa com o anterior verificado):

| Bloco | O quê | Rodadas | GPU (aprox.) |
|---|---|---|---|
| G1 | **E2**: AFPO puro × atual × corrigido, planície, 5 sementes, 500 gerações | 15 | ~2,5 dias |
| G2 | Simetria no protocolo vencedor: bilateral × controle, 5 + 5 | 10 | ~1,7 dia |
| G3 | **Terreno cego** (pistas comuns por geração, K = 1 com reavaliação): pista × planície (a planície reaproveita o G1), 5 sementes | 5 | ~2 dias |
| G4 | **Cérebro sobre corpo fixo** (residual, conv 1D, mensagens): cego × com sentidos, 3 corpos, 5 sementes | 15 a 30 | ~4 a 6 dias |
| G5 | **Radiação** a partir de um ancestral comum (planície, gelo, Lua, pista) + matriz de transplante na CPU | 20 | ~3 a 4 dias |
| G6 | Se sobrar: coevolução corpo + cérebro na pista; "cobras" | 10 | ~3 dias |

Total G1–G5: ~13 a 16 dias de GPU, o que cabe até ~5/12 com folga para o desenvolvimento e para o site. **Verificar antes de cada bloco:** os testes passam; a configuração foi gravada e conferida (força, piso, mundo e pista **no genoma e no config**); a confirmação na CPU está agendada no próprio script; a métrica de forma está definida antes da rodada.

**A entrega da disciplina** (README, comentários, vídeo) precisa de um dono e de uma data a partir de ~25/11, independente do G6.
