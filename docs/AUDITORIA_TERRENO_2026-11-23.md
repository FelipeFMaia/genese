# Auditoria do terreno: catapulta, calibração e etapa 3 (O Auditor, 2026-11-23)

> Escopo: commits `9dfe6aa` (calibração e parede) e `fdde897` (pista por geração), dados de `runs/trackcal/`, código do contato (`core/physics/soft_body.cpp`, `gpu/physics_gpu.cuh`), do anti-trapaça (`core/eval/evaluate.cpp`, `gpu/gpu_eval.cu`) e da evolução (`core/evo/neat.*`, `apps/evolve/main.cpp`).
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
> Não alterei código, documentos existentes nem o git. Rodei só diagnósticos de CPU (1 thread, `nice`), numa cópia instrumentada do núcleo fora do repositório (comandos no Apêndice A).

---

## 0. Decisões, em poucas linhas

1. **Não é um defeito do contato, e também não é um comportamento a ser selecionado.** É um **falso positivo do detector de velocidade**. O contato não cria energia. O pico de mais de 25 m/s dura alguns sub-passos e não mexe no centro de massa, e os corpos "invalidados" teriam subido o degrau e andado mais de 30 m. (Detalhes na §3.)
2. **A decisão é a opção (c): trocar o detector, não a física.** Entra um detector "v2", atrás de uma opção desligada por padrão:
   - NaN e voxel invertido continuam valendo;
   - teto de explosão de **60 m/s** por ponto;
   - um detector de **ganho de distância impossível**, pelo centro de massa;
   - o número de picos acima de 25 m/s passa a ser **métrica gravada**, e não sentença de morte.

   O atrito de parede **fica como está**; vale só uma análise de sensibilidade (μ de parede de 0,5). Os testes que provam a correção estão na §4.
3. **A `calibratedTrackSpec()` não pode ser usada.** Os números dela medem o detector, não a habilidade:
   - 90% das células corpo × tamanho dão o mesmo resultado nas 5 "réplicas", e o n efetivo é de 8 corpos;
   - a medição foi feita com o obstáculo a 1,0 m, e a pista usa 1,5 m.

   Refazer depois do detector v2, com a fase de contato como réplica, ≥ 20 corpos e a curva média com intervalo de confiança (§5).
4. **A etapa 3 tem um erro de desenho grave (ALTO),** que eu mesmo aprovei na revisão de 22/11.
   - Com uma pista comum por geração, o filho (1 nota, na pista desta geração) concorre com pais cuja nota é a média de muitas pistas.
   - Numa geração de pista fácil, todos os filhos ganham; numa difícil, todos perdem. A seleção passa a premiar "nascer na geração certa".
   - **Correção:** nota normalizada por geração (percentil entre todos os simulados na mesma pista), com um teste de invariância (§6, E3-1).
   - Há ainda três achados MÉDIOS e dois BAIXOS (§6).
5. **O RE_lim não é um controle limpo do terreno.** Ele difere da pista em 5 coisas além dos obstáculos [VERIFICADO, §6 E3-5].
   - O controle certo é um braço **TR0**: a mesma máquina, a mesma opção e as mesmas pistas por geração, mas **planas** (`--track-spec flat`, a implementar).
   - A régua (rascunho na §7) passa a ser TR × TR0, e o RE fica como descritivo.
6. **Antes de gastar GPU:** detector v2 → normalização e TR0 → recalibração → decomposição de variância pista × corpo → etapa 4 → portão de identidade → piloto de 30 gerações → régua com commit (§7.1).

---

## 1. Em linguagem simples (para o Felipe)

- **O que parecia:** um terço das simulações com obstáculo "trapaceava": um ponto do corpo passava de 25 m/s logo ao encostar num degrau, até de 2 cm, e o juiz anulava a corrida.
- **O que é de fato:** os nossos bichos já **vibram muito** andando na planície (pontos a 15 a 18 m/s, enquanto o corpo anda a ~1,5 m/s), porque o material quase não tem amortecimento interno. Ao bater num obstáculo, essa vibração dá um pico curtinho, de 2 a 3 milésimos de segundo, que cruza a linha dos 25 m/s.
- **Esse pico não dá vantagem nenhuma.** Desliguei o juiz e deixei as mesmas corridas irem até o fim:
  - o E2_lim_s6 subiu o degrau de 2 cm e andou **30,5 m**;
  - o E2_puro_s6 subiu o de 5 cm e andou **31,4 m**.

  O juiz estava anulando bichos bons.
- **A física do choque está certa.** Lancei corpos sem músculo contra degraus, cercas e paredes, e a energia total **só diminui** (o mesmo que na planície). O choque não cria energia.
- **Decisão:** trocar o juiz, e não a física. Continua anulado quem explode de verdade (NaN, voxel virado do avesso, ponto a mais de 60 m/s) ou quem ganha distância de forma impossível. Os picos curtos viram uma estatística registrada.
- **A calibração dos obstáculos precisa ser refeita.** Os tamanhos "calibrados" (degrau de 5,6 a 7,7 cm) refletem o juiz errado, e as 5 repetições por caso eram quase sempre idênticas: na prática, uma só.
- **Na pista por geração há um problema de justiça.** Todos correm na mesma pista naquela geração, mas os filhos são julgados só por ela e os pais pela média de muitas. Em geração de pista fácil, todos os filhos ganham dos pais; em geração difícil, todos perdem. A correção é comparar cada um com os outros **da mesma pista** (a posição no ranking daquela pista).
- **Para dizer "o terreno mudou a forma",** o controle precisa ser a mesma evolução numa pista **plana**, e não as rodadas da planície que já temos: estas diferem em 5 detalhes além dos obstáculos.

---

## 2. Veredito geral

O trabalho do Coder foi honesto e bem feito no essencial:
- não mexeu na física em silêncio;
- achou os 33% e publicou as duas curvas;
- passou no portão de identidade;
- deixou a proveniência completa.

