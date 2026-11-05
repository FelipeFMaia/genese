# Passagem de bastão — Gênese (SSC0713)

> Para quem assume o projeto (outro agente ou uma pessoa do grupo). Escrito em 2026-11-05 por quem conduziu as fases 1 e 2 junto com o Felipe.
> Leia junto com: [`PROJETO_TECNICO.md`](../PROJETO_TECNICO.md) (especificação), [`docs/DIARIO.md`](DIARIO.md) (decisões e números de cada teste) e o documento de visão no claude.ai (link no topo do PROJETO_TECNICO).
> **Atenção:** algumas seções do PROJETO_TECNICO estão **desatualizadas** em relação ao que foi decidido na Fase 2 (ver §8). Onde houver conflito, valem este arquivo e o DIARIO.

---

## 1. Em uma página: onde estamos

- **Objetivo:** ser um dos melhores trabalhos da disciplina SSC0713 (ICMC-USP, Prof. Eduardo Simões). Algoritmo evolutivo aplicado a um problema real, **muito visual**, com criaturas de gelatina 3D que evoluem corpo e marcha (estilo Xenobots), um zoológico de espécies diferentes e, mais à frente, corridas e uma Arena de lutas. A apresentação é presencial em dezembro de 2026 (a data ainda não foi divulgada). O repositório tem de ter código muito comentado, README e um vídeo.
- **O Felipe quer:** criaturas **com cara de bicho** (lagartos, cavalos, sapos), **variabilidade de espécies** e rigor. **Ele não está satisfeito com as formas atuais**, com razão: são prismas, pirâmides e blobs.
- **Pronto e funcionando:**
  - motor de física de corpo mole em C++ (determinístico e simétrico);
  - CPPN-NEAT;
  - AG com os operadores do professor;
  - MAP-Elites com eixos configuráveis;
  - métricas de comportamento;
  - visualizador 3D e galeria de corpos;
  - 30 testes passando;
  - 2 commits.
- **Próximo passo combinado, ainda não executado:** o **"modo laboratório"**, ou seja, reproduzir fielmente a receita do evosoro (código do laboratório dos Xenobots), em grade **10³**, numa rodada longa noturna. O Felipe pediu esta passagem de bastão antes de aprovar. **Pergunte a ele antes de começar.**

---

## 2. Quem é o Felipe e como ele conduz o trabalho

**Isto é o mais importante deste arquivo.**

### Estilo
- **Passo a passo, com calma.** Ele elogiou explicitamente: parar, raciocinar, fazer **testes pequenos**, avaliar os resultados e decidir o próximo passo com base neles. Ele pede para fazer uma rodada de cada vez ("primeiro faz o A e depois me fala").
- **Quer entender tudo.** Ele não conhece o jargão da área. Termos como "eixo do mapa", "nó oculto", "descritor" e "duty factor" precisam de explicação simples, com analogia e desenho. Quando eu não expliquei, ele se perdeu e disse isso.
- **Olha as criaturas, e o olho dele pega coisas que as métricas não pegam.** Ele percebeu que algumas criaturas andavam 30 m para ficar a 7 m do início, antes de existir a métrica de retidão. Ele também viu que a mais rápida tinha "um pé da frente que finca e vai, parece um animal", quando eu tinha recomendado o contrário só com base em números.
- **Tem ótimas ideias biológicas.** A força do músculo virar gene ("espécies fortes e fracas, tipo uma lagarta"), corridas com rampas, curvas e obstáculos, a Arena de lutas, e "imagina a simetria surgir sozinha".
- **Tem medo de "hardcodar" ou enviesar.** Prefere **medir** se algo surge sozinho a impor. Nas palavras dele: "Veja como fazer essa métrica de marcha sem enviesar DEMAIS todo o nosso ecossistema".
- **Quer registro de tudo**, para fazer depois um relatório "completasso" e mostrar aos colegas de grupo. Mantenha o `docs/DIARIO.md` atualizado (contexto → teste → resultado com números → decisão).
- **Quer ver no navegador.** Ele abre `http://localhost:8765/viewer/` e a galeria. A interface tem de ser legível (fundo escuro em tudo; ele reclamou do menu branco) e a câmera tem de começar aberta.
- **Fica bravo, com razão, quando é contrariado em pedidos explícitos.** O episódio mais grave: ele pediu desde o começo para **não simplificar o tamanho dos bichos** e eu rodei toda a Fase 2 em 6³ sem perguntar. Ele disse: "isso é revoltante". Com ele, assumir o erro de forma direta funciona melhor que justificar.

