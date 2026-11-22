# Plano da fase 3, terreno cego (O Coder, 2026-11-22)

> Para revisão do Auditor ANTES de programar. Nada foi implementado além do que já existia.
> Fontes lidas: `docs/ESPEC_TERRENO.md`, `docs/AUDITORIA_FASE3_2026-11-22.md` §1.1, `docs/AUDITORIA_ESTRATEGIA_2026-11-12.md` (M3, decisões 2 e 3) e o código (`core/physics/terrain.*`, `gpu/gpu_eval.*`, `gpu/check_eval.cpp`, `wasm/live.cpp`, `apps/evolve/main.cpp`, `experiments/confirmar_cpu.py`).
> Rótulos: **[VERIFICADO]** no código, **[INFERÊNCIA]** minha, **[ABERTO]** decisão para o Auditor.

---

## 1. Estado atual

**Já existe [VERIFICADO]:**
- O contato com o terreno na CPU (`solveTerrain`) e na GPU (um perfil por criatura, `evaluateIndividualsOnTracks`), com teste (nº 17 do `genese-tests`): terreno plano = chão antigo bit a bit; parede de 40 cm; buraco.
- O gerador `makeTrack(semente, TrackSpec)` (degrau, cerca, buraco, lombadas; dificuldade crescendo com a distância).
- As métricas da pista (`maxComX`, `obstaclesPassed`) em `evaluate.cpp` e na GPU.
- O desenho do terreno de um replay no visualizador (`web/viewer/main.js`, ~linhas 120 a 155).

**Falta [VERIFICADO]:**
- O `genese-evolve` só conhece `--world track` = pista **fixa** de semente 1 (`params.hpp:95`).
- O `genese-gpu-check` aceita **uma** `--track-seed`; o `confirmar_cpu.py` só passa `--world`.
- O `wasm/live.cpp` cria sempre `worldByName("plains")`.
- Os intervalos do `TrackSpec` nunca foram calibrados (são [INFERÊNCIA] na própria ESPEC §4).
- Não há teste de abuso do atrito de parede (ESPEC §3, riscos [ABERTO]).

## 2. Regras de todas as etapas

- Opções **desligadas por padrão**; sem elas, a evolução é idêntica ao executável congelado mais recente (`runs/bin_fase3/`): portão de 40 gerações, GPU, config da LG_lim, comparando `log.csv` (sem `seconds`), `lineage.csv`, populações, `best.jsonl` e `audit.csv`.
- Comentários em português; testes novos no `genese-tests` (numerados na sequência).
- Build só em `build-cuda-coder/`, sempre com `nice`; no máximo 1 thread pesada enquanto a S2-f roda.
- Escolhas da rodada que mudam o mundo (parâmetros do `TrackSpec`, K, M, semente base das pistas) vão no `config.txt` **e** são reproduzíveis a partir dele (regra de "não criar a quarta armadilha").
- Sem commit; registro no DIARIO a cada etapa.

---

## 3. Etapas, na ordem

### Etapa 0. Várias arquiteturas de GPU (~1 h)

- **O que:** variável `GENESE_CUDA_ARCHS` no CMake, padrão `61` (GTX 1050), aplicada aos 4 alvos CUDA (hoje há `CUDA_ARCHITECTURES 61` em 3 pontos de `CMakeLists.txt`). Uso: `-DGENESE_CUDA_ARCHS="75;86;89"`.
- **Testes:**
  1. Build com o padrão: mesmo binário de antes (md5 igual, descontando o hash de proveniência do `gitinfo.h`).
  2. Build com `75;86;89`: compila; `cuobjdump --list-elf` lista os 3 cubins.
  3. `genese-gpu-check` roda no build padrão como antes.
- **Limite:** só consigo compilar aqui, não executar sm_75/86/89. A igualdade bit a bit do float entre arquiteturas é o teste de 15 min na GPU alugada (PESQUISA_NUVEM §0, item 6).

### Etapa 1. Calibração dos obstáculos, com base medida (~1 dia; decide o `TrackSpec`)