O diagnóstico dele, porém, estava errado. Os números da calibração não servem, e o desenho da etapa 3 (aprovado por mim) tem uma falha que comprometeria a campanha. Nada disso exige reescrever a física: são 2 a 3 dias de código e de CPU antes de gastar GPU.

**Os três maiores riscos:**
1. **Seleção por sorte de pista** (E3-1): sem normalização, a campanha TR pode não selecionar habilidade em terreno, e a comparação com qualquer controle fica confundida.
2. **Um juiz que mata por vibração:** com o detector atual, a pressão seletiva em terreno é "não vibre", e não "suba". Isso muda a forma que evolui (corpos amortecidos e baixos), que é a variável primária do experimento.
3. **O controle errado:** comparar TR com o RE_lim mistura obstáculo, direção da nota (+x contra qualquer direção), limite de velocidade na GPU (25 contra 21,25 m/s), mecanismo do recorde e o choque de pista por geração.

---

## 3. Pergunta 1: defeito do contato ou comportamento legítimo?

### 3.1 O código do contato [VERIFICADO: `core/physics/soft_body.cpp:561–598`; `gpu/physics_gpu.cuh:236–286`]

- **Contato de cima:** projeção para y = H(x) e atrito de Coulomb PBD no plano horizontal, com profundidade d como substituta da força normal.
- **Contato de lado:** o ponto volta para o plano da parede (`wallX`), com atrito de Coulomb no plano (y, z) da parede, proporcional à penetração horizontal (linha 582).
- **Velocidade:** depois do contato, v = (x − x_prev)·amortecimento/h (linha 630).
- **A projeção não pode injetar velocidade.** A posição final fica sempre entre x_prev e a posição tentada, na direção normal, e o atrito só reduz ou zera o deslocamento tangencial.
  - O único ramo que poderia teleportar um ponto ("já estava abaixo do topo") exige que o ponto tenha terminado o sub-passo anterior dentro do sólido. Isso não ocorre em double, e em float a folga de 10 µm (`wallEps`) evita [INFERÊNCIA a partir do código].
- **A GPU é uma cópia fiel,** com a folga ajustada ao float (linhas 211–219, 277) [VERIFICADO].

### 3.2 Medições (cópia instrumentada do núcleo, CPU double, 1 thread)

**(a) Teste passivo.** Músculos desligados, corpo do E2_lim_s6 (rotação 3) assentado e lançado a 4 m/s contra o obstáculo, 3 s.
- A energia total E = cinética + elástica + potencial **não pode subir** sem fonte.
- Resultado:

| cenário | E inicial (J) | E final (J) | soma dos ganhos de quadro (J) | maior ganho num quadro (J) |
|---|---|---|---|---|
| planície (controle) | 4.296,5 | 671,6 | 1,75 | 0,12 |
| degrau de 2 cm | 4.296,5 | 718,0 | 0,00 | 0,00 |
| degrau de 8 cm | 4.296,5 | 864,4 | 0,00 | 0,00 |
| cerca de 10 cm | 4.296,5 | 674,8 | 0,13 | 0,06 |
| parede de 1 m | 4.296,5 | 670,4 | 0,89 | 0,08 |

- **Leitura:** o contato com obstáculos é dissipativo, como o chão plano. O "ruído" de ganho (≤ 2 J em 4.300) é o mesmo da planície e vem da iteração de Jacobi não convergida [VERIFICADO: saída do `passive`].
- Com 9.154 contatos de parede em atrito estático (parede de 1 m), nenhum ganho acima do da planície.

**(b) Teste ativo, com balanço de energia.** Contei o trabalho **líquido exato** dos músculos (variação da energia elástica pela mudança do repouso: ½k[(L−L′)² − (L−L)²], e o análogo do volume) e acompanhei E − E₀ − W_músculo.
- Em 5 simulações (2 corpos, planície e degrau, com e sem atrito de parede), o máximo foi **−0,12 J** e **−0,21 J**: nunca positivo. Não há criação líquida de energia.
- Há ganhos isolados num quadro além do trabalho muscular:
  - +25 J **na planície** (lim_s6, t = 1,10 s): o Jacobi não é estritamente dissipativo quadro a quadro;
  - +3,9 J no degrau de 5 cm do puro_s6, logo antes do pico (t = 1,68 s), e que some sem o atrito de parede.

  São pequenos e compensados no acumulado [VERIFICADO: saída do `diag`].

**(c) O pico é transitório e sem vantagem.** Mesmas simulações de 20 s com o limite de velocidade desligado (os outros detectores ativos):

| corpo e obstáculo | pico (m/s) | instante (s) | válido sem o limite? | nota (avanço em +x) |
|---|---|---|---|---|
| E2_lim_s6, degrau de 2 cm | 26,89 | 1,433 | sim (volume mín. 0,27) | **30,52 m** |
| E2_puro_s6, degrau de 5 cm | 33,57 | 1,700 | sim (0,42) | **31,35 m** |
| E2_lim_s6, degrau de 8 cm | 28,26 | 1,250 | sim | 0 (recuou) |
| E2_lim_s6, planície | 17,73 | — | sim | 34,92 (= `cal_rot.csv`) |

- Os bichos que a calibração contou como "falha" subiriam o degrau e andariam ~30 m.
- Um ponto de canto (~0,125 kg) a 30 m/s tem um momento ~0,4% do de um corpo de 275 kg a 1,5 m/s [INFERÊNCIA: conta de ordem de grandeza]. Não move o centro de massa.

**(d) Rastreio do ponto que dispara.**
- **E2_puro_s6, 5 cm:** o ponto 622 estava preso por atrito estático na parede 23 sub-passos antes e encostado 10 sub-passos antes. É compatível com "prende e solta" (*stick-slip*).
- **E2_lim_s6, 2 cm:** o ponto 468 **nunca tocou a parede** (está sobre o topo do degrau, y = 5 cm). É vibração do corpo, não liberação de um pé preso.