### Regras fixas
- **Português** em tudo (conversa, comentários e documentação).
- **Commits sem atribuição ao Claude** (nada de `Co-Authored-By` nem rodapé), em nome dele: `Felipe <freitasmaiafelipe@gmail.com>`, que já está no `git config`. O repositório remoto será no GitHub (ainda não criado; o `gh` não está instalado).
- **Nunca reduzir fidelidade sem aprovação** (resolução, duração, complexidade do genoma, orçamento). Proponha com o custo e a perda explicados e espere o "sim".
- **Relatar antes de seguir.** Depois de cada experimento: números, interpretação, recomendação e pergunta. Não encadeie o próximo experimento sozinho.
- Ele autorizou o uso de IA (o professor liberou) e quer que o agente programe tudo, mas **ele precisa conseguir explicar o trabalho** na apresentação.

---

## 3. O que eu aprendi com ele (insights que mudaram o projeto)

1. **O caminho importa, não só o destino.** O deslocamento líquido empatava criaturas eficientes com criaturas doidas. Isso levou às métricas de retidão, tempo no ar, rotação e capotado.
2. **Mais tempo de simulação** (ele sugeriu 15 a 40 s). O teste mostrou que o ranking em 6 s quase não prevê o de 40 s (só 1 do top 20 se mantém). Adotamos 20 s.
3. **Força do músculo como gene**, e "espécies fracas e estáveis, tipo lagarta". Virou eixo do MAP-Elites e se confirmou: as espécies fracas quase nunca capotam (3%).
4. **"O mais rápido parece um animal"**: o olho humano pegou o que nenhuma métrica media. Não recomende só por números.
5. **Não impor simetria**: medir se ela surge. Criamos o índice de simetria bilateral.
6. **"O gerador não é o problema?"**: a desconfiança dele levou à leitura do evosoro, que revelou as 5 diferenças de receita (§5.4).
7. **Corridas e Arena** como Fase 3 (sumô entre criaturas, coevolução e placar Elo).

---

## 4. Estado técnico

### Estrutura
```
core/math/      vec3, detmath (sin/exp/log determinísticos), rng (PCG32), rotation (Müller 2016)
core/body/      voxel_grid (+ maior componente, simetria bilateral), presets (lagarta, quadrúpede, bloco)
core/physics/   params (materiais, mundos), soft_body (o motor)
core/control/   open_loop (ritmo senoidal com fase por músculo)
core/eval/      evaluate (fitness + anti-trapaça + todas as métricas)
core/genome/    cppn (CPPN-NEAT, expressão do corpo, JSON com 17 dígitos)
core/evo/       neat (AG + operadores do professor), map_elites (eixos corpo|marcha)
core/io/        replay_writer (JSON para o visualizador, index)
apps/           replay, bench, evolve, zoo, inspect, gallery
tests/          test_core.cpp (30 verificações)
web/viewer/     visualizador (Three.js, pele Catmull-Clark, gelatina, bloom)
web/gallery/    galeria de corpos aleatórios (abas de comparação)
docs/           DIARIO.md, PASSAGEM_DE_BASTAO.md
```

