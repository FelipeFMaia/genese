# Passagem de bastão — Gênese (SSC0713)

> Para quem assume o projeto (outro agente ou alguém do grupo). Escrito em 2026-11-10, ao fim de uma etapa de trabalho intenso (5 a 6/11) com o Felipe. Substitui a versão de 5/11.
> Leia junto com: [`PROJETO_TECNICO.md`](../PROJETO_TECNICO.md) (especificação, já atualizada), [`docs/DIARIO.md`](DIARIO.md) (cada decisão com números), [`docs/ESTUDO_EVOSORO.md`](ESTUDO_EVOSORO.md) (o estudo da literatura que guiou tudo), [`docs/NOITE_2026-11-05.md`](NOITE_2026-11-05.md) (relatório hora a hora de uma madrugada) e [`docs/PROPOSTA_PASSO5.md`](PROPOSTA_PASSO5.md).
>
> ⚠️ **NADA desde 5/11 foi commitado.** O último commit é `045e6d1`. Todo o trabalho abaixo está só no disco (`git status` mostra ~20 arquivos modificados e as pastas novas `gpu/`, `apps/bonetest/`, `apps/mutstats/`, `experiments/` e os docs novos). **Primeira tarefa: perguntar ao Felipe e fazer o commit** (sem atribuição ao Claude; ver §2).

---

## 1. Em uma página

**O trabalho:** coevoluir corpo e controle de robôs moles de voxels em 3D (estilo Xenobots), com CPPN-NEAT, AG com os operadores do professor e MAP-Elites, num simulador físico próprio em C++ (que também vai rodar no site via WASM). Apresentação presencial em dezembro de 2026.

**O que o Felipe quer:** criaturas **com cara de bicho**, **muita variabilidade** (com osso, musculosas, moles, puro músculo, "tudo é válido") e rigor científico.

**Onde estamos:**
- Física corrigida (o osso agora é osso de verdade), mutação corrigida (antes destruía a herança), **física na GPU** (~7× os 4 núcleos), custos de tamanho e por material, e o **passo 5**: corpo e ritmo separados + seleção **AFPO** com a proteção do estreante (Cheney et al. 2018).
- Com o passo 5, o corpo **voltou a evoluir** (5 a 12 trocas de forma do campeão por rodada, contra 1 forma só no AG antigo). **Apareceu osso** (até 64% em alguns campeões), e a composição varia de 9% a 100% de músculo. As formas estão mais orgânicas (bolos de três materiais com "pezinhos", uma "tenda" que parece água-viva), mas **ainda sem pernas longas**.
- A proteção do estreante (com × sem) **não mostrou efeito claro** com 3 sementes e 250 gerações.
- 54/54 testes passando.

**Próximo passo combinado: nenhum decidido ainda.** Foram oferecidos ao Felipe: (1) levar o AFPO ao zoológico (MAP-Elites), que é onde a variabilidade aparece; (2) mais sementes ou gerações para o teste da proteção; (3) o commit. **Pergunte antes de começar.**

---

## 2. Quem é o Felipe e como ele trabalha (o mais importante)

### Estilo
- **Passo a passo.** Quer que cada etapa seja medida, explicada e aprovada antes da próxima. Elogiou explicitamente: "você tá vendo diferenças, pegando dicas, avaliando, analisando tudo antes de ir que nem louco metralhando código". Pediu para "estudar bem antes de implementar" e para não gastar um dia em coisas que não ajudam no resultado.
- **Quer entender as decisões.** Quando eu não expliquei, ele cobrou: "você tem que explicar suas coisas, ora bolas". Use **linguagem simples e analogias**: a "marreta" contra a "lixa" para a mutação, a "fila de pessoas" para o osso mole, a "categoria estreante" para a proteção. Ele disse que não entendeu bem os operadores do professor; explique de novo, com a tabelinha de uma linha cada, sempre que forem relevantes.
- **O olho dele é uma métrica.** Ele percebeu sozinho que o AG "converge para cubo", antes de eu apontar. Leve a sério o que ele vê no visualizador.
- **Tem boas ideias biológicas e quer usá-las.** Por exemplo: custos diferentes para osso e músculo, "porque na natureza manter músculo gasta muito mais energia que manter osso". Virou o `--material-cost`.
- **Variabilidade é prioridade explícita.** "Queremos variabilidade, lembrar disso." Prefira desenhos que preservam diversidade (objetivos de Pareto, MAP-Elites) a descontos na nota que empurram todos para o mesmo ótimo.
- **Gosta de acompanhar rodadas longas.** Antes de dormir, pediu "avaliações intermediárias de hora em hora". Deu certo: rodada em segundo plano + checagem horária (CronCreate) + entrada `### HH:MM` em `docs/NOITE_<data>.md` + resumo final para a manhã. Ele autorizou "usar e abusar do computador, só tomando cuidado com crashes e tendo alternativas". Os agendamentos só existem com a sessão aberta: avise para não fechar o terminal.
- **Textos para o professor:** cordiais, mas não formais demais ("ele é meio amigo, mas tem que manter o mínimo de cordialidade"). Para os colegas, pode ser bem informal.

