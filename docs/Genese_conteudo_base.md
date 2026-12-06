# Gênese: conteúdo-base para a apresentação

SSC0713 – Sistemas Evolutivos Aplicados à Robótica · ICMC-USP · Prof. Eduardo do Valle Simões
Site: https://genese-8eb.pages.dev · Repositório: https://github.com/FelipeFMaia/genese

Material de consulta: fatos, parâmetros, onde estão no código e resultados com fonte, organizados em 4 temas. Não é roteiro. Quando o valor padrão do código difere do usado nas rodadas finais, os dois aparecem. Referências `arquivo:linha` conferidas no commit atual. Fontes entre colchetes.

---

## 1. Introdução: ideia, mundo físico, voxel e materiais

### 1.1 O projeto em fatos
- Coevolução de **corpo + controle** de robôs moles de voxels em 3D, no estilo Xenobots.
- Tudo escrito do zero, sem biblioteca de física nem de evolução: núcleo C++17 (nativo para treino; WebAssembly para o site), física em CUDA para GPU, site em Three.js.
- Recordista: **149 voxels, 36,17 m em 20 s** (~1,8 m/s), nasceu na geração 1.408 da semente 17. [CONFERENCIA_FINAL §3; `web/data/trilha_LG_lim_s17.json`]
- O site re-simula cada bicho no navegador com o mesmo código do treino (não é vídeo).

### 1.2 De onde veio a ideia (referências)
| trabalho | o que trouxe para o projeto |
|---|---|
| K. Sims, *Evolving Virtual Creatures*, SIGGRAPH 1994 | evoluir corpo e cérebro juntos |
| Cheney, MacCurdy, Clune, Lipson, *Unshackling Evolution*, GECCO 2013 | robôs moles de voxels, vários materiais, CPPN-NEAT, grade 10³, custo de tamanho |
| Kriegman, Blackiston, Levin, Bongard, *Xenobots*, PNAS 2020 | corpos evoluídos em simulação e montados com células reais; controle por fase |
| Cheney et al. 2018 (proteção do estreante, genoma corpo/ritmo separados) | AFPO com proteção, mutação de corpo **ou** ritmo |
| evosoro (código do laboratório de Bongard/Kriegman/Cheney) | mutação pequena repetida até mudar, piso de tamanho, AFPO com idade e energia [`docs/ESTUDO_EVOSORO.md`] |
| Crocomo & Simões (material da disciplina) | predação por síntese |
| Mouret & Clune 2015 | MAP-Elites |

### 1.3 O voxel e os materiais
- Voxel = cubo de **10 cm, 1 kg**. Corpo numa grade **10 × 10 × 10** (escala de referência da literatura; 6³ só gerou prismas e blobs). [PROJETO_TECNICO §2 D4]
- Materiais: vazio, **tecido mole**, **osso (rígido)**, **músculo**. Só o músculo se mexe sozinho.
- Músculo: escala s(t) = 1 + A·sen(2πft + φ), multiplicando o repouso das molas e o volume; cada voxel tem a sua fase φ.
- Pós-processamento: fica só o maior pedaço conectado (vizinhança de face); corpo sem músculo ou abaixo do piso de tamanho → nota 0.

| parâmetro | valor | onde está |
|---|---|---|
| aresta do voxel | 0,1 m | `core/physics/params.hpp:28` |
| densidade → massa | 1000 kg/m³ → 1 kg | `core/physics/params.hpp:29` |
| rigidez das molas: mole / músculo / osso | 4.000 / 8.000 / 150.000 N/m | `core/physics/params.hpp:32-34` |
| rigidez de volume (gelatina, Poisson ≈ 0,48) | 3·10⁸ N/m⁵ | `core/physics/params.hpp:44` |
| amplitude do músculo A | 0,20 (±20%); gene opcional 0,05–0,20 | `core/physics/params.hpp:50`; `core/genome/cppn.hpp:42` |
| frequência do músculo f (gene) | 0,5 a 4 Hz (inicial 2 Hz) | `core/genome/cppn.cpp:31`; `core/physics/params.hpp:52` |
| custo de manutenção músculo / mole / osso | 1 / 0,35 / 0,2 por voxel (padrão 0 = desligado; campanhas: `--material-cost 1,0.35,0.2`) | `core/evo/neat.hpp:321` |
| piso de tamanho | 25% da grade (padrão); 10% nas campanhas | `core/genome/cppn.hpp:258`; `--min-fill 0.10` |