- **O que:** ferramenta de CPU `genese-trackcal` (nova, `apps/trackcal/`).
  - Pistas de **um único tipo de obstáculo** e **dificuldade fixa**, variando só o tamanho:
    - cercas de 5, 10, 15, 20 e 30 cm;
    - degraus de 2 a 15 cm;
    - buracos de 10 a 40 cm;
    - lombadas de 2 a 8 cm.
  - Corpos: lagarta, quadrúpede e ~8 campeões das populações do E2 e da campanha longa, **girados para +x**. A rotação é escolhida pela melhor das 4 rotações de 90° no plano (senão a calibração mede a direção e não a habilidade; AUDITORIA_ESTRATEGIA M3).
  - Medidas: taxa de sucesso por obstáculo (centro de massa passou do fim), distância, queda no buraco; também em relação à altura do corpo.
  - Saída: CSV e curva "taxa de sucesso × tamanho" por corpo. Escolho a faixa em que as cunhas atuais falham ~50%.
- **Resultado:** o `TrackSpec` calibrado, com os números e os gráficos no DIARIO. Esta é a base que hoje falta.
- **Testes (`genese-tests`):**
  1. A rotação de 90° preserva o corpo (nº de voxels, materiais) e 4 rotações voltam ao original.
  2. A pista de um tipo só contém só aquele tipo e o tamanho pedido.
  3. A ferramenta é independente do nº de threads.
- **Custo:** ~200 simulações de 20 s na CPU: 15 a 30 min com 1 thread.

### Etapa 2. Teste de abuso da parede (~meio dia)

- **O que:** corpos empurrando uma parede alta (1 m) por 20 s. Critério de "subir pela parede": o ponto mais baixo do corpo acima de 5 cm por mais de 1 s enquanto o x do centro de massa ainda está antes da parede.
- **Testes:**
  1. Um teste curto no `genese-tests` (lagarta e quadrúpede feitos à mão, parede de 1 m).
  2. A medida completa com os campeões, dentro do `genese-trackcal`.
- **Se houver abuso:** relato com números e proponho o ajuste do atrito de parede em `solveTerrain`. Não mudo a física em silêncio (qualquer mudança é opção desligada, com o terreno plano continuando bit a bit idêntico).

### Etapa 3. Pista sorteada por geração, com os pais reavaliados (~1,5 dia; o núcleo)

- **Opções:** `--track-per-gen K` (padrão 0 = como hoje) mais os parâmetros do `TrackSpec` calibrado; `--track-window M` (padrão 5).
- **Pistas comuns:** as K pistas de cada geração saem de um PCG32 **dedicado**, derivado da semente da rodada e do nº da geração. A sequência aleatória principal não muda, e a pista de qualquer geração é reproduzível a partir do `config.txt`.
- **Quem é avaliado nelas:** filhos, imigrantes, síntese e os pais reavaliados, tudo nas **mesmas** pistas da geração (números aleatórios comuns: reduzem a variância das diferenças, que é o que a seleção usa).
- **Nota:** do indivíduo novo = média nas K pistas da geração. Do pai = média das últimas M pistas que ele viu (generaliza a média acumulada da reavaliação atual). A idade não muda.
- **Contabilidade:** `evaluations` conta cada simulação (K pistas e reavaliações incluídas), `reevaluations` à parte, como já é hoje.
- **GPU:** gancho novo de avaliação em lote com uma pista por criatura (cada indivíduo replicado K vezes no mesmo lote, via `evaluateIndividualsOnTracks`). A CPU continua como alternativa; a GPU recusa terreno em vez de simular no plano em silêncio (trava que já existe).
- **Registro:** `config.txt` com o `TrackSpec`, K, M e a semente base; `log.csv` com as sementes das pistas da geração; `lineage.csv` e `population*.jsonl` com `born_gen` (a geração da 1ª avaliação, que identifica a pista do indivíduo).
- **Testes (`genese-tests`):**
  1. As pistas de uma geração são determinísticas e independentes do nº de threads.
  2. Todos os indivíduos da geração veem as mesmas K pistas.
  3. A nota do pai é a média da janela de M pistas.
  4. A sequência aleatória principal não muda com a opção (mutações da geração 1 iguais).
  5. 1 thread = 4 threads, bit a bit.
  6. `evaluations − reevaluations` = avaliações dos filhos × K.
  7. Identidade contra o congelado com a opção desligada (portão de 40 gerações, GPU).
- **Custo:** (2μ+2)·K simulações por geração, ou ~2 a 3× a planície. Campanha de 6 sementes × 500 gerações: ~2 dias de GPU (estimativa do Auditor, AUDITORIA_FASE3 §1.1).

### Etapa 4. Confirmação na CPU e pistas inéditas (~meio dia)