[VERIFICADO: saída do `diag … -1`]

**(e) Convergência do solver.** Com mais iterações e sub-passos, a vibração na planície não muda (pico de 15,7 a 17,3 m/s), mas o pico no degrau varia de 21 a 42 m/s, sem tendência:

| configuração | pico no degrau de 2 cm (m/s) |
|---|---|
| 40 × 2 | 26,9 |
| 40 × 4 | 38,4 |
| 40 × 8 | 38,7 |
| 80 × 2 | 21,1 |
| 160 × 2 | 20,9 |
| 80 × 4 | 42,0 |

Não é um artefato que desaparece com o solver exato [VERIFICADO; com 1 amostra por configuração, e o caos muda a trajetória, então isto não é uma curva].

**(f) A vibração de base.** Os pontos dos campeões chegam a 15 a 19 m/s **na planície**:
- 17,73 no lim_s6 e 14,91 no puro_s6 [VERIFICADO: `diag`];
- 17,7 a 19,2 m/s no DIARIO de 19/11 [VERIFICADO: DIARIO, linha 552].

O comentário do código diz "chicotes legítimos chegam a ~10 m/s" [VERIFICADO: `params.hpp:73`], o que está desatualizado. O corpo não tem amortecimento interno: só o global, de 0,8 s⁻¹ [VERIFICADO: `params.hpp:57`, `soft_body.cpp:609,630`]. O limite de 25 m/s fica a 1,4× do regime normal.

### 3.3 Conclusão da pergunta 1

- **Não é defeito do contato** (nem a projeção nem o atrito criam energia).
- **Não é "trapaça".** O pico não dá distância.
- **É um detector mal calibrado** para um corpo pouco amortecido. No terreno, cada choque dá uma nova chance de um pico de um único ponto, num único quadro, cruzar 25 m/s.
- O atrito estático de parede **aumenta a frequência** desses picos em alguns corpos (puro_s6), por prender e soltar, mas é Coulomb padrão de PBD, com μ = 1 (plausível para gel em superfície dura), e não cria energia.
- A hipótese do Coder ("catapulta causada pelo atrito de parede") é **parcial**:
  - num dos dois casos rastreados o ponto nunca tocou a parede;
  - tirar o atrito muda a trajetória de forma caótica, e no degrau de 8 cm o pico **aumentou** (28,3 → 30,2 m/s).

---

## 4. Pergunta 2: a decisão e o que o Coder implementa

**Decisão: (c), trocar o detector. A física do contato fica intacta.**

- Mexer no atrito de parede (opção a) trataria um sintoma, sem garantia: o caso lim_s6 de 2 cm não envolve parede.
- Manter tudo (opção b) faz a evolução selecionar "não vibrar", e não "subir", e anula ~1/3 dos filhos por sorteio.

### 4.1 O detector v2 (`SimParams::speedRule = Legacy | V2`, padrão Legacy)

1. **Mantidos:** NaN/inf e voxel com volume < 15% (a cada 6 quadros), como hoje.
2. **Teto de explosão:** ponto com |v| > **60 m/s** no fim do quadro → inválido ("explosão numérica").
   - Base: a 60 m/s um ponto anda 2,5 cm por sub-passo, metade de uma célula de 5 cm. O contato com o terreno continua correto (cercas ≥ 10 cm, e o laço da parede supõe < 1 célula).
   - Explosões de verdade passam disso em poucos sub-passos e terminam em NaN [INFERÊNCIA]. O valor exato sai da medição do item 4.3.
3. **Ganho impossível de distância:** velocidade horizontal do centro de massa, em janelas de 0,5 s, acima de **5 m/s** → inválido.
   - Os campeões andam ~1,5 m/s (34,9 m em 19,5 s).
   - É o detector que pega uma catapulta **que importa** (a que dá nota) [INFERÊNCIA: o valor deve ser confirmado na medição do 4.3, como o 1º percentil acima do máximo visto].
4. **Métrica, não sentença:** `spikeFrames` (quadros com algum ponto > 25 m/s) e `maxSpeedSeen` vão para o `EvalResult`, o CSV do trackcal e a população. Isso permite auditar depois se a seleção favorece vibradores.
5. **GPU:**
   - o mesmo teto e a mesma janela do centro de massa (os kernels já medem o centro de massa por quadro);
   - **sem a margem de 85%** no v2: com o teto longe do regime normal, a discordância float × double perto do limite fica rara;
   - o `kGpuSpeedMargin` (`gpu_eval.cu:49,93`) continua só no Legacy.
6. **Registro:** `speedRule`, teto e janela no `config.txt`.

### 4.2 Opcional, para sensibilidade (não bloqueia)

- `WorldParams::wallFrictionScale` (padrão 1,0, bit a bit igual ao atual), que multiplica μs e μk só no ramo da parede (`soft_body.cpp:582`, `physics_gpu.cuh:277`).
- Serve para medir se a calibração muda com μ de parede = 0,5, e para responder a um revisor.

### 4.3 Testes que provam a correção (todos no `genese-tests` ou em script versionado)

1. **Identidade:** com `speedRule = Legacy`, a planície e a pista ficam bit a bit iguais:
   - o portão de 40 gerações na GPU contra `runs/bin_fase3`;
   - os hashes do `genese-detcheck`;
   - `tests/determinism_wasm.sh` (o detector está em `evaluate.cpp`, que o site usa).
2. **Energia passiva** (transformar o meu `passive.cpp` em teste):
   - corpos: lagarta, quadrúpede, bloco e 2 campeões; músculos desligados; 4 m/s contra degrau de 2 e 8 cm, cerca de 10 cm, parede de 1 m e chão plano;
   - critério: a soma dos ganhos quadro a quadro de E = cinética + elástica + potencial fica ≤ 0,1% de E₀, e **não maior que o controle plano + 1 J**;
   - em CPU e em GPU double.