- Por que custo por material: sem custo, o AG converge para um **cubo maciço de 999 voxels de músculo**. Proporção 1 / 0,35 / 0,2 inspirada no metabolismo de tecidos (Elia 1992). Nas campanhas AFPO o custo é um **objetivo** separado ("energia"), não desconto na nota. [PROJETO_TECNICO §8.2, §8.2b; DIARIO 06/11]
- Osso efetivo: com a física atual o osso fica **19×** mais duro que o mole (o valor exato seria 43×; com a física anterior era 5×). [PROJETO_TECNICO §4.1]

### 1.4 O mundo físico
- Pontos = cantos dos voxels (compartilhados); massa = 1/8 de cada voxel vizinho.
- **28 molas por voxel** (12 arestas, 12 diagonais de face, 4 internas); molas compartilhadas viram uma só (k somado).
- **Volume**: energia ½·k_vol·(V − V₀s³)², V por integração de 1 ponto (opção exata Gauss 2×2×2, resultado praticamente igual).
- **Solver**: Euler implícito resolvido por **iterações de Jacobi** (todos os pontos corrigidos ao mesmo tempo), diagonal pelo limite de Gershgorin; molas e volume num bloco único; contato com o chão e atrito de Coulomb.

| parâmetro do simulador | valor | onde está |
|---|---|---|
| quadro | 1/60 s | `core/physics/params.hpp:55` |
| sub-passos por quadro | 40 (2.400 passos/s) | `core/physics/params.hpp:59` |
| iterações de Jacobi por sub-passo | 2 | `core/physics/params.hpp:69` |
| relaxação ω | 1,0 | `core/physics/params.hpp:65` |
| amortecimento | 0,8 s⁻¹ | `core/physics/params.hpp:60` |
| gravidade | 9,81 m/s² | `core/physics/params.hpp:103` |
| atrito estático / dinâmico | 1,0 / 0,8 | `core/physics/params.hpp:104-105` |
| assentamento / rampa dos músculos | 0,5 s / 0,25 s | `core/physics/params.hpp:72-73` |

Decisões de física medidas [PROJETO_TECNICO §4.1]:

| problema | evidência | correção |
|---|---|---|
| Gauss-Seidel com ordem fixa cria direção preferida | lagarta simétrica escorregou 0,86 m de lado | Jacobi (independe de ordem) |
| volume por 6 tetraedros é assimétrico | 7 cm de deriva | volume trilinear / 1 ponto |
| Jacobi com média por contagem amolece demais | ponte mole cedeu 20 cm (GS: 4 cm) | diagonal do passo implícito |
| diagonal ingênua do volume diverge | explosão até 1e100 | limite de Gershgorin |
| molas e volume em dois blocos | picos de 30 m/s | bloco único |

- Resultado: bloco simétrico anda **0,000 m** (sem deriva artificial).

### 1.5 Determinismo, navegador e GPU
- **Bit a bit igual** entre nativo e WebAssembly: sem `-ffast-math`, `-ffp-contract=off` (sem FMA), seno/exp/log próprios (`core/math/detmath.hpp`), gerador PCG32 próprio (`core/math/rng.hpp`), ordem de soma fixa. Teste: `tests/determinism_wasm.sh`. [PROJETO_TECNICO §4.2]
- **GPU (GTX 1050, CUDA, float)**: ~0,8 s por avaliação de 20 s contra ~24 s num núcleo da CPU (~7× os 4 núcleos). [PROJETO_TECNICO §9, §14]
- float ≠ double e o sistema é caótico (um campeão foi de 1,75 m para 10,72 m com mudança de 10⁻¹³ na frequência) → a GPU **busca**, a CPU em double **confirma** todo número reportado (`experiments/confirmar_cpu.py`, `genese-reeval`). Margem de velocidade na GPU (regra antiga): 85% do limite da CPU, `gpu/gpu_eval.cu:61`. [CONFERENCIA_FINAL §3]
- Máquina: i5-7300HQ (4 núcleos) + GTX 1050 4 GB.