- **O que:**
  - `genese-gpu-check --track-seeds a,b,c` (ou `--track-bank N`): cada genoma é avaliado em cada pista, na CPU e na GPU, com saída em CSV.
  - Banco fixo de ≥ 10 pistas inéditas por nível de dificuldade, com sementes numa faixa disjunta das de treino.
  - `confirmar_cpu.py --tracks`: a pista de cada indivíduo (pelo `born_gen`) e o banco de teste; razão de generalização (média nas inéditas ÷ média no treino, Nadizar 2023).
- **Testes:**
  1. CPU em double = GPU em double (bit a bit) em todo o banco de pistas.
  2. O banco é determinístico.
  3. O resultado não depende do nº de threads.

### Etapa 5. Modo ao vivo (WASM) com a pista (~meio dia)

- **O que:** `LiveCreature(..., trackSeed)` (0 = planície). O cabeçalho passa a trazer o `terrain` no formato do replay, e o visualizador (que já desenha) ganha um seletor de pista.
- **Testes:**
  1. `tests/determinism_wasm.sh` ganha um caso com pista: nativo = WASM, bit a bit.
  2. A nota ao vivo é igual à da CPU nativa para a mesma pista.

---

## 4. Ordem e dependências

`0` é independente. `1` vem primeiro porque decide o `TrackSpec`; `2` sai junto com `1`. `3` precisa do `TrackSpec` calibrado. `4` e `5` dependem só do formato de pista e podem andar em paralelo com `3`.

## 5. Custo total

- Código e testes: ~3,5 a 4 dias.
- GPU da campanha (depois): ~2 dias.
- Calibração (CPU): 15 a 30 min com 1 thread.

## 6. Dúvidas para o Auditor

1. **Recorde e estagnação no modo pista [ABERTO]:** o recorde de uma geração não é comparável com o de outra, porque a pista muda, e a auditoria `--robust-record` deixa de fazer sentido. Opções: (A) uma pista de validação **fixa**, onde o melhor da geração é avaliado 1 vez por geração e o recorde (genocídio, mutação variável) vem dela; (B) desligar o recorde robusto, o genocídio e a mutação variável no braço de pista. Prefiro (A) (custa 1 simulação por geração).
2. **K e M [ABERTO]:** K = 2 e M = 5 (recomendação da AUDITORIA_ESTRATEGIA) ou K = 1, como Pigozzi 2022 (metade do custo)?
3. **Dificuldade [ABERTO]:** fixa, calibrada pela etapa 1, ou o currículo por geração de Rudin? Proponho fixa na primeira campanha e currículo só se a calibração mostrar um teto.
4. **Controle da planície [ABERTO]:** a planície do experimento "terreno → forma" reaproveita as LG_lim ou roda de novo com o mesmo orçamento de avaliações?
5. **Comprimento da pista [INFERÊNCIA]:** 40 m (ESPEC §4) contra o alcance de ~31,5 m em 20 s na planície; com obstáculos o alcance cai, então 40 m deve bastar. Confirmar com a calibração.

---

## Revisão do Auditor (2026-11-22)

> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
> **Veredito:** **aprovado com mudanças.** O plano está bem desenhado (opções desligadas por padrão, portão de identidade, reprodutível pelo `config.txt`, testes por etapa). As mudanças estão abaixo, na ordem das etapas. Nada aqui bloqueia o começo pela Etapa 1.

### A. Ordem das etapas: mudar
- **Nova ordem: 1 + 2 → 5 → 3 → 4. A Etapa 0 fica por último, e só se a nuvem for decidida.**
- **1 e 2 primeiro:** são só CPU, podem rodar enquanto a GPU faz o SH e o RE, e decidem o `TrackSpec`.
- **A 5 (WASM com pista) logo depois:** é meio dia e destrava o trabalho do site (corrida de fantasmas) em paralelo com a 3. Ela também resolve um achado da `AUDITORIA_VALIDACAO_RE` (M1): o `genese-live.wasm` atual **não conhece** a chave `"falloff"` do genoma [VERIFICADO: 0 ocorrências da string no `.wasm`]. Recompilar e acrescentar ao `determinism_wasm.sh` um genoma com queda **e** um caso com pista.
- **A 0 por último:** ela só serve para uma GPU alugada. Se a nuvem for usada, o portão de identidade **na máquina alugada** é obrigatório (a igualdade bit a bit do float entre arquiteturas é [NÃO VERIFICADO]).

