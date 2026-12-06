# Gênese: roteiro de slides (12 minutos)

SSC0713 · Sistemas Evolutivos Aplicados à Robótica · ICMC-USP · Prof. Eduardo do Valle Simões
Site: https://genese-8eb.pages.dev · Repositório: https://github.com/FelipeFMaia/genese

**Para que serve este roteiro.** É a base para montar os slides de uma apresentação de no máximo 12 minutos e um resumo para o grupo estudar. Cada slide traz o conteúdo em tópicos curtos, o que falar em uma a três frases, e, quando há parâmetros, uma tabela com a referência exata no código (`arquivo:linha`, conferida no código atual). Todo número vem de um arquivo do projeto, citado entre colchetes. Quando o padrão do código difere do que as rodadas finais usaram, a tabela diz os dois.

**A história em uma frase.** Escrevemos do zero um mundo com física de gelatina e deixamos a evolução inventar corpo e marcha de robôs moles; ela inventou bichos que andam bem (36 m em 20 s), os operadores e a proteção do estreante mantiveram mais formas, mas os bichos não criaram pernas, o cérebro não aprendeu a olhar a pista e a lição mais firme é que **o corpo manda mais que o controle**.

| bloco | slides | tempo |
|---|---|---|
| 1. Introdução: a ideia, o bicho e o mundo | 1 a 4 | ~3 min |
| 2. Os algoritmos e os seus parâmetros | 5 a 10 | ~3,5 min |
| 3. Escala e resultados | 11 a 15 | ~3,5 min |
| 4. Demonstração e fechamento | 16 e 17 | ~2 min |
| **total** | **17 slides** | **~12 min** |

---

## Bloco 1. Introdução: a ideia, o bicho e o mundo (~3 min)

### Slide 1 — Gênese: robôs moles que se inventam sozinhos

- Um algoritmo evolutivo inventa, ao mesmo tempo, o **corpo** e o **jeito de andar** de criaturas de gelatina em 3D.
- Física, evolução, versão para GPU e site escritos do zero (C++17 e JavaScript), sem biblioteca de física nem de evolução.
- O recordista: **149 voxels, 36,17 m em 20 s** (~1,8 m/s, o passo de quem anda com pressa), na geração 1.408.
- O site re-simula cada bicho ao vivo no navegador: não é vídeo.

**O que falar.** "Ninguém desenhou este bicho. Ele nasceu de um bloco aleatório e, depois de 1.408 gerações de seleção natural simulada, aprendeu a correr. Hoje vamos contar como montamos esse mundo, que algoritmos usamos e o que descobrimos, inclusive o que não deu certo."

**Imagem:** `docs/apresentacao/img/abertura.jpg` (abertura do site com o recordista e a trilha de 58 recordistas).

[Fontes: README §1; `docs/CONFERENCIA_FINAL_2026-12-03.md` §3 (36,17 m, 149 voxels, g1.408, 58 recordistas, conferidos em `web/data/trilha_LG_lim_s17.json`).]

### Slide 2 — De onde veio a ideia

- **Karl Sims (1994):** criaturas de blocos rígidos com corpo e cérebro evoluídos.
- **Cheney et al. (2013):** robôs moles de voxels com vários materiais, corpo descrito por uma CPPN e evoluído por NEAT; grade de 10³.
- **Kriegman et al. (2020), Xenobots:** corpos projetados por evolução em simulação e depois montados com células vivas de rã.
- **Nossa pergunta:** se a seleção natural simulada desenhar corpo e controle juntos, o que ela inventa? E o que muda com os operadores da disciplina, com o terreno e com um cérebro com sentidos?

**O que falar.** "Partimos de três trabalhos: Sims mostrou que dá para evoluir criaturas inteiras; Cheney trouxe isso para robôs moles de voxels; os Xenobots mostraram que esses corpos podem sair do computador. A medida de sucesso é a distância em 20 s, mas o que mais nos interessava era a forma dos corpos."

[Fontes: README §1 e §11; PROJETO_TECNICO §1, §16.]

### Slide 3 — O bicho: voxels e três materiais

- **Voxel** = o "pixel 3D": um cubinho de 10 cm e 1 kg. O corpo cabe numa caixa de 10 × 10 × 10 voxels (1 m³), a escala da literatura.
- Cada voxel é vazio, **tecido mole**, **osso** (rígido) ou **músculo**.
- O músculo incha e encolhe como um seno: até ±20% do tamanho, de 0,5 a 4 batidas por segundo, cada um com a sua **fase** (atraso).
- Manter tecido custa energia: músculo custa mais que mole, que custa mais que osso.
- Limpeza fixa: só fica o maior pedaço conectado; corpo sem músculo ou pequeno demais tem nota zero.