---

## 2. Algoritmos utilizados, parâmetros e origem

### 2.1 Genoma: CPPN (Stanley 2007)
- Em vez de 1 gene por voxel (ruído, escala mal), uma rede que recebe a posição de cada célula e devolve: existe voxel? qual material? qual fase?
- Gera simetria e repetição, independe da resolução.
- Genoma separado em **corpo** e **ritmo** (duas partes isoladas = duas CPPNs, Cheney 2018); `Genome::separated`, PROJETO_TECNICO §6.5.

| item | valor | onde está |
|---|---|---|
| entradas | x, y, z, distância ao centro, bias | `core/genome/cppn.hpp:52` |
| saídas | presença; mole/rígido/músculo (argmax); fase | `core/genome/cppn.hpp:53` |
| ativações | identidade, seno, gaussiana, sigmoide, tanh, abs, quadrado (centradas em [−1,1]) | `core/genome/cppn.hpp:45` |
| limite dos pesos | ±6 | `core/genome/cppn.cpp:30` |
| genes globais | frequência f; amplitude A opcional | `core/genome/cppn.hpp:42` |

### 2.2 NEAT (Stanley & Miikkulainen 2002)
- Mutações: peso, nova ligação, novo nó (divide ligação), trocar ativação, liga/desliga, genes globais.
- **Número de inovação** por ligação → alinha redes diferentes no cruzamento; disjuntos/excedentes vêm do pai mais apto.
- **Especiação**: δ = c₁E/N + c₂D/N + c₃W̄, limiar adaptativo; fitness compartilhado na espécie.
- Mutação **small** (vinda do evosoro): 1 mutação por filho, repetida até o filho ser viável **e** diferente do pai. Medido: mudança típica do corpo caiu de ~40% para ~9%; clones de 11% para 0%. [PROJETO_TECNICO §6.2, §14 passos 1–2]

| parâmetro | valor | onde está |
|---|---|---|
| estilo padrão | `Small`: 1 mutação, até 1.500 tentativas | `core/genome/cppn.hpp:117-118` |
| σ peso / frequência / amplitude | 0,5 / 0,25 Hz / 0,03 | `core/genome/cppn.hpp:120`, `:127`, `:128` |
| estilo clássico (rodadas iniciais A e B): pesos / ligação / nó / ativação / liga-desliga / globais | 0,8 / 0,12 / 0,05 / 0,06 / 0,02 / 0,2 por filho | `core/genome/cppn.hpp:119-126` |
| espécies-alvo | 8 | `core/evo/neat.hpp:152` |
| ajuste do limiar de compatibilidade | ×0,9 ou ×1,1 por geração | `core/evo/neat.cpp:475-476` |
| sobrevivência por espécie / prob. cruzamento / torneio | 40% / 0,7 / k = 3 | `core/evo/neat.hpp:154-156` |
| corpo × ritmo (genoma separado) | 50% / 50% | `core/genome/cppn.hpp:133` |

### 2.3 AG clássico e os operadores da disciplina
Base: NEAT com espécies, elitismo por espécie, torneio k = 3. Os 4 operadores são ligáveis um a um (`--no-varmut`, `--no-synth`, `--no-randpred`, `--no-genocide`); código em `core/evo/neat.cpp`. [README §6]