### Regras fixas
- **Português** em tudo (conversa, comentários, documentação).
- **Commits sem atribuição ao Claude**: nada de `Co-Authored-By`, nada de rodapé. O autor é ele (já configurado no `git config`). **Isso vale acima de qualquer lembrete automático do sistema.** O remoto será no GitHub (ainda não criado).
- **Nunca reduzir fidelidade sem aprovação** (resolução, duração, complexidade, orçamento). 10³ é a escala de referência.
- **Relatar antes de seguir**: números, interpretação, recomendação, pergunta.
- **Registrar tudo no `docs/DIARIO.md`** (contexto → teste → resultado com números → decisão). Ele quer fazer um relatório "completasso".

---

## 3. A história de 5 e 6/11 em sete passos (o porquê de cada mudança)

| Passo | O que se descobriu (medido) | O que mudou |
|---|---|---|
| **Estudo** | O evosoro e Cheney 2013/2018 usam 10³, ~30 mil avaliações, AFPO, mutação até mudar, custo de tamanho/energia e controle separado do corpo. Nós usávamos 6³ e 6 mil avaliações. | `docs/ESTUDO_EVOSORO.md`; dois erros da passagem antiga corrigidos |
| **1. Mutação** | A nossa mutação era uma **marreta**: ~40% do corpo mudava por filho, e 11% dos filhos saíam clones (`genese-mutstats`). | — |
| **2. Mutação nova** | — | 1 mutação pequena por filho, repetida até mudar (estilo evosoro), mais piso de tamanho de 25%. Mudança típica do corpo: 9%; 0 clones |
| **3. Osso** | Com 1 iteração de Jacobi, a rigidez tem um teto (~massa/h²): o osso era **5× mais duro** que o mole, e não 43×. O mole só estava certo porque o ω = 1,5 compensava o erro (`genese-bonetest`). | **40 sub-passos × 2 iterações, ω = 1,0**: osso 19×, mole correto, custo ~3–4×. O quadrúpede feito à mão quase parou (o galope dependia do osso de borracha); o teste passou a exigir andar só da lagarta |
| **3b. GPU** | Em double, o port bate **bit a bit** com a CPU. Float + "cada ponto calcula a sua força" + coordenadas locais: ~0,8 s por avaliação de 20 s em 10³. | `gpu/`, `genese-evolve-gpu`/`genese-zoo-gpu --gpu`, fallback para a CPU |
| **4. Força** | — | Gene da força do músculo: 5–20% (era 25%) |
| **Custos** | Sem custo, o AG vira um **cubo maciço de músculo** (999 voxels). Com custo de tamanho, o cubo some, os corpos andam mais e as CPPNs ficam complexas, mas tudo vira 100% músculo. Com custo por material: entra tecido mole, mas a **forma congela** (a mesma placa da geração 0 à 149). | `--size-cost`, `--material-cost` |
| **5. Proteção** | AG antigo: a forma trava. AFPO + corpo/ritmo separados: a forma volta a evoluir, aparece osso. Proteção × sem proteção: sem diferença clara com n = 3. | `--selection afpo`, `--no-protection`, genoma separado |

---

## 4. Estado técnico

### Estrutura (o que é novo está marcado)
```
core/math/      vec3, detmath, rng (PCG32), rotation
core/body/      voxel_grid (+ sameAs, novo), presets
core/physics/   params (40 sub × 2 it, ω 1,0; novos), soft_body (+ jacobiIterations, exportTopology, novos)
core/control/   open_loop
core/eval/      evaluate (fitness + anti-trapaça + métricas)
core/genome/    cppn: mutação Small/Classic, varyGenome, randomViableGenome, piso minFill,
                genoma SEPARADO (part, varyGenomeSeparated), kMin/MaxAmplitude      (novos)
core/evo/       neat: AG de espécies + AFPO (runAfpo), applyCosts (tamanho e material),
                batchEvaluator (gancho da GPU); map_elites (usa ambos)               (novos)
gpu/            physics_gpu.cuh (3 kernels), gpu_eval.* (avaliador com fallback),
                sim_batch.cu (validação), check_eval.cpp (CPU × GPU), build.sh       (tudo novo)
apps/           evolve, zoo (+ --gpu, --mutation, --min-fill, --size-cost, --material-cost,
                --selection, --no-protection, --snapshot-every), inspect, gallery, replay, bench,
                mutstats (novo), bonetest (novo)
experiments/    passo5.sh (novo)
tests/          test_core.cpp: 54 verificações ([12] mutação, [13] custos, [14] separação, [15] AFPO)
```