| parâmetro | valor | onde está |
|---|---|---|
| aresta do voxel | 0,1 m | `core/physics/params.hpp:28` |
| densidade → massa do voxel | 1000 kg/m³ → 1 kg | `core/physics/params.hpp:29` |
| rigidez das molas: mole / músculo / osso | 4.000 / 8.000 / 150.000 N/m | `core/physics/params.hpp:32-34` |
| rigidez de volume (gelatina, Poisson ≈ 0,48) | 3·10⁸ N/m⁵ | `core/physics/params.hpp:44` |
| força do músculo (amplitude) | 0,20 (±20%) | `core/physics/params.hpp:50`; faixa do gene 0,05–0,20 em `core/genome/cppn.hpp:42` |
| frequência do músculo (gene) | 0,5 a 4 Hz (padrão inicial 2 Hz) | `core/genome/cppn.cpp:31`; `core/physics/params.hpp:52` |
| custo de manutenção: músculo / mole / osso | 1 / 0,35 / 0,2 por voxel | `core/evo/neat.hpp:321` (padrão 0 = desligado; as campanhas usaram `--material-cost 1,0.35,0.2`) |
| piso de tamanho | 25% da grade no padrão; **10%** nas campanhas | `core/genome/cppn.hpp:258`; `--min-fill 0.10` no `config.txt` das rodadas |

**O que falar.** "O voxel é a peça de montar: 10 cm, 1 kg. O osso é quase 40 vezes mais duro que o tecido mole, e o músculo é o único que se mexe sozinho. Sem custo de energia, o algoritmo descobriu que o melhor corpo é um cubo maciço de 999 voxels de músculo; por isso o músculo custa 1, o mole 0,35 e o osso 0,2, numa proporção inspirada no metabolismo de tecidos (Elia, 1992)."

[Fontes: PROJETO_TECNICO §4.1, §5, §8.2; DIARIO 06/11 (cubo de 999 voxels, `docs/DIARIO.md:261`); `runs/LG_lim_s17/config.txt` (configuração do recordista: `costMuscle=1`, `costSoft=0,35`, `costRigid=0,2`, `minFill=0,10`, `muscleAmp=0,2`).]

### Slide 4 — O mundo: uma física de gelatina feita por nós

- Cada canto de voxel é um ponto com massa; cada voxel tem **28 molas** (12 arestas, 12 diagonais de face, 4 internas) e resiste a mudar de volume.
- Os pontos andam no tempo por **Euler implícito**, estável mesmo com o osso duro, resolvido por **iterações de Jacobi**: todos os pontos são corrigidos ao mesmo tempo, então não há direção preferida.
  - Com Gauss-Seidel (ordem fixa), uma lagarta simétrica escorregava 86 cm para o lado; com Jacobi, um bloco simétrico fica em 0,000 m.
- **Determinismo bit a bit** entre o programa nativo e o navegador (WebAssembly): funções matemáticas próprias, sem `-ffast-math` nem FMA, gerador aleatório PCG32 próprio. Conferido nos 41 campeões do site.
- **GPU:** a mesma física em CUDA, em `float`: ~0,8 s por avaliação de 20 s contra ~24 s num núcleo da CPU. A GPU busca; a CPU (em `double`) confirma todo número reportado.

| parâmetro do simulador | valor | onde está |
|---|---|---|
| quadro | 1/60 s | `core/physics/params.hpp:55` |
| sub-passos por quadro | 40 (2.400 passos por segundo) | `core/physics/params.hpp:59` |
| iterações de Jacobi por sub-passo | 2 | `core/physics/params.hpp:69` |
| relaxação ω | 1,0 | `core/physics/params.hpp:65` |
| amortecimento global | 0,8 s⁻¹ | `core/physics/params.hpp:60` |
| gravidade | 9,81 m/s² | `core/physics/params.hpp:103` |
| atrito estático / dinâmico | 1,0 / 0,8 | `core/physics/params.hpp:104-105` |
| assentamento / rampa dos músculos | 0,5 s / 0,25 s | `core/physics/params.hpp:72-73` |
| margem de velocidade na GPU (regra antiga) | 85% do limite da CPU | `gpu/gpu_eval.cu:61` |

**O que falar.** "A escolha mais importante do projeto foi Jacobi em vez de Gauss-Seidel: é um pouco mais lento para convergir, mas não inventa um lado preferido no mundo e roda em paralelo na placa de vídeo. Com 40 sub-passos e duas iterações, o osso ficou 19 vezes mais duro que a gelatina (o certo seria 43; antes era só 5)."

[Fontes: PROJETO_TECNICO §4.1, §4.2, §9, §14 (passo 3b: ~7× os 4 núcleos); DIARIO `docs/DIARIO.md:31`, `:38`, `:207-211`; README §2 (41 campeões).]

---