3. **Balanço ativo:**
   - E − E₀ − W_líquido ≤ 0,5% de max(E), por 20 s, nos corpos da calibração;
   - na planície e em 3 obstáculos, com o trabalho líquido exato (fórmula da §3.2b, acumulada só no teste, para não mudar o binário de produção).
4. **Falsos positivos eliminados:**
   - com o v2, E2_lim_s6 (rotação 3, degrau de 2 cm, k = 0) e E2_puro_s6 (rotação 0, degrau de 5 cm, k = 0) ficam **válidos**;
   - as notas ficam iguais às desta auditoria com o limite desligado: **30,516** e **31,353** m.
5. **Verdadeiros positivos mantidos:** uma configuração instável de propósito (por exemplo, `substeps = 5` ou `stiffRigid × 100`) **continua** invalidada pelo v2; um corpo artificialmente impulsionado (`addVelocity` de 8 m/s em x, só no teste) dispara o detector do centro de massa.
6. **Medição para fixar os números:**
   - nos 8 campeões e nas rotações da calibração, distribuição na planície e no terreno de: pico de ponto, quadros acima de 25 m/s e velocidade do centro de massa em janelas de 0,5 s;
   - os limiares de 60 m/s e 5 m/s são confirmados ou ajustados **antes** da recalibração e registrados no DIARIO.
7. **Coerência CPU × GPU:**
   - em double, bit a bit no banco de pistas;
   - em float, a concordância de validade ≥ 99% nas simulações da recalibração, com as discordâncias registradas.

**Custo estimado:** ~1 dia de código e testes [INFERÊNCIA].

---

## 5. Pergunta 3: a calibração vale?

**Não. A `calibratedTrackSpec()` precisa ser refeita.** Motivos, do mais grave ao menos grave:

1. **O critério à risca mede o detector.** Os tamanhos em que a mediana cai coincidem com os de invalidação em massa:
   - no degrau de 8 cm, a mediana de inválidas é **100%** e a de passagem é 0%; no de 10 cm, a passagem volta a 60%;
   - na cerca de 10 cm, 50% de inválidas [VERIFICADO: `analysis/trackcal.py` sobre `cal_obst.csv`].

   As faixas "degrau 5,6–7,7 cm" e "cerca 5,6–9,4 cm" saem daí.
2. **A curva "só entre as válidas" também é enviesada.** Ela condiciona num efeito do próprio corpo: os corpos sem nenhuma simulação válida num tamanho saem da mediana, que muda de composição de um tamanho para outro (viés de sobrevivente). Não serve como alternativa.
3. **As réplicas não são réplicas.** Em **172 de 192** células corpo × tamanho dos 8 campeões (90%), o "passou" é idêntico nas 5 perturbações; em 155 de 192, a validade também [VERIFICADO: contagem em `cal_obst.csv`].
   - A perturbação de frequência de 1e-9 a 1e-8 não cresce o bastante até o 1º contato (t ≈ 1,2 a 1,7 s; com λ ≈ 1,8/s, cresce ~10×) [INFERÊNCIA a partir do DIARIO de 19/11].
   - O n efetivo é de 8 corpos, e a mediana de 8 números quase binários só toma os valores 0, 50 ou 100%.
4. **Curvas não monótonas** (E2_puro_s6 no degrau: 100/0/0/100/0%): é a consequência de 1 e 3.
5. **Início plano de 1,0 m medido e 1,5 m usado** [VERIFICADO: `apps/trackcal/main.cpp:272` usa `makeSingleObstacle(ts.kind, size)` com o `TrackSpec()` padrão, `startFlat = 1.0`]. O comentário do cabeçalho (linha 12) diz "a 1,5 m", o que está errado.
   - O corpo (~1 m de comprimento, frente em x ≈ 0,5) chega ao obstáculo logo depois da rampa do músculo, ainda sem a marcha formada.
6. **8 corpos de um só tipo** (campeões da planície, 2 por braço do E2) é pouco para fixar a dificuldade de uma campanha de 12 rodadas.

### Como refazer (depois do detector v2)

- **Réplica = a fase do contato,** e não a frequência: o obstáculo em `startFlat ∈ {1,5; 1,65; 1,8; 1,95; 2,1}` m. Com cerca de 1 passada (~0,75 m a 1,5 m/s e 2 Hz [INFERÊNCIA]), isso varre a fase da marcha no 1º contato. É uma fonte de variação física e real.
- **Corpos:** ≥ 20, com os 5 melhores de silhuetas distintas de 4 rodadas da LG ou do RE e as 8 do E2. Incluir 2 do SH_f8, se houver. Lagarta e quadrúpede só no gráfico.
- **Curva:**
  - a **média** entre corpos da taxa de cada corpo, com IC de 95% por *bootstrap* sobre os corpos (2.000 reamostragens);
  - mínimo = cruzamento de 80%, máximo = cruzamento de 10%;
  - registrar os cruzamentos com IC.

  Troco a mediana, que eu mesmo recomendei em 22/11, pela média: com corpos quase tudo-ou-nada, a mediana é degenerada.
- **Duração:** 20 s (fidelidade). **Custo:** 20 corpos × 24 tamanhos × 5 fases = 2.400 simulações ≈ 2,5 h com 1 thread ociosa (3,9 s por simulação [VERIFICADO: DIARIO, 19/11]), ~1 h com 3 threads.
- **Sensibilidade:** repetir só o degrau e a cerca com `wallFrictionScale = 0,5`. Se as faixas mudarem mais que o IC, registrar e decidir com o Felipe.
- **Também:** as tabelas novas, os gráficos com IC e uma linha "tamanhos usados na pista" no DIARIO **antes** de qualquer rodada.

---

## 6. Pergunta 4: revisão da etapa 3 (`fdde897`)