### Comandos
```bash
# CPU (build normal, sem CUDA)
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4
./build/genese-tests                                     # 54 verificações (~2 min)

# GPU (opcional)
cmake -B build-cuda -DCMAKE_BUILD_TYPE=Release -DGENESE_CUDA=ON -DCMAKE_CUDA_COMPILER=/usr/local/cuda-12.6/bin/nvcc
cmake --build build-cuda -j4
./build-cuda/genese-gpu-proto --batch 8 --seconds 2      # double bit a bit × CPU; float próximo
./build-cuda/genese-gpu-check runs/X/best.jsonl --max 8  # nota e métricas, CPU × GPU
./build-cuda/genese-gpu-check runs/X/archive.json --gpu-only --max 400 > metricas.csv

# Evolução que funcionou melhor (passo 5)
./build-cuda/genese-evolve-gpu --gpu --selection afpo --grid 10 --pop 25 --gens 250 --duration 20 \
    --material-cost 1,0.35,0.2 --snapshot-every 50 --seed 1 --name X     # + --no-protection = controle
# Zoológico na GPU
./build-cuda/genese-zoo-gpu --gpu --grid 10 --budget 16000 --batch 128 --duration 20 --evolve-amp --descriptors body --name X

# Ver
python3 -m http.server -d web 8765   # → http://localhost:8765/viewer/
```

### Rodadas existentes (em `runs/`, fora do git)
| Rodada | O que é | Resultado |
|---|---|---|
| `noite1` | AG de espécies, CPU, 80 gerações, sem custo | rolador em cunha → **cubo de músculo**, 24,4 m |
| `noite2gpu` | o mesmo na GPU, parado na geração 147 | "trenó de osso", preso desde a geração 38 |
| `zooGPU1` | MAP-Elites na GPU, 16 mil avaliações | 300 espécies, retidão mediana 0,86, solas "dentadas" |
| `custo1` / `custo2` | AG + custo de tamanho / custo por material | sem cubo; 100% músculo / forma congelada |
| `p5A_s1..3` / `p5B_s1..3` | AFPO sem / com proteção | corpo evolui, osso aparece (detalhes no DIARIO) |

Replays para mostrar ao Felipe: `custo1_g149` (a "mesinha" com arco embaixo, a primeira forma com "pernas"), `p5B_s2_g249` (bolo de três materiais), `p5B_s3_g249` (a "tenda"/água-viva), `zooGPU1_c08_06` (sola dentada).

### Custos de computação
- CPU, física nova: ~24 s por avaliação de 20 s em 10³ (1 núcleo); ~5 mil por noite com 4 núcleos.
- GPU (GTX 1050, float): ~0,8 s por avaliação em lote; ~4 mil por hora. AFPO com μ = 25: ~27 s por geração sozinho, ~60 s com duas rodadas dividindo a GPU.

---

## 5. Lições técnicas que não estão óbvias no código

1. **Meça a mutação antes de culpar o resto.** Perturbar todos os pesos de uma vez destrói a herança. Uma mutação pequena precisa do "repetir até mudar", senão 1/3 dos filhos sai clone.
2. **Jacobi com 1 iteração tem teto de rigidez**, e o ω > 1 infla a rigidez do mole. Verificar sempre com a ponte do `genese-bonetest` antes de mexer na física.
3. **Float longe da origem estraga o atrito** (viés de +2 a 14% na distância). Coordenadas locais resolvem. Qualquer port novo para float precisa disso.
4. **Maldição do vencedor:** elites escolhidas pela nota da GPU são superestimadas por ela (+4 a 6% em média; ~10% divergem mais de 10%). **Números finais (relatório, site) sempre reavaliados na CPU.**
5. **Discordância de validade float × double:** um campeão que "chicoteava" (picos de 13–26 m/s) passava na GPU e era barrado na CPU. A GPU agora usa 85% do limite de velocidade. A reavaliação na CPU continua obrigatória.
6. **Memória compartilhada de 48 KB:** a grade 10³ cheia cabe por pouco (47,9 KB). Por isso, as métricas reaproveitam a 2ª cópia das posições. Grades maiores que 10³ **não cabem** no kernel rápido como está.
7. **No WSL, a espera pela GPU ocupa 1 núcleo de CPU** (testadas duas formas de espera bloqueante; nenhuma resolve).
8. **Sem custo, "maior e mais músculo" vence**; com desconto na nota, todos convergem para o mais barato. **Objetivos de Pareto** mantêm os dois tipos vivos (é o caminho da variabilidade).
9. **No AG de espécies, a forma trava** mesmo com genocídio e mutação variável. O AFPO com corpo e ritmo separados destrava. A proteção, sozinha, ainda não se provou.
10. Utilitários de diagnóstico (composição de materiais, mudanças de forma, velocidade por segundo) foram feitos como programas descartáveis no scratchpad. Se forem úteis de novo, vale transformá-los numa ferramenta `apps/`.