## Bloco 2. Os algoritmos e os seus parâmetros (~3,5 min)

### Slide 5 — O genoma: uma CPPN que desenha o corpo

- Em vez de um gene por voxel (1.000 genes, corpos com cara de ruído), uma **regra**: a CPPN (*Compositional Pattern-Producing Network*, Stanley 2007).
- Ela recebe as coordenadas de cada célula e responde: há voxel aqui? De que material? Em que fase o músculo bate?
- As funções dão forma: seno → repetição; gaussiana → simetria; valor absoluto → espelho.
- Genoma em duas partes isoladas, **corpo** e **ritmo** (equivale a duas CPPNs, Cheney et al. 2018).
- O mesmo genoma pode ser desenhado em qualquer resolução.

| item | valor | onde está |
|---|---|---|
| entradas | 5: x, y, z, distância ao centro, constante | `core/genome/cppn.hpp:52` |
| saídas | 5: presença, mole, rígido, músculo (vence o maior), fase | `core/genome/cppn.hpp:53` |
| ativações | identidade, seno, gaussiana, sigmoide, tanh, abs, quadrado | `core/genome/cppn.hpp:45` |
| limite dos pesos | ±6 | `core/genome/cppn.cpp:30` |

**O que falar.** "Perguntamos à rede, em cada um dos mil pontos da caixa, se ali existe voxel e de que tipo. Como é uma regra e não uma lista, uma mutação muda o corpo de forma coerente, uma faixa engrossa, um lado espelha o outro."

[Fontes: PROJETO_TECNICO §6.1, §6.5; README §1.]

### Slide 6 — NEAT: evoluir os pesos e a forma da rede

- **NEAT** (Stanley & Miikkulainen, 2002): mutações mudam peso, criam ligação, inserem nó, trocam a função de um nó, ligam ou desligam ligações.
- **Número de inovação:** cada ligação nova recebe um "número de série" que permite alinhar redes de formatos diferentes no cruzamento.
- **Especiação:** distância δ = c₁E/N + c₂D/N + c₃W̄; limiar que se ajusta ±10% por geração para manter ~8 espécies; nota dividida dentro da espécie.
- Mudança nossa, vinda do código dos Xenobots (evosoro): **uma mutação pequena por filho, repetida até o filho ser viável e diferente do pai.** A mudança típica do corpo caiu de ~40% para ~9%, e os clones, de 11% para 0%.

| parâmetro | valor | onde está |
|---|---|---|
| estilo de mutação (padrão) | `Small`: 1 mutação, até 1.500 tentativas | `core/genome/cppn.hpp:117-118` |
| σ do peso / da frequência / da força | 0,5 / 0,25 Hz / 0,03 | `core/genome/cppn.hpp:120`, `:127`, `:128` |
| estilo clássico (só rodadas iniciais): perturbar pesos / nova ligação / novo nó / trocar ativação / liga-desliga / frequência | 0,8 / 0,12 / 0,05 / 0,06 / 0,02 / 0,2 por filho | `core/genome/cppn.hpp:119-126` |
| espécies-alvo | 8 | `core/evo/neat.hpp:152` |
| ajuste do limiar de compatibilidade | ×0,9 ou ×1,1 por geração | `core/evo/neat.cpp:475-476` |
| sobrevivência por espécie / cruzamento / torneio | 40% / 0,7 / k = 3 | `core/evo/neat.hpp:154-156` |
| mutação de corpo × ritmo (genoma separado) | 50% / 50% | `core/genome/cppn.hpp:133` |

**O que falar.** "O NEAT deixa a rede crescer só quando compensa. A especiação protege ideias novas, que costumam nascer piores. E medimos antes de mudar: a mutação original trocava 40% do corpo de uma vez, o filho quase não parecia com o pai."

[Fontes: PROJETO_TECNICO §6.2 e §14 (passos 1 e 2).]

### Slide 7 — O AG clássico e os operadores da disciplina

- Base: AG com NEAT, espécies, elitismo por espécie, torneio k = 3, cruzamento e mutação.
- Os quatro operadores da disciplina, ligáveis um a um e adaptados a um genoma que é uma rede, não um vetor de bits:

| operador | ideia original | como ficou | parâmetro e onde está |
|---|---|---|---|
| mutação variável | a mutação aumenta quando a evolução estagna | multiplicador ×1,5 a cada 4 gerações sem melhora, até 4; volta a 1 ao melhorar. No AFPO, vira o nº de mutações seguidas por filho (1 a 4) | `core/evo/neat.hpp:160-163` |
| predação randômica | o pior é trocado por um aleatório | AG: o 2º pior é reiniciado. AFPO: 1 imigrante aleatório por geração | `core/evo/neat.hpp:165`, `:177` |
| predação por síntese (Crocomo & Simões) | o pior recebe o consenso (valor mais comum de cada gene) | ligações presentes em mais da metade da população (pelo nº de inovação), peso = mediana; ativação mais comum; frequência = mediana | `core/evo/neat.hpp:164` |
| genocídio | sem progresso, só os melhores ficam | após 20 gerações sem melhora (50 nas campanhas), ficam os 5 melhores e o resto é sorteado | `core/evo/neat.hpp:166-168` |