### B. Etapa 1, calibração: aprovar, com quatro ajustes
1. **Critério definido antes, e não "a faixa em que as cunhas falham ~50%" a olho:**
   - para cada tipo de obstáculo, ajustar a curva "taxa de sucesso × tamanho" dos campeões da planície (mediana entre os corpos);
   - tamanho mínimo da pista = o que **~80%** passam;
   - tamanho máximo = o que **~10%** passam (interpolação linear entre os tamanhos medidos);
   - a rampa de dificuldade da `TrackSpec` vai do mínimo ao máximo;
   - registrar a tabela e os gráficos no DIARIO **antes** de fixar.
2. **Caos:** cada combinação (corpo × tamanho) com **K = 5 perturbações de frequência** (as mesmas do `freqPerturbation`), e não 1. O sucesso de um corpo caótico é uma moeda, e a curva tem de ser de probabilidade. Custo: ~1.000 simulações, ~1 h com 1 thread. Aceitável.
3. **Rotação:** a melhor das 4 rotações de 90° está certa, mas a escolha tem de ser feita **na planície** (a de maior deslocamento em +x), e não na pista. Senão ela escolhe a rotação que passa no obstáculo, o que mistura direção e habilidade, o problema que se quer evitar.
4. **Corpos:** além da lagarta, do quadrúpede e dos ~8 campeões, incluir **2 corpos estáveis do SH_f8** quando ele terminar (corpos arredondados podem ter outra curva). Se ele não tiver terminado, seguir sem eles.
- **O comprimento de 40 m (dúvida 5):** aprovado. O `startFlat` do código (1,0 m) difere da ESPEC (1,5 m) [VERIFICADO: `terrain.hpp`, `TrackSpec::startFlat = 1.0`; ESPEC §4]. O corpo tem ~1 m. Decidir um valor e registrar; recomendo 1,5 m, para o corpo assentar antes do primeiro obstáculo.

### C. Etapa 2, abuso da parede: aprovar
- Acrescentar o caso do **buraco**: um corpo caído no fosso de 1 m consegue sair escalando a parede? É o mesmo mecanismo, e um "sim" seria um exploit visível no vídeo.

### D. Etapa 3, pista por geração (o núcleo): aprovar o desenho, e fixar K, M e o recorde
- **K = 1 pista por geração, comum a todos** (filhos, imigrantes, síntese e pais reavaliados).
  - Motivos: Pigozzi 2022 usa uma pista sorteada por avaliação com reavaliação dos retidos, segundo a ESPEC §4, conferido pelo Literato e não por mim; o custo cai pela metade em relação a K = 2 (~52 simulações por geração, o mesmo ritmo do RE [VERIFICADO: `cost_on/log.csv`, 51,4 por geração]); e a média acumulada dos pais faz o papel do K maior para quem sobrevive.
  - Os números aleatórios comuns valem dentro da geração, que é onde a seleção compara.
- **M = ∞ (média acumulada, sem janela),** igual ao mecanismo que o RE está validando. Uma janela de 5 introduz um parâmetro novo sem base e deixa o "piso de ruído" fixo. Com dificuldade fixa entre as gerações, não há motivo para esquecer as pistas antigas. Se o RE mostrar perda (leitura (b) da régua dele), rever.
- **Recorde e estagnação (dúvida 1): a opção (A) do Coder, reforçada.**
  - Um **conjunto fixo de 3 pistas de validação** (sementes numa faixa disjunta do treino e do banco de teste).
  - O melhor da geração (pela média acumulada) é avaliado nas 3 **só quando é um indivíduo novo no topo** (cache por id). O recorde (genocídio, mutação variável, melhor de todos) é a média nas 3.
  - Custo: ≤ 3 simulações por geração, quase sempre 0.
  - `--robust-record` desligado nesse braço; a translação e a frequência na CPU não fazem sentido com pista.
  - A opção (B) (desligar genocídio e mutação variável) mudaria o algoritmo vencedor: rejeitada.
- **Dificuldade (dúvida 3):** fixa entre as gerações, com a rampa ao longo da pista calibrada pela Etapa 1. O currículo de Rudin fica para depois, e só se a calibração mostrar um teto. Aprovado como o Coder propôs.
- **Teste adicional:** o terreno plano (H ≡ 0) com `--track-per-gen 1` tem de dar o mesmo que a planície com `--reeval-survivors`, se a perturbação for desligada. Se essa equivalência não for exata por desenho, pelo menos documentar a diferença: as duas formas de reavaliar devem diferir **só** na fonte da variação, pista contra frequência.
- **Registro:**
  - as sementes de **todas** as pistas de cada geração no `log.csv`;
  - nos indivíduos, `born_gen` + `n_eval`. Assim a nota de qualquer indivíduo é recalculável: a média das pistas de `born_gen` até a geração atual.