| operador | ideia original | adaptação ao NEAT | parâmetro / onde |
|---|---|---|---|
| mutação variável | aumenta a mutação quando estagna | ×1,5 a cada 4 gerações sem melhora, teto 4, volta a 1 ao melhorar; no AFPO = nº de mutações seguidas por filho (1–4) | `core/evo/neat.hpp:160-163` |
| predação randômica | o pior vira um aleatório | AG: 2º pior reiniciado; AFPO: 1 imigrante aleatório por geração | `core/evo/neat.hpp:165`, `:177` |
| predação por síntese (Crocomo & Simões) | o pior recebe o consenso (valor mais comum de cada gene) | ligações presentes em > 50% da população (por nº de inovação), peso = mediana; ativação mais comum; frequência = mediana | `core/evo/neat.hpp:164` |
| genocídio | sem progresso, mantém os melhores e reinicia o resto | após 20 gerações sem melhora (50 nas campanhas), mantém 5 e sorteia o resto | `core/evo/neat.hpp:166-168` |

- No artigo da disciplina, as duas predações juntas reduziram as gerações necessárias de 700 para 488. [PROJETO_TECNICO §8.2]
- Problema observado no AG: a **forma do campeão congelava** (parou na geração 38 numa rodada; 1 forma em 150 gerações noutra). [DIARIO]

### 2.4 AFPO com proteção do estreante (modo das campanhas)
- Causa do congelamento: ao mudar o corpo, o ritmo desafina e o filho anda pior no curto prazo; a seleção o elimina antes do ajuste (Cheney 2018).
- **AFPO** (Schmidt & Lipson 2011): seleção por frentes de Pareto em 3 objetivos: **distância ↑, idade ↓, energia de manutenção ↓**.
- **Proteção do estreante**: filho com corpo novo tem idade zerada.
- Cada geração: μ pais → 1 filho por pai (muda corpo **ou** ritmo) + 1 imigrante → ficam μ pelas frentes.
- Os operadores da disciplina continuam: imigrante = predação randômica; síntese entra como candidata; genocídio; mutação variável = mutações seguidas.

| parâmetro | padrão do código | campanhas | onde está |
|---|---|---|---|
| seleção | AG com espécies | AFPO (`--selection afpo`) | `core/evo/neat.hpp:171` |
| população μ | 120 | **25** | `core/evo/neat.hpp:136` |
| proteção | ligada | ligada | `core/evo/neat.hpp:174` |
| limiar da proteção (fração de células mudadas) | 0 | **0,004** (≥ 5 de 1.000) | `core/evo/neat.hpp:184`; `core/evo/neat.cpp:1069-1071` |
| imigrantes por geração | 1 | 1 | `core/evo/neat.hpp:177` |
| síntese | depois do Pareto | candidata no Pareto | `core/evo/neat.hpp:186-187` |
| paciência do genocídio | 20 | **50** | `core/evo/neat.hpp:167` |
| duração da avaliação | 6 s | **20 s** | `core/evo/neat.hpp:145` |

Configuração do recordista: `runs/LG_lim_s17/config.txt` (pop 25, 1.500 gerações, protectThreshold 0,004, synthMode pareto, genocidePatience 50, custos 1/0,35/0,2, minFill 0,10).

### 2.5 MAP-Elites (Mouret & Clune 2015)
- Arquivo 20 × 20: guarda o melhor bicho de cada "tipo" (eixos: ocupação × fração de músculo, ou força do músculo × pés no chão).
- Laço: escolhe elite → muta (cruzamento p = 0,1) → avalia → insere se a casa está vazia ou se é melhor. 500 aleatórios iniciais. `core/evo/map_elites.hpp:43-47`.
- Resultado do primeiro zoológico: 395 de 400 casas preenchidas, mas ~80% eram roladores ou capotadores. A comparação E3 (MAP-Elites × AG) não foi feita. [DIARIO]