- No artigo do professor, as duas predações juntas reduziram as gerações necessárias de 700 para 488.
- O vício que nenhum operador curou: **a forma do campeão congelava** (parou na geração 38 numa rodada; 1 forma só em 150 gerações noutra).

**O que falar.** "A síntese foi a adaptação mais interessante: o número de inovação do NEAT diz quais ligações são 'o mesmo gene' em indivíduos diferentes, e isso permite votar. Mas o AG travava numa forma só, e foi isso que nos levou ao AFPO."

[Fontes: README §6; DIARIO (artigo do professor: 700 → 488; `docs/DIARIO.md:343`, forma parada na g38 e 1 forma em 150 gerações); DIARIO 12/11 (`docs/DIARIO.md:528`, paciência 50).]

### Slide 8 — AFPO com proteção do estreante (o modo das campanhas)

- Por que travava: quando o corpo muda, o ritmo afinado para o corpo antigo desafina, e o filho anda pior no curto prazo; a seleção o mata antes de o ritmo se ajustar (Cheney et al., 2018).
- **AFPO** (Schmidt & Lipson, 2011): seleção por **frentes de Pareto** em 3 objetivos: **andar mais**, **ser mais jovem**, **gastar menos energia**.
- **Proteção do estreante:** filho com corpo novo tem a idade zerada, ou seja, compete na "categoria estreante".
- A cada geração: 25 pais → 1 filho cada (muda o corpo **ou** o ritmo) + 1 imigrante → ficam os 25 das melhores frentes.
- Efeito: o campeão passou a trocar de forma 5 a 12 vezes por rodada; apareceu osso (até 64% em campeões intermediários).

| parâmetro | padrão do código | usado nas campanhas | onde está |
|---|---|---|---|
| seleção | AG com espécies | AFPO (`--selection afpo`) | `core/evo/neat.hpp:171` |
| população (μ) | 120 | **25** | `core/evo/neat.hpp:136` |
| proteção do estreante | ligada | ligada | `core/evo/neat.hpp:174` |
| limiar da proteção (fração de células com ocupação mudada) | 0 (qualquer mudança) | **0,004** (≥ 5 das 1.000 células) | `core/evo/neat.hpp:184`; teste em `core/evo/neat.cpp:1069-1071` |
| imigrantes por geração | 1 | 1 | `core/evo/neat.hpp:177` |
| síntese | depois do Pareto | **como candidata do Pareto**, idade mediana | `core/evo/neat.hpp:186-187` |
| paciência do genocídio | 20 | **50** | `core/evo/neat.hpp:167` |
| duração da avaliação | 6 s | **20 s** | `core/evo/neat.hpp:145` |

**O que falar.** "Pareto quer dizer: ninguém é eliminado se não houver outro melhor em tudo ao mesmo tempo. Um estreante desajeitado só precisa ser o melhor entre os de idade zero para sobreviver algumas gerações, e o ritmo dele ganha tempo para se ajustar."

[Fontes: README §1 e §6; PROJETO_TECNICO §8.2b; DIARIO `docs/DIARIO.md:345-347` e `:528`; `runs/LG_lim_s17/config.txt` (pop 25, 1.500 gerações, `protectThreshold=0,004`, `synthMode=pareto`, `genocidePatience=50`).]

### Slide 9 — A nota, a anti-trapaça e o zoológico (MAP-Elites)

- **Nota (fitness):** distância horizontal do centro de massa entre 0,5 s e 20 s, em qualquer direção. Na pista espelhada (obstáculos dos dois lados), |dx|.
- Por que 20 s: em 6 s, o ranking quase não previa o de 40 s (Spearman 0,23), e quem anda em círculos parecia bom.
- Métricas de comportamento (retidão, tempo no ar, pés no chão) **organizam, mas nunca entram na nota**.
- **Anti-trapaça:** nota zero para número inválido, voxel invertido, velocidade de explosão ou centro de massa rápido demais.
- **MAP-Elites** (Mouret & Clune, 2015): guarda o melhor bicho de cada "tipo" num mapa 20 × 20. O primeiro zoológico encheu 395 das 400 casas, mas 80% eram roladores ou capotadores.