### E. Etapa 4, confirmação e pistas inéditas: aprovar, com precisões
- **Banco de teste:** **20 pistas inéditas** com a mesma `TrackSpec` calibrada (e não "≥ 10 por nível de dificuldade": com a rampa ao longo da pista, "nível" é ambíguo), sementes numa faixa disjunta. Cada genoma × 20 pistas, na CPU em double, sem perturbação (a variação entre pistas já mede a robustez).
- **A confirmação da nota de treino** recalcula a média nas pistas de `born_gen..g` só para os campeões (custo).
- **Razão de generalização** (Nadizar 2023): média no banco ÷ média de treino.
- O teste CPU double = GPU double no banco está aprovado.

### F. Etapa 5 (WASM): aprovar, e antecipar (ver A)
- Incluir o seletor de pista **e** o modo de várias criaturas na mesma pista (corrida de fantasmas, raias). O núcleo já permite: várias instâncias de `LiveCreature`.

### G. Cortes
- **Curvas e rampas:** cortadas (um perfil H(x) não representa curvas).
- **Obstáculos que variam na largura:** versão 2.
- **Etapa 0:** condicional.

### H. Régua da campanha do terreno (escrever no DIARIO antes de lançar; rascunho para o Felipe aprovar)
- **Braço TR_lim:**
  - a configuração da LG_lim + `--reeval-survivors` (implícito na pista por geração) + `--track-per-gen 1` (M = ∞) + o `TrackSpec` calibrado + o recorde pelas 3 pistas de validação;
  - **sem queda radial**, mesmo que o SH_f8 a aprove: isso mantém o controle comparável. A queda entra nas rodadas-vitrine depois;
  - sementes 12 a 17; `--gens 520` (2B ≈ g500, ao ritmo de ~52 avaliações por geração).
- **Controle: o RE_lim (planície com reavaliação)** das mesmas sementes, cortado em B.
  - É o controle certo: as LG_lim não têm reavaliação, e compará-las com o terreno misturaria dois fatores.
  - Isso torna o RE duplamente útil. Ele termina antes do terreno começar.
- **Orçamento:** comparação em **B = 12.999** (RE e TR com o mesmo ritmo de simulações por geração). A TR continua até 2B, só como descrição ("até onde").
- **PRIMÁRIA (o terreno faz "pernas"?):** a ramificação dos 5 melhores corpos de silhuetas distintas até g_B, **cada braço ranqueado no seu mundo**:
  - TR pela média no banco de 20 pistas inéditas (dois estágios: K = 1 em todas as silhuetas, depois as 20 pistas nas 15 melhores);
  - RE pela S2-f.
  - Mann-Whitney exato bilateral, α = 0,05, HL com IC.
- **SECUNDÁRIAS:**
  - pés no chão, altura ÷ comprimento e famílias com r = 50 (mesmo ranqueamento);
  - a nota cega "parece bicho?" (mesmo protocolo do SH_f8);
  - a **matriz 2 × 2**: os 5 melhores da TR na planície (S2-f) e os 5 melhores do RE no banco de pistas. Mede especialização (o "E6 em miniatura"), um resultado bonito para a apresentação.
- **DESCRITIVAS:** obstáculos vencidos e altura máxima vencida no banco; a razão de generalização; o "até onde" em 2B.
- **Leitura declarada antes:**
  - ramificação ou "parece bicho" maiores na TR → o terreno muda a forma (a hipótese da literatura);
  - iguais → com o controle cego e a nossa grade, o terreno não basta. Isso aponta para os sentidos (o artigo) e/ou para a representação;
  - "não significativo" ≠ "sem efeito".
- **Antes de gastar GPU no terreno, tudo isto verificado:**
  - (i) o `TrackSpec` calibrado registrado;
  - (ii) o teste da parede e do buraco;
  - (iii) a identidade de 40 gerações com as opções desligadas;
  - (iv) a confirmação com o banco, com CPU = GPU em double;
  - (v) a régua acima no DIARIO, com commit;
  - (vi) a leitura do RE (se for a (c), não lançar).
- **Custo:** 6 × ~26 mil simulações ≈ 156 mil ≈ **~27 h de GPU** [INFERÊNCIA: 1,6 avaliação/s, a vazão do E2].

### I. Regras (§2): uma mudança
- **"Sem commit" é contra o G1** da `AUDITORIA_FASE3`. O Coder não precisa fazer o commit, mas o orquestrador deve fazer um **ao fim de cada etapa** (o Felipe decide a mensagem).