### 2.6 Nota (fitness) e anti-trapaça
- Nota = distância horizontal do centro de massa entre 0,5 s e 20 s, em qualquer direção: √(dx² + dz²), `core/eval/evaluate.cpp:185`. Na pista espelhada: |dx|, `core/eval/evaluate.cpp:190`.
- 20 s porque em 6 s o ranking quase não previa o de 40 s (Spearman 0,23) e quem anda em círculo parecia bom. [PROJETO_TECNICO §8.1]
- Métricas de comportamento (retidão, tempo no ar, rotação, capotado, pés no chão, custo de transporte, simetria) organizam e entram em eixos do MAP-Elites, **nunca na nota**.
- Anti-trapaça (nota 0): NaN/Inf; voxel com volume < 15% do repouso (`params.hpp:96`); velocidade.
  - Regra antiga: ponto > 25 m/s invalida.
  - Regra V2 (pistas com obstáculos): explosão > 100 m/s ou centro de massa > 5 m/s em janelas de 0,5 s (máximo legítimo medido 1,96 m/s). `core/physics/params.hpp:84-95`. Motivo: 25 m/s era falso positivo (corpos vibram a 15–19 m/s; batidas em obstáculo dão picos de 2–3 ms).

### 2.7 Controle
- **Nível 1** (padrão, como nos Xenobots): cada músculo faz sen(2πft + φᵢ), malha aberta. `core/control/open_loop.hpp:7`, `:37`.
- **Nível 2 – cérebro por voxel**: a mesma rede copiada em todos os voxels (pesos compartilhados); o número de genes não cresce com o corpo.
  - Sentidos locais: tato, estiramento, velocidade, altura. Do corpo: equilíbrio, rumo, **visão 1D** (altura do chão em 61 pontos, ±1,5 m) por convolução. Internos: relógio, mensagens aos 6 vizinhos, memória.
  - Saída: correção somada ao seno (atuação residual), 15 vezes por segundo. Correção zero = bicho cego, bit a bit.
  - Lesões para medir uso: tapar a visão (pista plana) ou desligar o cérebro; critério "usa" = queda ≥ 20%.

| cérebro "média" (campanhas) | valor | onde está |
|---|---|---|
| amostras da visão / espaçamento | 61 / 0,05 m | `core/control/brain_spec.hpp:74-75` |
| frequência de decisão | a cada 4 quadros (15 Hz) | `core/control/brain_spec.hpp:88` |
| convoluções / filtros / núcleo | 2 / 4 e 4 / 5 | `core/control/brain_spec.hpp:183-186` |
| visão por voxel / ocultos / canais de mensagem / memória | 8 / 16 / 1 / 2 | `core/control/brain_spec.hpp:187-190` |
| total de genes | 1.213 | `core/control/brain_spec.hpp:180` |
| fração de mutações no cérebro (corpo fixo + cérebro) | 50% (ritmo 50%) | `apps/evolve/main.cpp:539` |

### 2.8 Terreno, evolução incremental e corpos fixos
- **Pista com obstáculos**: degraus 7,8–27,9 cm, cercas 7,0–27,7 cm, buracos 28,8–59,3 cm, lombadas 5,2–24 cm, calibrados com campeões da planície (`calibratedTrackSpec()`). Uma pista nova por geração, comum a todos; pais reavaliados; medida final em 20 pistas inéditas. **Pista espelhada** (obstáculos dos dois lados, nota |dx|) para não premiar o sentido da marcha. [PROJETO_TECNICO §14]
- **Evolução incremental** (hipótese do professor: evolui-se por partes): etapas que começam da população final da anterior (`--init-pop`), corpo travado (`--freeze-body`), depois cérebro sem sentidos, com sentidos locais, com visão; 300 gerações por etapa; checkpoint exato (`--resume`). [RELATORIO_CODER_INCREMENTAL]
- **Corpo fixo / Natureza**: corpo travado (`--fixed-body` de um genoma, ou `--fixed-grid quadrupede10|lagarta10|hexapode10`, `core/body/natureza.hpp`); só ritmo (ou ritmo + cérebro) evolui.