| item | valor | onde está |
|---|---|---|
| nota no plano | √(dx² + dz²) | `core/eval/evaluate.cpp:185` |
| nota na pista espelhada | \|dx\| | `core/eval/evaluate.cpp:190` |
| regra de velocidade | padrão: antiga (ponto > 25 m/s invalida); pistas com obstáculos: **V2** | `core/physics/params.hpp:84`, `:87` |
| V2: explosão / centro de massa em janelas de 0,5 s | 100 m/s / 5 m/s (máximo legítimo medido: 1,96) | `core/physics/params.hpp:93-95` |
| voxel invertido | volume < 15% do de repouso | `core/physics/params.hpp:96` |
| MAP-Elites: mapa / aleatórios iniciais / cruzamento | 20 × 20 / 500 / 0,1 | `core/evo/map_elites.hpp:43-47` |

**O que falar.** "Algoritmo evolutivo é mestre em achar defeito na física; os detectores existem para isso. E o zoológico foi o que nos mostrou, cedo, que nota alta não quer dizer andar: a maioria rolava."

[Fontes: PROJETO_TECNICO §4.3, §4.4, §8.1, §8.3; DIARIO `docs/DIARIO.md:47`, `:55`, `:61`.]

### Slide 10 — O controle: um metrônomo e um cérebro em cada voxel

- **Nível 1 (padrão, como nos Xenobots):** cada músculo faz sen(2πft + φᵢ); malha aberta, o bicho não sente nada.
- **Nível 2, o cérebro:** a mesma rede pequena copiada em todos os voxels (pesos compartilhados), como células com o mesmo manual.
- Sentidos: **locais** (tato, estiramento, velocidade, altura), **do corpo** (equilíbrio, rumo e uma **visão** da altura do chão em 61 pontos, ±1,5 m à frente e atrás) e **internos** (relógio, mensagens aos 6 vizinhos, memória).
- A saída é uma correção somada ao seno, 15 vezes por segundo. Correção zero = o bicho cego, bit a bit.
- **Lesões** para saber o que ele usa: tapar a visão (pista plana) ou desligar o cérebro. "Usa" = a nota cai 20% ou mais.

| parâmetro do cérebro (versão "média", usada nas campanhas) | valor | onde está |
|---|---|---|
| controle de nível 1 | sen(2πft + φᵢ) | `core/control/open_loop.hpp:7`, `:37` |
| amostras da visão / espaçamento | 61 / 0,05 m | `core/control/brain_spec.hpp:74-75` |
| frequência de decisão | a cada 4 quadros (15 Hz) | `core/control/brain_spec.hpp:88` |
| visão: convoluções / filtros / núcleo | 2 / 4 e 4 / 5 | `core/control/brain_spec.hpp:183-186` |
| números da visão por voxel / ocultos / canais de mensagem / memória | 8 / 16 / 1 / 2 | `core/control/brain_spec.hpp:187-190` |
| total de genes do cérebro | 1.213 | `core/control/brain_spec.hpp:180` |
| mutações para o cérebro (corpo fixo com cérebro) | 50% (ritmo 50%) | `apps/evolve/main.cpp:539` |

**O que falar.** "Não é uma central que comanda cada músculo: é uma rede pequena repetida em cada voxel, então o número de genes não cresce com o corpo. E desenhamos o cérebro para começar mudo, igual ao cego, para a comparação ser limpa."

[Fontes: PROJETO_TECNICO §7 e §14 ("Sentidos e cérebro"); `runs/CF_cerebro_s12/config.txt` (`brain.name=media`, `brain.genes=1213`); `docs/RELATORIO_SENTIDOS_2026-11-29.md` §1 (`--brain media`).]

---

## Bloco 3. Escala e resultados (~3,5 min)

### Slide 11 — Escala: o que planejamos e o que fizemos

- **Em um mês (4/11 a 3/12/2026), num notebook** (i5-7300HQ de 4 núcleos + GTX 1050):

| rodadas | gerações | simulações de 20 s | tempo de máquina | vida simulada |
|---|---|---|---|---|
| 132 | 59.493 | 2.158.275 | ~30 dias | ~499 dias (1,37 ano) |

- **Plano original (7 experimentos):** E1 CPPN × codificação direta; E2 operadores do professor; E3 MAP-Elites × AG; E4 coevolução × corpo fixo; E5 reflexos (cérebro) em terreno difícil; E6 especialização entre mundos; E7 2D × 3D.
- **Feito:** E2 (refeito no AFPO, com réplica), terreno com obstáculos, cérebro com sentidos (o espírito do E5), evolução incremental, corpos bons e corpos desenhados à mão.
- **Não feito:** E1, E3, E4, E6 e E7; mundos gelo e Lua sem campanha; Arena (sumô), zoológico navegável e laboratório no site.

**O que falar.** "Somando tudo, simulamos um ano e quatro meses de vida de bicho em um mês de notebook. Trocamos parte do plano por perguntas que os próprios resultados levantaram, e deixamos claro o que não foi feito."