O que está certo [VERIFICADO no diff]:
- PCG32 dedicado e semente pura (`trackSeedForGeneration`);
- faixas de sementes disjuntas por construção (nibble alto);
- pais reavaliados com a frequência exata;
- `bornGen` e `n_eval`;
- a validação com cache por id;
- o `config.txt` com 17 dígitos;
- os testes com avaliador de mentira;
- o portão de identidade de 40 gerações.

### E3-1 (ALTO, desenho): o choque de pista da geração não se cancela entre filho e pai

- **O que é:**
  - Nota do filho = nota na pista g (`neat.cpp:604–606`).
  - Nota do pai = média das pistas de `bornGen..g` (`neat.cpp:706–710`).
  - O Pareto compara as duas (`objOf`, `neat.cpp:619–620`).
- **O modelo:** nota = habilidade_i + d_g + ruído. Então filho − pai = (a_k − a_p) + d_g·(1 − 1/n) − (média dos d das outras pistas do pai)·(n−1)/n.
  - Para pais velhos, o efeito da pista da geração entra **quase inteiro** na diferença.
  - Os números aleatórios comuns só reduzem a variância da comparação entre indivíduos com o **mesmo histórico** de pistas (filho × filho), e não entre filho e pai [INFERÊNCIA: álgebra acima].
- **Com buracos de 1 m** (quem cai fica no fundo), d_g deve ser grande. Uma pista com buraco cedo derruba todo mundo [INFERÊNCIA; medir: E-0 abaixo].
- **Impacto:** a renovação da população passa a seguir a sorte da pista. A comparação TR × controle fica confundida com essa "estrutura de ruído", que não existe na planície. Pode anular o sinal do experimento.
- **Mea culpa:** a minha revisão de 22/11 (§D) aprovou K = 1 e M = ∞ com o argumento dos números comuns. O argumento estava incompleto.
- **Correção (recomendada): nota normalizada pela geração.**
  - Em cada geração, para todos os simulados na pista g (filhos, imigrantes, síntese, genocídio, pais reavaliados): p_ig = percentil da nota (empates na média).
  - O `sumFit` acumula p_ig. O objetivo do Pareto é a média dos percentis.
  - A nota bruta continua guardada à parte, para o log.
  - Alternativa aditiva: nota − mediana_g. É mais informativa, mas instável quando a mediana é ~0 numa pista dura.
  - Escolher **antes** de lançar e registrar.
- **Teste:** avaliador de mentira com nota = a_i + d_g, com d_g sorteado grande (±10). A sequência de populações (ids) tem de ser **idêntica** à de d_g ≡ 0. Hoje esse teste falharia [INFERÊNCIA].
- **Alternativa sem normalização** (estilo do protocolo atribuído a Pigozzi 2022: pista sorteada **por indivíduo**): o choque vira ruído independente, sem viés filho × pai, mas perde os números comuns. Não conferi como Pigozzi compara os retidos [NÃO VERIFICADO].
- **E-0, a medição que decide o tamanho do problema:**
  - 10 corpos × as 20 pistas do banco de teste (200 simulações, ~15 min de CPU com 3 threads);
  - decomposição de variância nota ~ corpo + pista;
  - se a variância da pista for ≥ 25% da do corpo, a normalização é obrigatória; se for < 5%, opcional.

  Eu a implementaria de qualquer forma, porque é barata.

### E3-2 (MÉDIO): inválido ao nascer = morte definitiva; inválido depois = só um zero na média

- **O que é:**
  - `if (!p.valid) continue;` (`neat.cpp:694`): o inválido na 1ª pista nunca é reavaliado, e o `objOf` dá −1 para sempre (`:620`).
  - Um válido ao nascer que fica inválido numa reavaliação só soma 0 (`:708`) e continua concorrendo.
- **Por que importa:** na planície, a invalidade era uma propriedade do corpo (determinística). No terreno, é um evento da pista: com o detector atual, ~1/3 dos filhos morre por sorteio.
- **Correção:** com `--track-per-gen`, invalidade **por simulação** = nota 0 naquela pista (o percentil mais baixo), e o indivíduo continua reavaliado. NaN, explosão e volume invertido no v2 podem continuar marcando o indivíduo como inválido de vez, porque são falhas de verdade.
- **Teste:** avaliador de mentira em que o indivíduo X é inválido só na pista da geração 0. Ele tem de ser reavaliado na 1 e ficar com média = (0 + nota₁)/2.

### E3-3 (MÉDIO): o recorde é o máximo de muitas médias de 3 pistas, em float

- **O que é:** cada novo topo é validado nas **mesmas 3 pistas** (`validationTrackSeed(j)`, iguais em todas as rodadas), pela GPU em float (`neat.cpp:763–783`, `validateOnTracks`). O recorde só sobe se superar o máximo anterior.
- Com centenas de candidatos validados nas mesmas 3 pistas, o recorde é um **máximo de estimativas ruidosas** (maldição do vencedor), ajustado a essas 3 pistas. Ele dispara o genocídio (paciência de 50) e a mutação variável.
- **Impacto:** o recorde e o `bestEver_` **não** podem ser relatados como desempenho. Só o banco de teste, em CPU double, vale (etapa 4). O ritmo do genocídio fica mais nervoso, mas da mesma forma em TR e em TR0.
- **Recomendações:**
  - 5 pistas de validação em vez de 3: o custo só aparece quando há um topo novo;
  - registrar quantas validações houve por rodada;
  - na análise, escolher o "campeão" pelo banco de teste, nunca pelo recorde.

### E3-4 (MÉDIO): o portão não cobre o modo pista em CPU × GPU, nem a reprodução da nota

- Os testes cobrem 1 thread = 4 threads na CPU e um avaliador de mentira. Falta:
  - (i) reproduzir, **na CPU em double**, a nota acumulada de 3 indivíduos de uma rodada curta na GPU, a partir do `config.txt` + `log.csv` (`track_seed`) + `bornGen`. É a promessa "nota recalculável" do plano;
  - (ii) GPU double = CPU double numa rodada de 3 gerações com a opção ligada.