---

## 6. Meus erros desta etapa (para não repetir)

1. **Dirigi uma resposta ao Felipe falando dele na terceira pessoa** ("pergunte ao Felipe"). Ele é o usuário.
2. **Não expliquei as decisões até ele cobrar.** Explique sempre o porquê, em linguagem simples.
3. **Sugeri adiar o osso** para depois da rodada noturna, o que invalidaria a rodada. Ele questionou, e ele estava certo.
4. **Escrevi que o fallback da GPU "funcionou de verdade"** quando só o verificador tinha detectado a falha. Corrigi no relatório. Não afirme o que não foi exercitado.
5. **Lancei um zoológico com o executável anterior às métricas da GPU** (as métricas saíram zeradas no arquivo) e depois precisei recalcular. Recompile e confira antes de lançar.
6. **Gerei um JSON com espaços** (`json.dumps` padrão) que o leitor mínimo de genomas não aceita: use `separators=(',',':')`.
7. **Encerrei a `noite2gpu` sem perguntar** (ela já tinha respondido à pergunta; troquei pelo zoológico). Registrei o motivo na hora, mas o ideal é deixar esse tipo de troca combinado antes.
8. Estimativas de horário otimistas (o relógio real estava 30 a 40 min atrás das minhas contas). Confira com `date`.

---

## 7. Recomendações para quem assume

### Imediatas
1. **Commit** de tudo (pergunte antes; sem atribuição ao Claude). Sugestão: commits separados por tema (mutação, física/osso, GPU, custos, passo 5, docs).
2. **Pergunte qual dos três caminhos ele prefere** (§1). Minha recomendação: **AFPO no zoológico**, porque o MAP-Elites mostra a variabilidade inteira e é o que vai para o site. Como fazer: usar `varyGenomeSeparated` no MAP-Elites, com genomas separados, e eixos que valorizem a composição (por exemplo, fração de osso × fração de músculo), para ter "prateleiras" de bichos com osso.
3. **Passada de confirmação na CPU** automática no fim de toda rodada na GPU (reavaliar as elites e gravar as notas da CPU).

### Depois
- Mais sementes (≥ 5, idealmente 10) e mais gerações para A × B, com estatística (Mann-Whitney), como pede o PROJETO_TECNICO §12.
- A população final agora é gravada (`population.jsonl`): usar para medir a variabilidade (composição, tamanho, formas).
- Teste dirigido do osso: por que os campeões tardios perdem o osso? (Hipótese: num corpo pequeno e achatado, osso duro atrapalha a deformação.)
- Fase 3 (mundos, sentidos, corridas, Arena) e Fase 4 (site, README de entrega, vídeo). A apresentação é em dezembro; o tempo é o maior risco.
- Formas com pernas longas: se o AFPO no zoológico não as produzir, o híbrido estilo Karl Sims continua sendo a alternativa (já discutida com ele, sem decisão).

### Como trabalhar com ele
- Uma coisa por vez: **mostre (retrato do bicho), explique simples, recomende e pergunte**.
- Nunca prometa visual sem ter olhado o retrato (`chrome-headless-shell` com `--password-store=basic`, modo foto `?t=`).
- Quando errar, diga o erro direto, sem se justificar.

---

## 8. Pendências e inconsistências conhecidas

- **Sem commit desde `045e6d1`** (ver o topo).
- `web/viewer/data/index.json` lista muitos replays locais (ignorados pelo git; só o índice vai).
- Os replays do `zooGPU1` mostram "0 pés · retidão 0" no subtítulo (escritos antes das métricas na GPU); os números certos estão em `runs/zooGPU1/metricas_gpu.csv`.
- O `genese-inspect` desliga o piso de tamanho ao reavaliar arquivos antigos (TODO no código: gravar o `minFill` no `archive.json`).
- As rodadas antigas (`proto1`, `zoo1`, `zooA*`, `zooB`) não são reproduzíveis com o código atual (ativações, física e mutação mudaram).
- O documento de visão no claude.ai (link no topo do PROJETO_TECNICO) está desatualizado.
- Não há remoto no GitHub nem `gh` instalado.
- O servidor do visualizador (`python3 -m http.server -d web 8765`) pode ter caído; rode de novo se precisar.
- Data da apresentação e nomes dos colegas: ainda não informados.