[Fontes: `web/data/custo.json` (`total`); PROJETO_TECNICO §1 e §12; README §1 e §7.7.]

### Slide 12 — Até onde fomos: proteger estreantes mantém formas

- **E2** (4 braços × 6 sementes, planície, teste pré-registrado): com o limiar de proteção, **8,16 silhuetas distintas** entre os bons contra **3,04** sem ele (Mann-Whitney U = 2, **p = 0,0087**, δ de Cliff = +0,89).
- **Sem perda de distância:** medianas de 25,7 × 22,2 m (p = 0,48).
- **Réplica com 6 sementes novas** (até 1.500 gerações): 9,20 × 3,93, **p = 0,026**. O efeito se repetiu.
- **Mediana do melhor por semente: 27,6 m; recordista: 36,17 m** (estável em todas as repetições na CPU).
- Curiosidade: o recordista descende de um indivíduo criado pela **predação por síntese**, o operador do professor.
- Ressalvas: tirar síntese e genocídio **não mudou** a diversidade (p = 0,94); e é diversidade "fina": contando famílias que diferem em 50 células ou mais, os braços empatam (2,2 × 1,8, p = 0,26).

**O que falar.** "Este é o resultado mais forte: escrevemos a régua antes de ver os dados, deu significativo, e repetimos com sementes novas. A honestidade manda dizer que as formas ganhas são variações da mesma ideia, não bichos realmente diferentes."

**Imagem:** `docs/texto_grupo/img/bichos_1.png` (seis campeões da planície). Atenção: o rótulo "Vice: 35,8 m" dessa figura é a nota da GPU; a da CPU é 34,92 m.

[Fontes: README §7.1; `docs/RELATORIO_E2_2026-11-20.md` §1, §3; `docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md` §1; DIARIO `docs/DIARIO.md:890` (síntese); CONFERENCIA_FINAL N4 (34,92 m).]

### Slide 13 — O terreno especializa, mas não cria pernas

- Pistas com **degraus, cercas, buracos e lombadas**, calibradas com campeões da planície (uma cerca de 10 cm era vencida ~60% das vezes; uma de 30 cm, ~5%). Uma pista nova por geração; medida final em 20 pistas inéditas.
- Semente 12: treinados com obstáculos (TR) vencem **1,71** obstáculo por pista e andam **3,27 m**; treinados no plano (TR0), **0,09** e **1,36 m**.
- No plano, inverte: **3,51 m** (TR) × **16,77 m** (TR0). Especialização nos dois sentidos.
- Pernas? **Não:** a ramificação do corpo foi **menor** no TR (0,324 × 0,476). A marca do terreno foi o material: a população do TR virou **osso** (mediana de 86%).
- Descritivo: 3 sementes, sem afirmar efeito.

**O que falar.** "Esperávamos pernas. A evolução respondeu com tijolos de osso que se arrastam por cima dos obstáculos. E o campeão de 36 m da planície quase não sai do lugar na pista."

**Imagem:** `docs/apresentacao/img/corrida.jpg` (campeões da planície na pista com obstáculos; o de 36 m faz 0,91 m) ou `docs/figuras/trackcal2_cerca.png` (calibração da cerca).

[Fontes: README §7.3; `docs/RELATORIO_TERRENO_2026-11-26.md` §0; CONFERENCIA_FINAL §3 (calibração 60% e 5%).]

### Slide 14 — Um cérebro com sentidos: anda melhor, mas não olha

| teste (corpo travado; 20 pistas inéditas, CPU) | resultado | peso |
|---|---|---|
| cérebro × cego, 3 corpos fracos, 400 gerações | **+29%, +62%, +15%**; tapar a visão: −7,6%, +14,7%, −6,5%; desligar o cérebro: −40%, −55%, −30% | régua não aprovada (validade 80% num corpo; +15% < 20% noutro) |
| **hipótese do professor:** liberar um sentido por vez (3 sementes, 300 gerações por etapa) | sentidos locais: −6,8%, +15,8%, +16,5%; visão: −0,3%, +15,2%, +16,1%; um por vez × tudo junto: +12,4%, −9,0%, +1,8% | nenhuma pergunta passa na régua |
| cérebro × cego em 2 corpos bons (opção B) | +2,6% (7,34 → 7,53 m) e +6,2% (9,26 → 9,84 m); visão: −2,5% e −7,9% | descritivo; intervalos cruzam zero |

- O cérebro aprendeu uma **marcha melhor** (e, num corpo, a ficar de pé), não a reagir ao obstáculo: em nenhum dos 8 corpos medidos tapar a visão derrubou a nota em 20%.
- Por que a hipótese do professor não pôde ser julgada direito: numa das sementes o corpo travado era um bloco de osso com 1 ou 2 músculos; onde havia andador, dar um cérebro ao corpo travado ajudou (+21% e +64%).