- Isso é parte da etapa 4, mas deve ser feito antes da campanha.

### E3-5 (MÉDIO, inferência causal): o RE_lim não é o controle do terreno; o teste de equivalência não poderia passar

Diferenças **de desenho** entre o modo pista com chão plano e a planície com reavaliação, além da perturbação:

| # | diferença | evidência |
|---|---|---|
| 1 | nota = avanço em +x (pista) × deslocamento em qualquer direção (planície) | [VERIFICADO: `evaluate.cpp:137–144`] |
| 2 | limite de velocidade na GPU: 25 m/s com terreno × 21,25 m/s na planície | [VERIFICADO: `gpu_eval.cu:49,93`] |
| 3 | fonte de variação: pista comum à geração (choque comum, E3-1) × perturbação de frequência individual | [VERIFICADO: `neat.cpp:695–699`] |
| 4 | recorde: 3 pistas de validação, sem `--robust-record` × recorde robusto K = 3 na CPU (RE: `robustRecordK=3`) | [VERIFICADO: `runs/RE_lim_s12/config.txt`; `neat.cpp`, construtor] |
| 5 | buracos de 5 cm no mínimo mesmo com `holeMin = 0` (`cellsFor` devolve ≥ 1): `--track-set` não gera pista plana | [VERIFICADO: `terrain.cpp:31–33`] |

- **Consequência:** comparar TR com RE mistura 4 fatores com o obstáculo.
- **Correção:** um braço **TR0**, com `--track-spec flat` (treino e validação com `makeFlat`, ~10 linhas) e todo o resto igual. É o controle que isola só os obstáculos.
- **Teste de equivalência possível:** TR0 com a fonte de variação desligada não tem par exato na planície (diferenças 1 e 2). O teste útil passa a ser "TR0 em CPU = TR0 em GPU double, 3 gerações".

### E3-6 (BAIXO): o replay mostra uma pista e uma distância de outra

- O replay do melhor usa a pista da geração atual (`main.cpp:409–411`). O subtítulo usa `b.metrics.fitness`, a distância da 1ª avaliação, na pista de **nascimento** (`main.cpp:408`).
- Na apresentação, o número não bate com o vídeo. Corrigir: simular, gravar e usar a nota da própria gravação.

### E3-7 (BAIXO): as colunas `best` e `best_distance` do log ficam enganosas no modo pista

- O `best` da geração tende a ser um recém-nascido com 1 avaliação numa pista fácil, e o `best_distance` é a pista de nascimento. Com a normalização (E3-1), `best` vira percentil.
- Documentar no cabeçalho do `log.csv` e no DIARIO; os gráficos devem usar a validação e o teste.

---

## 7. Pergunta 5: antes de gastar GPU

### 7.1 Lista de verificação, em ordem (nada de GPU de campanha antes do item 9)

1. Detector v2 em CPU, GPU e WASM, com os testes 4.3.1 a 4.3.7. A medição 4.3.6 fixa 60 m/s e 5 m/s.
2. E3-1 (normalização por percentil, com o teste de invariância), E3-2 (invalidade por pista) e `--track-spec flat` (E3-5).
3. Recalibração (§5) com o v2, `startFlat` de 1,5 a 2,1 m, ≥ 20 corpos, média com IC. A nova `calibratedTrackSpec()` vai para o DIARIO com as tabelas.
4. E-0: decomposição de variância pista × corpo no banco de 20 pistas (decide se K = 1 basta com a normalização).
5. Etapa 4:
   - `genese-gpu-check --track-seeds`;
   - banco de 20 pistas `testTrackSeed`;
   - `confirmar_cpu.py --tracks`;
   - CPU double = GPU double em todo o banco;
   - concordância de validade float × double ≥ 99%;
   - razão de generalização.
6. E3-4 (nota recalculável a partir do `config.txt`, em CPU double).
7. Portão de identidade de 40 gerações com tudo desligado, mais `tests/determinism_wasm.sh` (que o Coder **não** rodou depois destes commits [VERIFICADO: relatório do Coder, item 6]).
8. Piloto de 1 semente TR, 30 gerações na GPU:
   - medir simulações por segundo (o teste curto deu 50 a 70 s por geração com a máquina disputada; a estimativa de 1,6 por segundo é do E2, na planície [NÃO VERIFICADO para pista]);
   - medir a taxa de inválidas (alvo < 2%) e a de picos;
   - conferir os arquivos.
9. Régua (abaixo), aprovada pelo Felipe, no DIARIO, **com commit**.

### 7.2 Régua do experimento "o terreno muda a forma?" (RASCUNHO: depende dos itens 1 a 4)

- **Pergunta:** treinar em pista com obstáculos (cego, controle de nível 1) produz corpos mais "ramificados" (pernas, protuberâncias) que treinar na mesma máquina com pista plana?
- **Braços:**
  - **TR:** a configuração da LG_lim (AFPO + proteção, operadores do professor), sem queda radial, mais `--track-per-gen 1 --track-spec calibrated-v2`, o detector v2, a normalização por percentil e 5 pistas de validação;
  - **TR0:** idêntico, com `--track-spec flat`.
- **Sementes:** 12 a 17 nos dois braços (n = 6 × 6).
  - O menor p exato bilateral do Mann-Whitney com 6 × 6 é 2/924 ≈ 0,002, então o teste tem resolução.
  - A potência para efeitos moderados é baixa [INFERÊNCIA]; dizer isso de antemão.