### 2.9 Régua estatística
- Sementes independentes por braço (3 a 6); teste de Mann-Whitney U exato; δ de Cliff; Hodges-Lehmann com IC 95% por bootstrap; correção de Holm quando várias perguntas.
- Régua escrita **antes** dos dados (pré-registro, nas auditorias) → separa confirmatório de exploratório.
- Com n = 3 nenhum teste chega a p < 0,05 → usa-se régua descritiva (ex.: efeito ≥ 20% em todas as sementes). "Não passou" = não detectado, não "não existe".

---

## 3. Escala, objetivos e resultados

### 3.1 Quanto foi rodado (4/11 a 3/12/2026) [`web/data/custo.json`]
| rodadas | gerações | simulações de 20 s | tempo de máquina | vida simulada |
|---|---|---|---|---|
| 132 | 59.493 | 2.158.275 | ~30 dias | ~499 dias |

- Rodada mais longa: linhagem do recordista, 1.500 gerações (`runs/LG_lim_s17`).
- Campanhas típicas: 250–500 gerações (E2), até 1.500 (réplica), 400 (cérebro), 300 por etapa (incremental).

### 3.2 Objetivos iniciais (PROJETO_TECNICO §1, §12)
- Coevoluir morfologia + controle com CPPN-NEAT; dois modos de busca (AG com operadores da disciplina e MAP-Elites); vários mundos; site interativo com o mesmo núcleo em WASM; rigor (várias sementes, estatística).
- Experimentos planejados: E1 CPPN × codificação direta; E2 operadores do professor; E3 MAP-Elites × AG; E4 coevolução × corpo fixo; E5 reflexos (nível 2) em terreno difícil; E6 especialização entre mundos (matriz 7×7); E7 2D × 3D.

### 3.3 Feito × não feito [README §7.7]
- **Feito**: física própria simétrica e determinística (CPU, WASM, GPU); CPPN-NEAT; AG com os 4 operadores; AFPO com proteção; MAP-Elites (implementado e rodado); E2 refeito no AFPO com réplica; terreno com obstáculos; cérebro com sentidos (espírito do E5); evolução incremental; corpos bons e corpos desenhados à mão; site (Abertura, Corrida, Duelo, Cérebro, Ciência, Replays, Galeria).
- **Não feito**: E1, E3, E4 (na forma planejada), E6, E7; mundos gelo/Lua/oceano/escadaria sem campanha; Arena (sumô, exige colisão entre corpos); zoológico navegável e laboratório no site; dedup por hash do corpo.

### 3.4 Resultados (com o peso da evidência)
**Operadores e proteção do estreante – E2 (pré-registrado, 6 sementes, planície)** [README §7.1; RELATORIO_E2 §1, §3]
- Silhuetas distintas entre os bons: **8,16 com limiar de proteção × 3,04 sem** (U = 2, **p = 0,0087**, δ = +0,89).
- Sem perda de distância: medianas 25,7 × 22,2 m (p = 0,48).
- Tirar síntese e genocídio não mudou a diversidade (p = 0,94).
- Diversidade "fina": contando famílias que diferem em ≥ 50 células, empate (2,2 × 1,8, p = 0,26).
- Corpo voltou a evoluir com AFPO: campeão troca de forma 5 a 12 vezes por rodada; aparece osso (até 64%).

**Réplica (6 sementes novas, até 1.500 gerações)** [RELATORIO_CAMPANHA_LONGA §1]
- 9,20 × 3,93 silhuetas, **p = 0,026** (efeito repetido).
- Mediana do melhor por semente: **27,6 m**; recordista **36,17 m** (estável na CPU). Vice: 34,92 m na CPU (a figura antiga diz 35,8 m, que é a nota da GPU). [CONFERENCIA_FINAL N4]
- O recordista descende de um indivíduo criado pela **predação por síntese**. [DIARIO]

**Resultados negativos que contam** [README §7.2]
- Queda radial (contra corpos colados nas paredes da grade): tirou os corpos das paredes, mas a distância caiu de 24,6 para 12,5 m (p = 0,0043); descartada.
- Simetria não surgiu pela seleção: campeões 0,68 × CPPNs aleatórias 0,69. [PROJETO_TECNICO §15]
- Rodadas iniciais em 6³: só prismas e blobs → adotada grade 10³.