**O que falar.** "O cérebro trabalha: desligá-lo derruba a nota pela metade. Mas tapar os olhos quase não muda nada. A régua da evolução incremental foi escrita antes, e nenhuma pergunta passou; com três sementes, isso quer dizer 'não detectamos', não 'não existe'."

**Imagem:** `docs/figuras/sentidos_visualizador.png` (visualizador com cérebro e chave "lesão da visão").

[Fontes: README §7.4, §7.5, §7.6; `docs/RELATORIO_SENTIDOS_2026-11-29.md` §0 e §2; `docs/RELATORIO_INCREMENTAL_2026-12-03.md` §0 e §2.2; `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md` §0.]

### Slide 15 — O corpo manda: a lição dos bichos desenhados à mão

- **Natureza:** três corpos desenhados por nós; só o ritmo (ou ritmo + cérebro) evolui.

| corpo | voxels (músculo) | cego | com cérebro |
|---|---|---|---|
| lagarta | 120 (80) | **7,13 m**, 100% válidas | −25% |
| quadrúpede (pernas de 30 cm) | 168 (32) | 2,07 m | +15,5% |
| hexápode | 98 (12) | 1,58 m | +18,5% |

- A lagarta, sem perna nenhuma, andou mais que o triplo do quadrúpede: com músculo de no máximo ±20%, perna curta dá passo curto.
- Os corpos bons, **cegos**, chegam ao patamar que o cérebro só alcançou nos corpos fracos.
- O gargalo é a busca de corpos: com população de 25, converge cedo para poucos modelos e ainda gasta vagas com "zumbis" (16 a 17 das 25 vagas na campanha incremental).
- Outros negativos que também contam: a queda radial tirou os corpos das paredes, mas derrubou a distância de 24,6 para 12,5 m (p = 0,0043), e foi descartada.

**O que falar.** "Se tivéssemos de resumir tudo numa frase: nos nossos bichos, o corpo pesa mais que o controle. E, no nosso mundo, uma perna curta ainda não compensa, o que explica em parte por que a evolução nunca inventou pernas."

[Fontes: README §7.2 e §7.6; `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md` §0 e §3; DIARIO `docs/DIARIO.md:972` (corpos); `docs/RELATORIO_INCREMENTAL_2026-12-03.md:24` (zumbis).]

---

## Bloco 4. Demonstração e fechamento (~2 min)

### Slide 16 — Ao vivo: https://genese-8eb.pages.dev

- **Duelo ("Escolha seu competidor"),** ~1 min: alguém da plateia escolhe pela cara, sem números.
  - **Nigiri** (a lagarta) × **Banquinho** (o quadrúpede) na pista com obstáculos.
  - **Degrau Sabido** (com cérebro) × **Degrau Teimoso** (o mesmo corpo, sem cérebro).
- **Corrida,** ~30 s: campeões da planície na pista com obstáculos (especialização em tempo real).
- Se sobrar tempo, **Cérebro**: "Tapar os olhos" (quase nada muda) e "Desligar o cérebro" (piora).

**O que falar.** "Tudo o que vocês estão vendo é a simulação rodando agora, no navegador, com o mesmo código do treino."

**Imagem (plano B se a rede falhar):** `docs/apresentacao/img/duelo.jpg`; vídeos em `docs/videos/` (`abertura.mp4`, `duelo.mp4`, `cerebro.mp4`).

**Antes de entrar:** o site precisa de internet (Three.js vem de CDN) e de WebGL; a simulação é determinística, então ensaie os duelos e saiba quem ganha.

[Fontes: `web/data/cartas.json` (Nigiri = `NAT_cego_lagarta`, Banquinho = `NAT_cerebro_quad`, Degrau Sabido/Teimoso = `CFB_cerebro/cego_E210`); `web/cerebro/index.html` (botões).]

### Slide 17 — Conclusão e próximos passos

**Três conclusões**

1. **Infraestrutura de ponta a ponta:** física simétrica e estável, determinismo bit a bit entre computador e navegador, GPU para buscar e CPU para confirmar.
2. **Proteger o estreante fez o corpo voltar a evoluir** e manteve mais formas entre os bons, num teste pré-registrado e replicado (p = 0,0087 e 0,026), sem custar distância.
3. **O corpo manda mais que o controle:** o terreno especializa sem criar pernas, e o cérebro melhora a marcha sem usar a visão. Os resultados negativos são respostas.

**Próximos passos**

- Corrigir os corpos inviáveis que nunca são dominados no Pareto (os "zumbis").
- População maior e 1.500 gerações ou mais nas campanhas com cérebro.
- Dar às pernas uma chance justa (músculo mais forte) e igualar as mutações de ritmo entre cego e cérebro.
- Testar membros explícitos, à moda de Karl Sims.