- **Orçamento:** ~52 simulações por geração (25 filhos + 1 imigrante + 1 síntese + até 25 reavaliações).
  - B = 13.000 simulações (~250 gerações); 2B = 26.000 (~500 gerações; `--gens 520`).
  - Comparação primária em **2B**, porque a forma muda devagar (Cheney 2013 viu formas "animais" perto de 1.000 gerações, segundo o DIARIO [NÃO VERIFICADO por mim]).
  - Custo: 12 × 26 mil = 312 mil simulações, ~54 h de GPU a 1,6 por segundo [INFERÊNCIA; refazer a conta com o piloto].
  - Se o calendário não permitir, a primária vai para B e o TR segue até 2B só como descrição. Decidir antes.
- **Verificação de manipulação (precisa valer antes de ler a primária):** o melhor de cada TR, no banco de 20 pistas inéditas (CPU double), supera o melhor do TR0 da mesma semente. Teste de Wilcoxon pareado por semente, unilateral, α = 0,05.
  - Se falhar, o treino em terreno não funcionou, e a primária não é interpretada como "efeito do terreno".
- **PRIMÁRIA:** ramificação (1 − V/V_casco).
  - **Unidade = a rodada:** a mediana dos 5 melhores corpos de silhuetas distintas na população de g_2B.
  - Ranqueamento: TR pela média no banco de 20 pistas inéditas; TR0 pela média em 20 "pistas" planas com 20 fases de início. Dois estágios: K = 1 em todas as silhuetas, depois as 20 nas 15 melhores; CPU double.
  - Mann-Whitney exato bilateral entre as 6 medianas de cada braço, α = 0,05; Hodges-Lehmann com IC de 95%.
  - **Não** juntar 5 × 6 = 30 corpos como se fossem independentes (pseudo-replicação).
- **SECUNDÁRIAS** (mesma unidade, sem correção, como exploratórias):
  - pés no chão;
  - altura ÷ comprimento;
  - nº de famílias de silhuetas;
  - nota cega "parece bicho?" (protocolo do SH_f8);
  - matriz 2 × 2 de especialização (TR na pista plana, TR0 no banco de obstáculos);
  - razão de generalização (banco ÷ treino);
  - `spikeFrames` médio (o TR seleciona menos vibração?).
- **DESCRITIVAS:** obstáculos vencidos e o maior degrau e a maior cerca vencidos no banco; o "até onde" do TR; o RE_lim como 3º braço descritivo, com as 5 diferenças da E3-5 listadas.
- **Leitura declarada antes:**
  - (a) manipulação ok e ramificação TR > TR0 (p < 0,05) → o terreno muda a forma nesta grade e neste controle;
  - (b) manipulação ok e sem diferença → o terreno não basta para criar membros com o controle cego. Isso aponta para os sentidos (o artigo) e/ou para a representação. "Não significativo" ≠ "sem efeito": relatar o IC;
  - (c) manipulação falhou → rever a dificuldade da pista ou o protocolo; nada se conclui sobre a forma;
  - (d) TR < TR0 → o terreno favorece corpos compactos e baixos (resultado também publicável).

---

## 8. Economias indevidas

| item | por que é indevida | sugestão |
|---|---|---|
| 5 réplicas por perturbação de frequência de 1e-8 | 90% idênticas: na prática, 1 réplica | 5 fases de contato (`startFlat` de 1,5 a 2,1 m) |
| 8 corpos na calibração | mediana degenerada com respostas binárias | ≥ 20 corpos, média com IC |
| controle "de graça" (RE_lim) | 5 diferenças de desenho além do obstáculo | braço TR0 (+~27 h de GPU) |
| detector de 25 m/s herdado sem medição | o comentário diz 10 m/s, e o medido é 15 a 19 | medir as distribuições (4.3.6) e fixar limiares com base |
| 3 pistas de validação | o recorde se ajusta a 3 pistas | 5 (custo só em topo novo) |

**Economias sensatas:**
- K = 1 pista por geração, **com** normalização: a média acumulada dos pais faz o papel de K maior;
- calibração e diagnóstico em CPU;
- não mexer na física de contato;
- não implementar amortecimento interno agora (ver P3).

---

## 9. O que está bem feito

- **Nenhuma mudança silenciosa na física,** e o achado dos 33% foi publicado com as duas curvas [VERIFICADO: DIARIO de 23/11].
- **O teste de abuso da parede** conferiu o critério quadro a quadro e mostrou que "pendurado" era pulo [VERIFICADO: relatório do Coder, item 6; DIARIO].
- **Portão de identidade de 40 gerações** na GPU: `log`, `lineage`, `audit`, populações byte a byte [VERIFICADO: relatório; não reexecutei].
- **Sementes de pista:** PCG32 dedicado, função pura, faixas disjuntas por construção, `track_seed` no log e `TrackSpec` com 17 dígitos no `config.txt` [VERIFICADO: `neat.hpp`, diff].
- **Validação com cache por id,** fora de `evaluations` (o orçamento fica comparável entre braços) [VERIFICADO: `neat.cpp:763–783`].
- **O contato do terreno na GPU** é uma cópia fiel, com folga para o float justificada por medição (413 erros em 200 mil com 1e-7) [VERIFICADO: `physics_gpu.cuh:207–219`; DIARIO de 12/11].
- **A rotação da calibração foi escolhida na planície,** como pedido [VERIFICADO: `apps/trackcal/main.cpp:194–245`].

---

## 10. Conclusões do DIARIO que não se sustentam ou precisam de ressalva