**Terreno (TR com obstáculos × TR0 plano; 3 sementes, descritivo)** [README §7.3; RELATORIO_TERRENO §0]
- Semente 12, na pista: TR vence 1,71 obstáculo por pista e anda 3,27 m; TR0: 0,09 e 1,36 m.
- No plano inverte: TR 3,51 m × TR0 16,77 m → especialização nos dois sentidos.
- Pernas não: ramificação **menor** no TR (0,324 × 0,476); a população do TR virou **osso** (mediana 86%).
- Campeão de 36 m da planície faz 0,91 m na pista com obstáculos.

**Cérebro com sentidos (corpo fixo, cego × cérebro; 20 pistas inéditas, CPU)** [README §7.4; RELATORIO_SENTIDOS §0, §2]
- 3 corpos fracos, 400 gerações: cérebro **+29%, +62%, +15%**.
- Tapar a visão: −7,6%, +14,7%, −6,5% → **visão não usada**. Desligar o cérebro: −40%, −55%, −30% → o cérebro trabalha (marcha melhor; num corpo, ficar de pé).
- Régua não aprovada (validade 80% num corpo; +15% < 20% noutro).

**Evolução incremental (hipótese do professor; 3 sementes, 300 gerações por etapa)** [README §7.5; RELATORIO_INCREMENTAL §0, §2.2]
- Sentidos locais (I3 × C3): −6,8%, +15,8%, +16,5%. Visão (I4 × C4): −0,3%, +15,2%, +16,1%. Um por vez × tudo junto: +12,4%, −9,0%, +1,8%.
- **Nenhuma pergunta passa na régua.**
- Numa semente o corpo travado era um bloco de osso com 1–2 músculos; onde havia andador, dar cérebro ao corpo travado ajudou **+21% e +64%** (sementes 13 e 14).
- 16 a 17 das 25 vagas ocupadas por "zumbis" (corpos inviáveis nunca dominados no Pareto). [RELATORIO_INCREMENTAL:24]

**Corpos bons (opção B) e corpos desenhados à mão (Natureza)** [README §7.6; RELATORIO_CFB_NATUREZA §0, §3]
- Corpos bons, cérebro × cego: +2,6% (7,34 → 7,53 m) e +6,2% (9,26 → 9,84 m); intervalos cruzam zero; visão −2,5% e −7,9%.
- Natureza:

| corpo | voxels (músculo) | cego | com cérebro |
|---|---|---|---|
| lagarta | 120 (80) | **7,13 m** | −25% |
| quadrúpede (pernas 30 cm) | 168 (32) | 2,07 m | +15,5% |
| hexápode | 98 (12) | 1,58 m | +18,5% |

- Ressalva: o braço com cérebro recebe menos mutações de ritmo que o cego (50% das mutações vão para o cérebro, `apps/evolve/main.cpp:539`).

### 3.5 O que se conclui
1. Infraestrutura de ponta a ponta funcionando: física simétrica e estável, determinismo bit a bit computador/navegador, GPU busca e CPU confirma.
2. Proteger o estreante fez o corpo voltar a evoluir e manteve mais formas entre os bons (pré-registrado e replicado, p = 0,0087 e 0,026), sem custar distância.
3. **O corpo manda mais que o controle**: terreno especializa sem criar pernas; cérebro melhora a marcha mas não usa a visão; com músculo de ±20%, perna curta anda menos que lagarta.
4. Gargalo identificado: busca de corpos com população 25 converge cedo e perde vagas para zumbis.

---

## 4. Complementos