### Comandos
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4
./build/genese-tests                                   # 30 verificações
./build/genese-replay --world all                      # criaturas feitas à mão
./build/genese-evolve --name X --pop 100 --gens 40 --grid 6 --duration 20
./build/genese-zoo --name X --grid 10 --budget 6000 --duration 20 --descriptors gait --seed 1
./build/genese-inspect runs/X/archive.json --duration 20 [--replay x,y --name X_cXX_YY]
./build/genese-gallery --count 12                      # gera web/gallery/data/gallery.json
python3 -m http.server -d web 8765                     # visualizador: /viewer/  galeria: /gallery/
```
- `runs/` e `runs_*.out` estão no `.gitignore` (resultados locais). Os resumos numéricos estão no DIARIO.
- Replays em `web/viewer/data/*.json` também são ignorados pelo git (só o `index.json` vai).

### A física
Decisões medidas; o histórico completo está no DIARIO e no PROJETO_TECNICO §4.1.
- Euler implícito com **1 iteração de Jacobi** por sub-passo (20 sub-passos por quadro, 1.200 Hz), com diagonal de **Gershgorin** e molas e volume num **bloco único** (ω = 1,5).
- Volume por **integração reduzida no centro** (simétrica).
- Molas em duas passagens (força por mola, depois soma por ponto em ordem fixa), com 1/|d| refinado por Newton.
- **Não volte para Gauss-Seidel:** cria uma direção preferida, e corpos simétricos andam de lado.
- Limitação conhecida: o tecido rígido é só cerca de 3× mais duro que o mole.

### Custo medido (4 núcleos, i5-7300HQ)
| | Por avaliação de 20 s, por thread | Zoológico de 6 mil avaliações |
|---|---|---|
| 6³ | ~1,1 s | 31 a 41 min |
| 10³ | ~4 a 5 s (estimado: medido 2,6 s por 10 s) | **~2,5 a 3,5 h** |

A métrica de pés adicionou cerca de 30%. A GTX 1050 (CUDA 12.7 no WSL) ainda não foi usada. A formulação Jacobi já está pronta para a GPU, mas a 1050 é lenta em double, então teria de ser float, e aí a GPU perde a identidade bit a bit com a CPU.

### Artefatos existentes
- **Linhagem AG:** `proto1` (6³, 6 s).
- **Zoológicos:** `zoo1` (6³, 6 s, ±20%), `zooA20` / `zooA10` (6³, 20 s, ±20% / ±10%) e **`zooB`** (6³, 20 s, força evoluída, eixos força × pés).
- Replays notáveis: `zooB_c02_17` (multípede fraco e reto), `zooB_c17_04` (corredor), `zooB_c12_09` (bípede), `zooB_c10_01` (saltador) e `zooA20_c09_16` (o "pé que finca", de que o Felipe gostou).
- **Galeria:** 10 abas, incluindo "Teste do gerador" (a esfera e as contas confirmam que o gerador funciona).

---

## 5. O que eu aprendi estudando aqui

### 5.1 Física e numérica
- **A ordem do Gauss-Seidel cria viés espacial**, e alternar ida e volta não resolve. Só um solver independente de ordem (Jacobi) preserva a simetria.
- **A decomposição do cubo em tetraedros é assimétrica**; a integração no centro e a quadratura de Gauss são simétricas.
- **Jacobi com média por contagem amolece o material**; com a diagonal "ingênua" do volume, diverge (8 pontos corrigem o mesmo erro). A solução é a diagonal de Gershgorin.
- Molas e volume em **blocos separados brigam**; num bloco único, as forças opostas se equilibram.
- **Teste de ouro:** sem atrito, o centro de massa não pode se mover (conservação de momento). Esse teste separou bug de física de efeito real.
- **Um corpo simétrico não pode andar.** Se ele anda, é artefato. O trote do quadrúpede (simetria de 180°) "andava" 0,76 m por viés numérico.
- **Determinismo:** `-O2`, `-O3` e `-march=native` dão o mesmo hash com `-fno-fast-math -ffp-contract=off` e funções transcendentais próprias.
- **O gargalo era a dependência na memória**, e não sqrt/div nem flags do compilador. Medir com o perfil antes de otimizar (gprof funciona; o perf do WSL não resolve símbolos).

### 5.2 Evolução e métricas
- **Força grátis sempre ganha:** sem custo, os corpos viram 100% músculo; com a força como gene, vai ao máximo. Toda característica "grátis" precisa de custo ou de um eixo próprio.
- **Métrica na nota enviesa; métrica no eixo só organiza** (lição de Mouret & Clune 2015 e de Cully et al. 2015).
- **Avaliação curta premia sorte:** 6 s × 40 s têm Spearman de 0,23. Andar em círculos (corpo levemente assimétrico) só aparece em avaliações longas.
- **Músculo forte → dinâmica caótica:** com ±20%, arredondar os pesos em 10⁻⁶ muda o resultado de 1/4 das elites; com ±10%, a correlação é 0,96. Há uma nota robusta pendente (várias tentativas).
- **Métricas precisam de validação em casos de resposta conhecida:** a rotação somava oscilação (a lagarta "girava" 260°), o capotado teve um denominador errado, os pés foram validados com bloco, lagarta e quadrúpede.

### 5.3 Codificação dos corpos (CPPN)
- Com **0 a 2 nós ocultos**, a CPPN só desenha geometria simples (semiespaços → prismas, cunhas, pirâmides). Esse é o caso das nossas elites (média de 1,9).
- Ativações **só positivas** (|x| e x² crus) em redes grandes geram **cubos maciços**. Hoje estão centradas em [-1, 1].
- **Ligações diretas fortes** fazem a CPPN se comportar como um "plano inclinado".
- **As paredes da grade fatiam o corpo** (faces planas, cara de caixa). Existe `BodySpec.centerFalloff` (presença − k·d²), testado na galeria com k = 2,5: deixa os corpos arredondados, mas ainda sem membros.
- Mesmo em 10³ e 14³, **CPPNs aleatórias não desenham pernas.** Nos artigos, as protuberâncias tipo perna surgem **pela seleção**, e o resultado típico é um "blob com 2 a 4 protuberâncias".

### 5.4 A receita do laboratório (evosoro, de Kriegman: `evosoro/networks.py` e `examples/basic.py`)
1. **Multiobjetivo:** fitness ↑, **idade ↓** (AFPO, diversidade), **número de voxels ↓** ("promover morfologias não triviais") e **energia ↓** (materiais ativos).
2. **Mutação repetida até o fenótipo mudar** e ser válido (até 1.500 tentativas).
3. CPPN mínima **com pesos 0**; os indivíduos aleatórios vêm de mutação pesada (5 nós, 10 ligações, 5 remoções, 100 trocas de função, 100 de peso); pesos limitados a [-1, 1] com σ = 0,5.
4. Ativações: sin, |x|, −|x|, x², −x², √|x|, −√|x|; saídas com sigmoide 2/(1+e⁻ˣ)−1; presença se > 0.
5. Saídas em **árvore de materiais** (forma → músculo ou tecido → tipo); entradas normalizadas em [0, 1] (d medido a partir do canto).
6. Exemplo básico: 6³, 5 s de simulação, 1.000 gerações. Os artigos (Cheney 2013, Mouret & Clune 2015) usam 10³.

### 5.5 Literatura
- **Crocomo & Simões** (artigo do professor, em `MaterialEmPDF/Predacao_por_Sintese.pdf`): predação randômica + síntese (consenso por gene); 700 → 488 gerações. Implementados em `neat.cpp`.
- **Mouret & Clune 2015:** soft robots em 10³; eixos % de osso × % da grade; nota = distância em 10 s; mapa de 128×128.
- **Cully et al. 2015 (*Nature*):** eixo = **duty factor** (6D, um por pata); nota = distância; robusto à escolha de eixos.
- **Karl Sims 1994:** genoma em grafo de partes (membros e segmentos repetidos de fábrica). É o caminho para "bichos com membros".

### 5.6 Ambiente (WSL)
- **Chromium headless:** use o `chrome-headless-shell` do Playwright (`~/.cache/ms-playwright/chromium_headless_shell-1243/...`) com `--password-store=basic --user-data-dir=<tmp> --use-angle=swiftshader --enable-unsafe-swiftshader`. O Chrome completo trava e **abre janela de chaveiro na tela do Felipe** (aconteceu, e ele criou um chaveiro com senha 1234 sem saber o motivo; foi apagado).
- O visualizador e a galeria têm modo foto (`?t=4.2` e `?still=1`); sem isso, o SwiftShader renderiza centenas de quadros e trava.
- **Nunca `pkill -f <padrão>`** com um padrão que apareça na própria linha de comando: mata o shell.
- `pgrep -f` também encontra o próprio comando de verificação, o que dá falso "ainda rodando".
- Não há `pdftotext`/`pdftoppm`; use `pypdf` num venv no scratchpad. PDFs grandes estouram o WebFetch; use a versão ar5iv (HTML).
- `sleep` longo é bloqueado; use `run_in_background` com um laço `until`.

---

## 6. Meus erros, bobeiras e ingenuidades (para não repetir)

1. **Rodei toda a Fase 2 em 6³ sem perguntar**, contrariando um pedido explícito ("não simplifique o tamanho dos bichos"). Foi o pior erro. O resultado foram blobs e a confiança dele abalada.
2. **Prometi "indivíduos exóticos" cedo demais**, antes de ter qualquer evidência de que a codificação conseguia gerar isso.
3. **Mostrei as cobaias feitas à mão (Fase 1) sem explicar** que não eram evoluídas. Ele esperava criaturas exóticas e viu uma lagarta-caixa.
4. **Mudei de 2D para 3D sem avisar com clareza.** Ele ficou confuso sobre "o que é considerado 2D".
5. **Estimativa de custo 5 a 10× otimista** no documento de visão. A estimativa só foi medida depois.
6. **Desenhei um quadrúpede (trote) que, por simetria, não podia andar.** O GS "o fazia andar" e eu quase aceitei.
7. **Recomendei músculo ±10% só com base em números**, ignorando que o ±20% produzia o movimento mais animal. Ele corrigiu.
8. **Métricas com bug que eu mesmo introduzi:** a rotação somava oscilação; o capotado ficou com o denominador errado ao amostrar os pés a 30 Hz; o genoma salvo com 6 casas quebrava a reprodução em dinâmica caótica.
9. **Ativações |x| e x² só positivas** (cubos maciços) e **ligações diretas fortes** (cunhas): defeitos de design da CPPN que só apareceram na galeria. Eu devia ter comparado com o evosoro **antes** de escrever a CPPN, não depois.
10. **Montei errado a fórmula "mesa com pernas"** no teste do gerador (pesos inconsistentes com a ativação que eu tinha acabado de mudar).
11. **Usei jargão sem explicar** ("eixo do mapa", "descritor", "QD-score"). Ele disse que nunca tinha lido isso.
12. **Respostas longas demais e tabelas demais** em alguns momentos. Prefira o essencial: o resultado, o que significa e a pergunta.
13. **Ambiente:** o Chromium abriu o chaveiro na tela dele; o `pkill` matou o shell; um `pgrep` deu falso positivo; o menu ficou branco; a câmera começava perto demais.
14. **Otimizações às cegas** (separar dados quentes, Newton no 1/|d|, duas passagens) antes de medir com o perfil. Quase nada ganhou; o perfil devia vir primeiro.
15. **Confiei em resultados de uma semente só** para comparar configurações. Isso vale como exploração, não como conclusão. Sempre deixe claro.

---

## 7. Recomendações para quem assume

### Imediatas
1. **Pergunte ao Felipe se aprova o "modo laboratório"** (§5.4). Se aprovar, implemente nesta ordem e **teste cada peça na galeria antes de evoluir**:
   1. CPPN no estilo evosoro (pesos iniciais 0, mutação pesada para os aleatórios, ativações com versões negativas, sigmoide nas saídas, pesos em [-1, 1]);
   2. mutação até o fenótipo mudar;
   3. multiobjetivo (Pareto) com **fitness, idade e número de voxels** (e talvez energia), como no AFPO de Schmidt & Lipson;
   4. grade **10³**, 20 s, rodada longa à noite (avise quanto tempo vai levar).
2. **Seja honesto sobre a expectativa:** mesmo assim, o resultado provável é "blob com protuberâncias". Para lagartos, cavalos e sapos, o caminho é o **híbrido estilo Karl Sims** (grafo de membros revestido de voxels moles). Já foi oferecido; ele ainda não decidiu.
3. Antes de qualquer rodada grande: **mostre uma galeria** do que a nova receita gera aleatoriamente e com poucas gerações.

### Depois
- **Nota robusta:** várias tentativas com perturbações mínimas, nota = pior ou média (o músculo forte é caótico).
- **Capotado melhor:** "voltas por segundo" no lugar de "inclinado > 45°" (hoje confunde tombar uma vez com rolar sempre).
- **Controle de simetria:** a mediana de simetria das elites (0,7–0,8) precisa ser comparada com a de **CPPNs aleatórias** antes de afirmar que "a simetria surgiu".
- **Estatística:** pelo menos 5 sementes por configuração nos experimentos finais (E1–E7 do PROJETO_TECNICO).
- **GPU** se o orçamento em 10³ apertar.
- **Fase 3:** sentidos (cérebro de nível 2), pistas (rampas, curvas, obstáculos) e a **Arena** (sumô, coevolução, Elo e torneio do zoológico com "ficha biológica").
- **Fase 4:** site (WASM + Three.js), README de entrega, revisão dos comentários e roteiro do vídeo. Lembre que o vídeo e a apresentação são dele.

### Como trabalhar com ele
- **Uma coisa por vez. Mostre, explique em linguagem simples e pergunte.**
- **Quando ele olhar as criaturas e opinar, leve a sério**: o olho dele é uma métrica.
- **Nunca prometa visual que você não verificou.** Gere screenshots com o headless-shell e olhe antes de anunciar.
- **Registre no DIARIO** a cada decisão, com números.
- **Quando errar, diga qual foi o erro de forma direta.** Não se justifique.

---

## 8. Pendências e inconsistências conhecidas

- `PROJETO_TECNICO.md` desatualizado em vários pontos:
  - ele ainda fala em "10³ na vitrine e 8³ nos experimentos", mas **a regra agora é 10³ sem reduzir sem aprovação**;
  - não menciona os eixos de marcha, a força como gene, as métricas de comportamento nem a receita do evosoro;
  - o roadmap §14 não reflete as rodadas A e B;
  - a Arena e as corridas como Fase 3 estão só no DIARIO.
  Atualize-o.
- O documento de visão no claude.ai (link no topo do PROJETO_TECNICO) também está desatualizado: promete criaturas exóticas e cita 6³, 8³ e 10³ e custos antigos.
- Os replays antigos (`proto1`, `zoo1`) foram gerados com o genoma salvo em 6 casas e com as ativações antigas (|x| e x² crus). **Não são reproduzíveis com o código atual**, porque as ativações mudaram. Para comparações futuras, refaça as rodadas.
- Não existe remoto no GitHub ainda, e o `gh` não está instalado.
- O servidor `python3 -m http.server -d web 8765` foi iniciado a partir da sessão. Se tiver caído, rode de novo.
- Data da apresentação: "SEMANA xxx de dezembro" no README da disciplina. Os nomes dos colegas de grupo ainda não foram informados.