1. **"É uma energia elástica liberada depois que o corpo ficou preso na parede"** (DIARIO de 23/11, item 1): **parcial.** O contato não cria energia (teste passivo). No lim_s6 de 2 cm, o ponto que dispara nunca tocou a parede.
2. **"Hipótese testada: o atrito estático de parede… E2_puro_s6 passa a ser válido"**: tirar o atrito muda a trajetória caótica, e isso não isola a causa. No degrau de 8 cm o pico **aumentou** sem o atrito (28,3 → 30,2 m/s) [VERIFICADO].
3. **"É pressão contra corpos 'violentos', e não contra corpos que não sobem"** (DIARIO, entrada da etapa 3): **não se sustenta.** Os invalidados subiriam e andariam ~30 m. É pressão contra corpos que **vibram**, por um falso positivo.
4. **Faixas da `TrackSpec` calibrada** ("degrau 5,6 → 7,7" etc.): medem o detector. Sem validade (§5).
5. **"Os dois números são verdadeiros e respondem perguntas diferentes"** (inválido = falha × condicional às válidas): a condicional tem viés de sobrevivente. Nenhuma das duas mede a dificuldade de escalada.
6. **`params.hpp:73`, "chicotes legítimos chegam a ~10 m/s"**: o medido é 15 a 19 m/s na planície.
7. **O cabeçalho do `genese-trackcal`** ("a 1,5 m da largada") contradiz o código (1,0 m).
8. **Minha revisão de 22/11, §D** ("os números aleatórios comuns valem dentro da geração, que é onde a seleção compara"): incompleta. A seleção compara filhos com pais de histórico diferente (E3-1).

---

## 11. Perguntas abertas

1. **Felipe:** aceita o braço TR0 (+~27 h de GPU) para ter um controle limpo? Sem ele, o resultado principal do terreno fica aberto à objeção "foi a direção +x, ou o limite de velocidade, ou o ruído da pista".
2. **Felipe:** o detector v2 passa a ser o padrão das rodadas novas, também na planície? Se sim, as rodadas antigas (E2, LG, RE) ficam como "v1" e o artigo diz isso. Na planície, o efeito deve ser pequeno: nota exatamente 0 em 0,45 a 2,2% dos nascimentos do RE (0,25 a 0,93% depois da geração 100) [VERIFICADO: `lineage.csv`; é um limite superior das inválidas, pois nota 0 também pode ser corpo parado].
3. **Amortecimento interno:**
   - a vibração de 15 a 19 m/s na planície é do modelo, não do solver (não muda com 80 ou 160 sub-passos);
   - um revisor de ALife pode perguntar se as marchas exploram vibração sem amortecimento;
   - se a ideia é um artigo, vale um estudo de sensibilidade (amortecimento por mola, tipo Rayleigh, numa reavaliação dos campeões), ou fica como limitação declarada?

   Minha recomendação: **limitação + medição** agora, e física v2 só se o artigo exigir.
4. **Percentil ou diferença para a mediana** na normalização (E3-1)? Recomendo o percentil (robusto a pistas em que quase todos caem).
5. **Comparação em B ou em 2B,** dado o calendário (fase 4 do site a partir de 25/11)?
6. **Buracos de 1 m** (quem cai fica no fundo) são o "perigo" desejado, ou um corte duro demais, que aumenta a variância da pista (E3-1)? Uma alternativa é fundo a 30 cm, que dá para sair escalando.
7. **Orquestrador:** o relatório do Coder diz "nenhuma mudança toca `live.cpp` nem a física" para justificar não refazer o WASM. Com o v2 em `evaluate.cpp`, o teste WASM passa a ser obrigatório.

---

## 12. Plano recomendado

| # | o quê | quem | custo | depende de |
|---|---|---|---|---|
| 1 | detector v2 (CPU, GPU, WASM) + testes 4.3 + medição dos limiares | Coder | ~1 dia | — |
| 2 | normalização por percentil, invalidade por pista, `--track-spec flat`, testes E3-1 e E3-2 | Coder | ~0,5 dia | — |
| 3 | recalibração (§5), DIARIO com tabelas e IC | Coder (CPU) | ~1 h de CPU com 3 threads + análise | 1 |
| 4 | E-0 (variância pista × corpo) | Coder (CPU) | ~15 min de CPU | 1, banco |
| 5 | etapa 4 + E3-4 | Coder | ~0,5 dia | 1, 2 |
| 6 | portão de identidade + WASM | Coder | ~1 h | 1, 2 |
| 7 | piloto de 30 gerações na GPU (throughput, inválidas, arquivos) | orquestrador | ~30 a 45 min de GPU | 1 a 6 |
| 8 | régua final no DIARIO + commit | Felipe aprova | — | 3, 4, 7 |
| 9 | campanha TR + TR0 | GPU | ~54 h (2B) ou ~40 h (B + TR até 2B) | 8 |

---

## Apêndice A. Reprodução dos diagnósticos (fora do repositório)

- **Pasta:** `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/auditor_terreno/`.
  - É uma cópia de `core/` com instrumentação em `soft_body.cpp`: atrito de parede ligável, contadores de contato, energia elástica, trabalho muscular líquido exato e o último sub-passo de parede por ponto. A física é idêntica quando `g_wallFric = 1`: a nota na planície do lim_s6 (rotação 3) deu 34,924, igual a `cal_rot.csv`.
  - Compilação com as flags do projeto (`-O2 -fno-fast-math -ffp-contract=off`).
- **`diag <pop> <id> <rot> <tipo|-1> <tamanho> <k> <sub> <it> <atrito_parede> <amort> <T> <verbose>`:**
  - é a avaliação de produção com `maxSpeed = 1e9`;
  - imprime o pico, o instante em que cruza 25 m/s, o balanço de energia, a validade e a nota;
  - com `verbose = -1`, imprime o ponto que passa de 20 m/s e os sub-passos desde o último contato e desde o último atrito estático de parede.
- **`passive <pop> <id> <rot> <tipo> <tamanho> <v0> <sub> <it> <atrito_parede> <amort>`:** músculos desligados, 0,5 s de assentamento, impulso de v0 em +x e 3 s; imprime os ganhos de energia por quadro.
- **Casos usados:**
  - `runs/E2_lim_s6/population_g470.jsonl` id 12633, rotação 3;
  - `runs/E2_puro_s6/population.jsonl` id 12875, rotação 0.
- **Custo total:** ~12 min de CPU, 1 thread, `nice` 10.