**O que falar.** "Construímos um mundo inteiro para perguntar o que a evolução inventa. Ela inventou corredores rápidos, mostrou que o corpo vale mais que o cérebro e nos deixou uma pergunta boa: o que falta para aparecerem pernas."

[Fontes: README §7 e §8; `docs/RELATORIO_TERRENO_2026-11-26.md` §4 (A1); `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md` §0 e §3; PROJETO_TECNICO §15.]

---

## Apêndice A. Perguntas prováveis

**Por que não usar Python ou um simulador pronto?** Nenhum simulador de robôs moles roda no navegador com a velocidade necessária, e Python obrigaria a reescrever a física em JavaScript para o site. Com um núcleo único em C++, treino e site fazem a mesma conta.

**Os operadores da disciplina ajudaram?** No teste pré-registrado com 6 sementes, tirar síntese e genocídio não mudou a diversidade (p = 0,94): "não detectamos efeito", não "não tem efeito". A mutação variável e o imigrante estavam ligados em todos os braços. E o recordista descende de um indivíduo criado por síntese.

**Como a síntese funciona numa rede de tamanho variável?** O número de inovação do NEAT diz quais ligações são o mesmo gene em indivíduos diferentes; entram as presentes em mais da metade da população, com peso igual à mediana.

**Por que Jacobi, se Gauss-Seidel converge mais rápido?** Gauss-Seidel com ordem fixa cria uma direção preferida (a lagarta simétrica escorregava 86 cm); com Jacobi, um bloco simétrico fica em 0,000 m, e o método paraleliza na GPU.

**Por que a GPU não dá o mesmo número que a CPU?** A GTX 1050 só é rápida em `float` e o sistema é caótico: um campeão passou de 1,75 m para 10,72 m com uma mudança de 10⁻¹³ na frequência. A GPU busca; a CPU em `double` confirma tudo o que vai para relatório e para o site.

**Por que só 3 a 6 sementes?** Cada rodada custa horas de GPU. Com 6 usamos Mann-Whitney exato e o efeito principal se repetiu; com 3 nenhum teste chega a p < 0,05, então usamos uma régua descritiva escrita antes.

**Por que os bichos não têm pernas?** A busca de corpos converge cedo para poucos modelos, a forma mais simples que a CPPN desenha é uma cunha que funciona como catraca, e, com músculo de ±20%, uma perna curta anda menos que uma lagarta.

**O cérebro vê os obstáculos?** Não. Tapar a visão nunca derrubou a nota em 20% ou mais nos 8 corpos medidos; desligar o cérebro inteiro derruba de 30% a 55% no corpo fixo.

[Fontes: README §6, §7, §8; DIARIO `docs/DIARIO.md:31`, `:38`; CONFERENCIA_FINAL §3 (1,75 → 10,72 m); `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md` §0.]

## Apêndice B. Onde está cada coisa no código

| assunto | arquivo |
|---|---|
| materiais, mundos, solver e anti-trapaça (parâmetros) | `core/physics/params.hpp` |
| física: molas, volume, Euler implícito + Jacobi, contato | `core/physics/soft_body.cpp` |
| pistas com obstáculos | `core/physics/terrain.cpp` |
| matemática determinística e gerador PCG32 | `core/math/detmath.hpp`, `core/math/rng.hpp` |
| grade de voxels, maior componente, corpos desenhados à mão | `core/body/voxel_grid.cpp`, `core/body/natureza.hpp` |
| CPPN, mutações NEAT, cruzamento, expressão do corpo | `core/genome/cppn.hpp`, `core/genome/cppn.cpp` |
| controle nível 1 (seno com fase) | `core/control/open_loop.hpp` |
| cérebro e sentidos (nível 2) | `core/control/brain_spec.hpp`, `brain.cpp`, `senses.cpp` |
| nota e detectores de trapaça | `core/eval/evaluate.cpp` |
| AG com espécies, AFPO e operadores do professor | `core/evo/neat.hpp`, `core/evo/neat.cpp` |
| MAP-Elites | `core/evo/map_elites.hpp`, `core/evo/map_elites.cpp` |
| programa de evolução (linha de comando) | `apps/evolve/main.cpp` |
| física e cérebro na GPU (CUDA) | `gpu/physics_gpu.cuh`, `gpu/gpu_eval.cu` |
| bicho ao vivo no navegador (WebAssembly) | `wasm/live.cpp` |
| site | `web/` (abertura, `corrida/`, `duelo/`, `cerebro/`, `ciencia/`) |
| testes (núcleo, determinismo nativo × WASM) | `tests/test_core.cpp`, `tests/determinism_wasm.sh` |