### 4.1 Site (https://genese-8eb.pages.dev)
| página | o que tem |
|---|---|
| Abertura | recordista ao vivo + trilha de 58 recordistas da linhagem |
| Corrida | até 8 campeões na mesma prova, planície ou pista com obstáculos |
| Duelo ("Escolha seu competidor") | 22 cartas sem números (ex.: Nigiri = lagarta, Banquinho = quadrúpede, Degrau Sabido/Teimoso = mesmo corpo com/sem cérebro) [`web/data/cartas.json`] |
| Cérebro | bicho com cérebro; botões "tapar os olhos" e "desligar o cérebro" |
| Ciência | gráficos dos relatórios (números conferidos por `analysis/verificar_ciencia.py`) |
| Replays / Galeria | visualizador de replays; corpos de CPPNs aleatórias |
- Precisa de internet (Three.js por CDN) e WebGL. Vídeos de reserva em `docs/videos/` (abertura, duelo, cérebro, recordista).

### 4.2 Próximos passos possíveis
- Remover zumbis do Pareto; população maior e ≥ 1.500 gerações com cérebro.
- Igualar mutações de ritmo entre cego e cérebro; músculo mais forte para dar chance a pernas.
- Membros explícitos estilo Karl Sims; Arena com colisão entre corpos; E1, E3, E6.

### 4.3 Perguntas prováveis (respostas curtas)
- **Por que C++ e não Python/simulador pronto?** Nenhum simulador de robô mole roda no navegador na velocidade necessária; com núcleo único em C++ (nativo + WASM) treino e site fazem a mesma conta.
- **Os operadores ajudaram?** Tirar síntese e genocídio não mudou a diversidade (p = 0,94) = não detectado; mutação variável e imigrante estavam em todos os braços; o recordista descende de um indivíduo da síntese.
- **Síntese em rede de tamanho variável?** Pelo número de inovação: ligações em > 50% da população, peso = mediana.
- **Por que Jacobi?** GS com ordem fixa cria lado preferido (0,86 m de deriva); Jacobi dá 0,000 m e paraleliza na GPU.
- **Por que GPU ≠ CPU?** float × double num sistema caótico; a CPU confirma tudo.
- **Por que 3–6 sementes?** Custo (horas de GPU por rodada); com 6 há teste exato e o efeito replicou; com 3, régua descritiva escrita antes.
- **Por que não surgiram pernas?** Convergência cedo da busca de corpos; a forma mais simples da CPPN é uma cunha que funciona como catraca; com ±20% de músculo perna curta rende pouco (lagarta 7,13 m × quadrúpede 2,07 m).
- **O cérebro vê os obstáculos?** Não: tapar a visão nunca derrubou a nota em 20% nos 8 corpos medidos.

### 4.4 Onde está cada coisa no código
| assunto | arquivo |
|---|---|
| parâmetros de materiais, mundos, solver, anti-trapaça | `core/physics/params.hpp` |
| física (molas, volume, Jacobi, contato) | `core/physics/soft_body.cpp` |
| pistas com obstáculos | `core/physics/terrain.cpp` |
| matemática determinística, PCG32 | `core/math/detmath.hpp`, `core/math/rng.hpp` |
| grade, maior componente, corpos prontos | `core/body/voxel_grid.cpp`, `core/body/natureza.hpp` |
| CPPN, mutações NEAT, cruzamento, expressão do corpo | `core/genome/cppn.hpp`, `core/genome/cppn.cpp` |
| controle nível 1 | `core/control/open_loop.hpp` |
| cérebro e sentidos | `core/control/brain_spec.hpp`, `brain.cpp`, `senses.cpp` |
| nota e detectores | `core/eval/evaluate.cpp` |
| AG, AFPO e operadores da disciplina | `core/evo/neat.hpp`, `core/evo/neat.cpp` |
| MAP-Elites | `core/evo/map_elites.hpp`, `.cpp` |
| programa de evolução (opções de linha de comando) | `apps/evolve/main.cpp` |
| GPU (CUDA) | `gpu/physics_gpu.cuh`, `gpu/gpu_eval.cu` |
| WebAssembly (bicho ao vivo) | `wasm/live.cpp` |
| site | `web/` |
| testes | `tests/test_core.cpp`, `tests/determinism_wasm.sh` |
