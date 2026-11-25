# Auditoria do terreno, parte 2: números do Coder, sentido da marcha e régua final (O Auditor, 2026-11-25)

> Escopo:
> - o relatório `docs/RELATORIO_CODER_TERRENO_ITENS3_4_8_2026-11-24.md`;
> - os commits b4ec94e, daec60b, ff93e1b, cf64e57 e cd8227d;
> - a entrada do DIARIO de 24/11;
> - as decisões de `docs/RELATORIO_RE_SH_2026-11-24.md` §0.
>
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
>
> Não alterei código nem documentos existentes e não lancei rodadas. Fiz só três coisas:
> 1. rodei de novo a análise da recalibração (`analysis/trackcal2.py`, sem simular nada);
> 2. reconstruí as pistas do banco para ver **onde** os corpos param;
> 3. rodei 4 simulações de 20 s na CPU (1 thread, `nice`) para examinar o "voxel invertido".

---

## 0. Decisões, em poucas linhas

1. **TrackSpec final: aprovada como está, com duas ressalvas no registro.**
   - Conferi todos os números ao rodar a análise de novo.
   - O máximo da lombada (24 cm) é um valor **censurado**: a curva não cai abaixo de 19%. Escrever "≥ 24 cm" e não "24 cm".
   - Na prática, isso quase não pesa: nas distâncias que os corpos alcançam, a pista sorteia lombadas de até ~10 cm (§2.1).
2. **Teto de explosão: fica em 100 m/s.**
   - Os dados não distinguem 100 de 120.
   - O piloto rodou com 100 e o valor está gravado.
   - O argumento do "tunelamento a 120 m/s" do Coder está errado (§2.2), e não favorece nenhum dos dois.
3. **E-0: os números estão certos, e a conclusão também** (manter a normalização ligada).
   - Ressalva: o resíduo de 78% inclui a **interação corpo × pista**, que é justamente o que o terreno deveria selecionar.
   - Achado novo, ao cruzar o E-0 com as pistas do banco: os campeões da planície vencem **1 obstáculo** (mediana; a média é 2,0), e **32%** das corridas param num buraco.
   - Ou seja, a pista de 40 m com a rampa de dificuldade funciona, na prática, como os **primeiros 2 a 5 m**. Não é um defeito, mas precisa ser declarado (§2.3).
4. **Piloto: velocidade e taxa de inválidas conferem** (1,81 simulações/s; 1,6% de inválidas, 0,6% da geração 10 em diante).
   - Em 30 gerações, porém, a média bruta do melhor **não sobe** (2,0 a 3,3 m, sem tendência). Na planície, a LG_lim já estava em 10 a 13 m na geração 29 [VERIFICADO: `log.csv`].
   - Antes dos ~50 h de GPU: um **piloto de ida-ou-não** de 100 gerações (TR e TR0, semente 11, ~3 h), com critério declarado agora (§4.3).
5. **Sentido da marcha (id 623): decisão = pista espelhada e nota |dx|.**
   - A pista fica simétrica em torno da largada, H(x) = H(−x), com os mesmos obstáculos dos dois lados, e a nota passa a ser |dx|. Vale para TR, TR0, o banco e a validação.
   - Isso tira o problema pela raiz: o sinal decidido pelo arredondamento deixa de transformar 2 m em 0.
   - **Não** valido o recorde em CPU double: custaria +25 a 30% de tempo e não corrige a seleção.
   - O Coder implementa a opção `trackMirror` (padrão ligado no modo pista, gravada no `config.txt`) e os testes da §3.2.
6. **Sensibilidade ao atrito de parede (μ 0,5): não bloqueia.**
   - O que falta é a opção `wallFrictionScale` (ainda não existe no código [VERIFICADO: grep]), com padrão 1,0 bit a bit igual.
   - Ela entra como **checagem de robustez pré-registrada depois da campanha**: os campeões TR no banco com μ de parede = 0,5 (§5).
7. **Régua final (§6): TR × TR0.**
   - Sementes 12 a 17; 2B = 26.000 simulações por rodada (`--gens 540`); pares rodando 2 a 2.
   - **~50 h de GPU na GTX 1050.** Cabe se lançar até 27/11 às 12:00; senão, a primária vai para B, numa regra declarada antes.
   - Com a RTX 4070 Super: **10 sementes por braço**, tudo na mesma máquina.
   - Primária: ramificação por rodada, Mann-Whitney exato.
   - Pré-condição: verificação de manipulação (o TR tem de vencer o TR0 no banco).

---

## 1. Em linguagem simples (para o Felipe)

- **A calibração nova é boa.** Agora ela mede o que os bichos conseguem fazer, e não o juiz. Mas a pista ficou difícil: um campeão da planície passa, em média, de um ou dois obstáculos e para, quase sempre num buraco.
  - É uma pressão forte para mudar o corpo, o que é bom para a pergunta.
  - O preço é que a nota vira um pouco "loteria". Por isso a média ao longo das gerações e a normalização (posição no ranking da pista) continuam ligadas.
- **O caso do bicho 623.** Alguns bichos andam igualmente bem para a frente e para trás. Para eles, quem decide o sentido é um arredondamento minúsculo: a placa de vídeo (contas em float) e o processador (contas em double) escolhem lados opostos. Como a pista só contava a ida para +x, o mesmo bicho valia 2 m na placa de vídeo e 0 no processador.
  - **Solução:** a pista vira um espelho, com os mesmos obstáculos dos dois lados, e vale a distância andada para qualquer um dos lados. Assim o arredondamento deixa de importar.
- **O atrito da parede não impede a campanha.** Depois dela, testamos os campeões com a parede mais lisa para ver se eles dependem de "grudar" nela.
- **O experimento** compara a evolução na pista com obstáculos (TR) com a mesmíssima evolução numa pista lisa (TR0).
  - Ele custa ~50 h de placa de vídeo na sua máquina.
  - Antes disso, um teste de 3 h confirma que os bichos aprendem alguma coisa na pista. Se não aprenderem, não vale gastar as 50 h.
  - Com a RTX 4070 Super, faríamos 10 sementes por braço em vez de 6, e o resultado ficaria mais forte.

---

## 2. Revisão dos números e das escolhas

### 2.1 TrackSpec final

**Números:**
- Conferi as curvas, os IC e os cruzamentos ao rodar de novo `python3 analysis/trackcal2.py runs/trackcal/v2b/cal --ceiling 100`. Os números batem com o relatório e com o DIARIO [VERIFICADO].
- Degrau 7,8–27,9; cerca 7,0–27,7; buraco 28,8–59,3; lombada 5,2 a "não cruza".
- Simulações inválidas na calibração: 214 por "outro" (voxel invertido ou NaN) e 1 por explosão [VERIFICADO].

**O critério foi seguido à risca:** média entre corpos, IC por bootstrap, 5 fases de contato e `startFlat` de 1,5 a 2,1 m.
- As réplicas agora variam de verdade: 62% de células sem variação nas 5 fases, contra 90% antes.
- O n efetivo continua sendo de 22 corpos, e os IC são largos. Por exemplo, o mínimo do degrau vai de 6,3 a 11,1 cm. **Declarar os IC junto com os valores.**

**Lombada, máximo de 24 cm:** aceitável, mas como **censura**, e não como medida.
- O IC que o script imprime para esse cruzamento (21,6 a 24,0) vem só das reamostragens que cruzam. Esse IC não tem sentido e não deve ser citado [VERIFICADO: saída do script].
- **Peso prático pequeno** [INFERÊNCIA, conta do gerador em `terrain.cpp`]:
  - o tamanho sorteado é mín + (máx − mín)·dificuldade·U, com dificuldade = 0,2 + 0,8·(progresso);
  - a 5 m, a dificuldade vale ~0,27, e a lombada sorteada fica ≤ 10,3 cm com máx = 24, contra ≤ 11,4 cm com máx = 28.
- Sem medição nova, a escolha de 24 cm deixa a lombada um pouco **mais fácil**. Registrar "máximo ≥ 24 cm, censurado".

**Achado de desenho: a pista funciona como os primeiros metros.** Reconstruí as 20 pistas do banco (`makeTrack(semente, calibratedTrackSpec())`) e cruzei com `runs/trackcal/v2b/e0_banco.csv` (10 campeões da planície × 20 pistas). Para cada corrida, olhei o 1º obstáculo cujo fim o centro de massa **não** ultrapassou.

| onde parou | corridas (de 200) |
|---|---|
| buraco | 63 (32%) |
| cerca | 39 |
| lombadas | 39 |
| degrau de subida | 21 |
| degrau de descida | 9 |
| inválida | 28 (14%) |
| passou de 15 m | 1 |

- Obstáculos vencidos: mediana **1**, média 2,0, máximo 9. Nota mediana de 2,0 m, com p90 de 8,2 m [VERIFICADO: reconstrução no diretório temporário].
- **Leitura** [INFERÊNCIA]:
  - o critério "80% passam no mínimo" é **por obstáculo**, e a pista os encadeia a cada 0,8 a 1,5 m;
  - com ~75% de passagem por obstáculo, P(vencer 4) ≈ 0,3;
  - a rampa de 40 m quase nunca é alcançada: o que a evolução vê são tamanhos entre o mínimo e o mínimo + ~25% do intervalo, e o buraco de 1 m de fundo é a principal "morte".
- **Não é defeito, e não proponho mudar agora.** Mudar seria ajustar a pista depois de ver os dados, sem um alvo definido antes. O efeito vai declarado na régua:
  - a pressão é "vencer os primeiros obstáculos", e não "correr 40 m";
  - o risco de a verificação de manipulação falhar aumenta, e o piloto de ida-ou-não (§4.3) serve para isso.

### 2.2 Teto de explosão: 100 ou 120 m/s

- **Dados:** a maior velocidade de ponto entre as simulações válidas foi 83,5 m/s na calibração e 93,7 m/s no E-0. As explosões reais vão a ~1e27 ou a NaN [VERIFICADO: relatório; DIARIO de 24/11].
  - Nada válido apareceu entre 94 e 120 m/s, então **os dados não distinguem os dois valores**.
- **O argumento do Coder sobre tunelamento está errado** [VERIFICADO: `soft_body.cpp`, `solveTerrain`].
  - Para atravessar **cerca** em um sub-passo, o ponto precisaria cruzar a cerca inteira (≥ 2 células, 10 cm) e cair numa célula onde já está acima do chão. Isso exige > 10 cm por sub-passo, isto é, > **240 m/s**.
  - Em **degrau** não há tunelamento: o destino é a célula alta, e o laço da parede acha a parede.
  - Logo, nem 100 nem 120 se apoiam no tunelamento.
- **Decisão:** manter 100 m/s. Está pilotado, gravado e ambos são seguros. Corrigir a frase "limite físico de 120 m/s" no DIARIO para "o tunelamento por cerca exige > 240 m/s".

### 2.3 E-0 (variância pista × corpo)

- **Números** [VERIFICADO: `runs/trackcal/v2b/e0_resultado.txt`]:
  - σ²_corpo 2,21 (18%), σ²_pista 0,39 (3%), σ²_resíduo 9,45 (78%);
  - razão de 0,17, com IC de 0,07 a 3,42; inválidas 28 de 200;
  - confiabilidade de uma simulação: 2,21/(2,21+9,45) = 0,19 (conta conferida).
- **A conclusão está certa:** manter a normalização por percentil. Ela é barata, correta por construção e o IC não exclui um efeito de pista ≥ 25%.
- **Ressalvas:**
  1. Sem réplicas, o "resíduo" **mistura** a interação corpo × pista com o caos. Uma parte dele é sinal (um corpo é bom em buracos, outro em cercas). Não dá para separar com este desenho, e o texto não deve chamar os 78% de "ruído".
  2. O IC superior de 3,42 vem de reamostragens em que σ²_corpo fica perto de 0 (com só 10 corpos). É instável, não informativo e não deve ser citado sem essa explicação.
  3. A consequência para a régua está certa e é importante:
     - um filho é julgado com confiabilidade ~0,19, e um pai com n pistas com ~n·0,19/(1 + (n−1)·0,19);
     - na medição final, a média em 20 pistas do banco tem confiabilidade ≈ 20·2,21/(20·2,21 + 9,45) ≈ **0,82**, suficiente para ordenar os campeões [INFERÊNCIA: modelo aditivo].

### 2.4 Piloto `TR_piloto_s12`

**Conferi** [VERIFICADO: `runs/TR_piloto_s12/log.csv`]:
- 1.504 simulações em 829,1 s = 1,81 por segundo. É o tempo de relógio e já inclui as validações, que não entram na contagem;
- 50,1 simulações por geração;
- 24 inválidas (1,6%);
- 83 picos (5,5%).

**Notei:**
1. **A aprendizagem não aparece em 30 gerações.**
   - `best_raw_mean` oscila entre 1,5 e 4,2 m, sem tendência (geração 1: 4,17; geração 29: 2,63).
   - O recorde ficou parado em 2,33 m desde a geração 8, e essa validação foi puxada por uma pista de 5,27 m (maldição do vencedor) [VERIFICADO: `audit.csv`].
   - A mutação variável chegou ao teto (4,0) na geração 28.
   - É cedo para concluir, mas é o motivo do piloto de ida-ou-não.
2. **A atividade dos operadores é comparável à da planície.** Fração de gerações com a mutação variável no teto, até a geração 260:
   - LG_lim: 0,16 a 0,38;
   - RE_lim: 0,15 a 0,46;
   - piloto: 0,20 em 30 gerações.

   Genocídios: 0 a 2 por rodada [VERIFICADO: `log.csv`]. Não há assimetria alarmante, mas a régua manda reportar isso por braço.
3. **O "voxel invertido" é um detector legítimo, e no terreno ele seleciona.** Com o detector de volume desligado, dois casos da calibração (E2_atual_s7, degrau de 30 e de 20 cm):
   - um tinha volume **negativo** (−0,003: voxel virado do avesso, falha física real); a simulação continua estável e o corpo não passa de qualquer jeito;
   - o outro tinha 0,142 (no limite de 0,15) e a nota iria de 0 a 1,13 m, também sem passar [VERIFICADO: `vol.cpp`, no diretório temporário].
   - Não é um falso positivo grave como o de velocidade: ele não muda "passou ou não".
   - Mas ele é uma pressão **própria do terreno** ("não se deixe esmagar") e pode favorecer osso. A régua manda reportar a taxa de inválidas por motivo em cada braço.
4. **Viés pequeno do percentil a favor dos mais velhos** [INFERÊNCIA, BAIXO; `neat.cpp:750–766`].
   - O percentil de um pai em gerações antigas foi medido contra uma população mais fraca. Num regime que melhora, a média dele fica levemente inflada contra um filho de agora.
   - O AFPO (a idade como objetivo) compensa em parte. Não bloqueia. Fica registrado como limitação; uma janela M finita seria a correção, e não proponho agora.

### 2.5 Os demais commits (b4ec94e, daec60b, ff93e1b): o que conferi

O que conferi:
- **Detector V2:** os testes de falso e verdadeiro positivo reproduzem os meus números (30,516 e 31,353 m) [VERIFICADO: DIARIO].
- **Percentil:** conferi o código (`neat.cpp:157–163` e `:750–807`) e o teste de invariância com deslocamento de ±10 m.
- **Invalidez por pista:** está em `dead` contra `valid`, na linha `:738`.
- **TR0:** `trackFor`, com `makeFlat` (`neat.cpp:~148–154`).
- **Portão de identidade:** byte a byte, com os mesmos md5 de 23/11 [VERIFICADO: DIARIO].
- **WASM:** 10 de 10 casos idênticos [VERIFICADO: relatório; não reexecutei].

Um detalhe que melhora a régua (BAIXO): no TR0, as 5 "pistas de validação" são **idênticas** (todas planas). O recorde do TR0 é, então, uma única amostra repetida 5 vezes: ~4 simulações desperdiçadas por validação, ~5% da GPU.
- Não muda nada de essencial: o recorde só controla os operadores.
- Corrigir é opcional: por exemplo, no TR0, validar com 5 fases de início, deslocando o corpo em x, ou aceitar e registrar.

---

## 3. O sentido da marcha (id 623)

### 3.1 Diagnóstico

[VERIFICADO: `runs/TR_piloto_s12.confirmacao.txt`, `TR_piloto_s12.banco10.csv`; DIARIO de 24/11]
- Na CPU double, o id 623 recua desde o início: `maxcomx_cpu` = 0,532 m em todas as pistas, isto é, nunca avança.
- Na GPU float, ele avança.
- A física é a mesma bit a bit (GPU double = CPU double).

**O problema:** a nota da pista (`max(dx, 0)`, `evaluate.cpp:165`) transforma uma diferença de arredondamento numa diferença de **tudo ou nada**, para os corpos que andam para os dois lados.

**Consequências:**
- (i) a seleção na GPU premia o sentido que sai do arredondamento do float;
- (ii) na análise em CPU double, esses campeões valem 0. Isso enviesa a escolha dos "5 melhores" **contra** os corpos simétricos de frente e de trás, nos dois braços, e enviesa a verificação de manipulação.

**Frequência:** 1 de 10 genomas, e justamente o de maior nota de seleção. Pequena, mas não desprezível.

### 3.2 Decisão: pista espelhada e nota |dx|

As opções, avaliadas:

| opção | resolve a seleção? | resolve a análise? | custo | veredito |
|---|---|---|---|---|
| validar o recorde em CPU double | não (o recorde só controla os operadores) | não | +25 a 30% de tempo de relógio [INFERÊNCIA: ~0,6 validações por geração × 5 simulações × ~4 s ÷ 3 threads ≈ 4 a 8 s numa geração de 27,6 s] | **não** |
| orientação escolhida pelo próprio indivíduo (avaliar 2 rotações) | sim | sim | 2× a GPU | caro |
| \|dx\| sem espelhar | não: quem anda para −x pega o plano de trás | — | — | **não** |
| **pista espelhada, H(x) = H(−x), e \|dx\|** | **sim**: os dois sentidos enfrentam a mesma sequência de obstáculos | **sim** | ~0,5 dia de código, a mesma GPU | **sim** |
| aceitar e confirmar só no fim | não | não (o viés contra corpos simétricos fica) | 0 | **não** |

**O que o Coder implementa:**
1. **`TrackSpec::mirror` (gravado como `trackMirror=1` no `config.txt`; ausente = 0, para o piloto antigo continuar reproduzível).**
   - O perfil cobre [−(startFlat + length + 2), +(…)], com `x0` múltiplo exato de `cell`, de modo que a célula de índice simétrico tenha a mesma altura.
   - A parte negativa é a cópia espelhada da positiva.
   - A lista de obstáculos é duplicada com x negativo.
   - O trecho de trás (`behind`) deixa de existir.
   - Vale para treino, validação, o banco (`testTrackSeed`) e o `makeFlat` do TR0.
2. **Nota no modo pista com espelho:** nota = |dx| (deslocamento líquido em x).
   - `obstaclesPassed` e `maxComX` passam a valer para o lado do deslocamento líquido (`maxAbsComX`).
   - Na CPU, na GPU e no WASM.
3. **Ligado por padrão em `--track-per-gen`** (TR e TR0) e em `genese-gpu-check --bank`, `confirmar_cpu.py --tracks`, `genese-trackcal --phase bank`. Lido do `config.txt` pelo leitor único (`run_config.hpp`).
4. **Validação do recorde:** continua na GPU float. A coluna do `audit.csv` no modo pista passa a se chamar `notas_validacao`, e o `config.txt` registra `validationEvaluator=gpu-float`. O nome "notas_cpu" engana [VERIFICADO: relatório, item 1].

**Testes:**
1. **Simetria do perfil:** para todas as células, a altura no centro da célula i é igual à da célula espelhada, bit a bit, em 20 sementes. Os obstáculos espelhados também conferem.
2. **Nota pelos dois lados:** na pista plana espelhada, a lagarta na rotação 0 e na rotação 2 dá |dx| igual com tolerância relativa de 1e-6 (corpo não caótico). Num corpo que anda para −x, a nota é > 0.
3. **O caso 623:** nos 10 genomas do `TR_piloto_s12.banco10.csv`, no banco espelhado, nenhum par CPU double × GPU float com uma nota = 0 e a outra > 1 m. Hoje há 1 em 10 (o id 623).
4. **GPU double = CPU double** bit a bit em pistas espelhadas (`e34_verificacao.sh` numa rodada curta).
5. **Portão de identidade** (40 gerações, Legacy, com tudo desligado) e `determinism_wasm.sh` com um caso espelhado.
6. **Repetir o piloto curto** (30 gerações bastam para mecânica e custo, ou o piloto de 100 da §4.3, que já cobre isso) e o `confirmar_cpu.py --tracks`.

A calibração **não** precisa ser refeita: ela mediu um obstáculo de cada vez, na rotação de maior avanço em +x, e os obstáculos não mudam. O E-0 também vale para a leitura de variância.

---

## 4. Atrito de parede, ida-ou-não e o que falta

### 4.1 Atrito de parede (μ 0,5): não bloqueia

- **Por quê:**
  - o teste de abuso não mostrou escalada;
  - μ = 1 é plausível para gel em superfície dura;
  - o contato não cria energia (auditoria de 23/11).
- **O risco real:** os corpos TR podem aprender a subir **agarrando** a face vertical. A conclusão "o terreno cria pernas" viraria "cria garras". Isso continua sendo um efeito do terreno, mas muda a interpretação.
- **Isso se mede depois, nos campeões, sem refazer a campanha.**
- **O Coder implementa:** `WorldParams::wallFrictionScale` (padrão 1,0, bit a bit igual; multiplica μs e μk só no ramo da parede, `soft_body.cpp:593` e `physics_gpu.cuh:288`), mais `--wall-friction-scale` no `genese-gpu-check` e no `trackcal`.
  - **Teste:** com 1,0, a planície, a pista e os hashes ficam idênticos.
- **Pré-registro:** está na régua (§6, secundária S7).

### 4.2 O que falta antes de lançar (ordem)

1. Espelho + |dx| + `wallFrictionScale` + `notas_validacao` + os testes 3.2.1 a 3.2.5 + o teste do 4.1 (~0,5 a 1 dia).
2. O piloto de ida-ou-não (§4.3; ~3 h de GPU).
3. A régua (§6), aprovada pelo Felipe, copiada no DIARIO **com commit**, com a escolha 2B ou B e a máquina.
4. Executável congelado em `runs/bin_terreno/`, com o md5 registrado; fila com os pares TR/TR0 por semente, 2 simultâneas; vigia.

### 4.3 Piloto de ida-ou-não (declarado agora)

- **Rodadas:** TR e TR0, semente **11** (fora da amostra 12 a 17), 100 gerações, a configuração final da régua. Custo de ~2 × 100 × 50 ÷ 1,81 ≈ 1,5 h cada [INFERÊNCIA].
- **Critério de ida:** os 5 melhores de silhuetas distintas do TR na população da geração 100, ranqueados como na régua (em escala reduzida: K = 1 → 5 melhores → 10 pistas do banco, CPU double), têm média no banco **maior** que os 5 melhores da geração 10 do mesmo TR, medidos do mesmo jeito.
  - É o teste "aprende alguma coisa na pista", e não o resultado do experimento.
- **Se falhar:** **não lançar**. Rever a dificuldade com o Felipe (por exemplo, buraco não fatal com 30 cm de fundo, ou `easy` menor), com uma régua nova.
- **O que o piloto não decide:** nada sobre a forma. A comparação com o TR0 no piloto é só descritiva.

---

## 5. Custo, calendário e máquina

**Custo:**
- 12 rodadas × 540 gerações × ~50 simulações = 324 mil simulações ≈ **50 h** a 1,81 por segundo [INFERÊNCIA a partir do piloto, com a máquina livre].
- Com 2 rodadas simultâneas a vazão total pode não subir [NÃO VERIFICADO]. Medir na primeira hora e registrar.
- O ganho real das simultâneas é **equilibrar os braços no tempo**: se for preciso cortar, sobram pares completos.

**Análise na CPU:**
- 2 estágios: K = 1 em todas as silhuetas distintas das populações salvas até o corte, depois 15 × 20 pistas; e no TR0, 15 × K = 10.
- São ~8 a 9 mil simulações, ~3 h com 3 threads [INFERÊNCIA: ~400 silhuetas por rodada, 3,9 s por simulação].

**Calendário** [INFERÊNCIA]:

| data | etapa |
|---|---|
| 25 a 26/11 | código e testes (§4.2, item 1) |
| noite de 26/11 | piloto de ida-ou-não |
| 27/11 | régua com commit e lançamento |
| ~29/11 | fim da GPU |
| 30/11 a 1/12 | confirmação e análise |

- A fase 4 (site, README, vídeo) segue em paralelo: ela não usa GPU.
- **Regra declarada antes:** se o lançamento na GTX ficar para depois de 28/11 às 12:00, a primária vai para **B** (13.000 simulações, `--gens 270`, ~25 h). A escolha entra no DIARIO **antes** de lançar e não depende de nenhum dado do experimento.

**RTX 4070 Super** (~7 a 19× mais rápida [NÃO VERIFICADO: estimativa da pesquisa de nuvem]):
- se estiver disponível na hora de lançar: **10 sementes por braço (12 a 21)**, primária em 2B, ~540 mil simulações ≈ 4 a 12 h;
- **todas as rodadas dos dois braços na mesma máquina** (a igualdade bit a bit do float entre arquiteturas não foi verificada);
- na máquina nova: `e34_verificacao.sh` (GPU double = CPU double) e uma rodada de 5 gerações comparada consigo mesma (determinismo);
- o portão byte a byte contra o executável congelado da GTX **pode falhar por arquitetura**: não use esse teste lá, use os dois anteriores.

---

## 6. RÉGUA do experimento "o terreno muda a forma?" (para copiar no DIARIO)

> **Régua do experimento de terreno TR × TR0 (escrita ANTES de lançar; aprovada por: ____ em __/__)**
>
> **Pergunta.** Evoluir corpo e controle cego (nível 1) numa pista com obstáculos produz corpos mais ramificados (protuberâncias, pernas) que a mesma evolução numa pista plana?
>
> **Braços** (o mesmo executável congelado, `runs/bin_terreno/`, md5 no DIARIO):
> - **TR:** `--selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --track-spec calibrated --speed-rule v2` (teto de explosão de 100 m/s), espelho ligado (nota |dx|), normalização por percentil ligada, 5 pistas de validação, `--save-pop-at` a cada 10, sem queda radial, sem perturbação de frequência (RELATORIO_RE_SH §0).
> - **TR0:** idêntico, com `--track-spec flat`.
>
> **Sementes:** 12 a 17 (n = 6 por braço). Na RTX 4070 Super: 12 a 21 (n = 10), escolha registrada aqui antes do lançamento: ____.
>
> **Orçamento:**
> - B = 13.000 simulações, 2B = 26.000 (contando reavaliações; validações fora). `--gens 540`.
> - g_X = 1ª geração com `evaluations` ≥ X.
> - **Corte da primária: 2B.** Se o lançamento for depois de 28/11 às 12:00 na GTX 1050: B, com `--gens 270`. Registrar aqui antes: ____.
>
> **Execução:**
> - fila com os pares (TR_s, TR0_s) na ordem 12, 13, …, 2 simultâneas, todas na mesma máquina;
> - portão de identidade e `e34_verificacao.sh` antes;
> - sem parada antecipada por resultado.
>
> **Pré-condição, a verificação de manipulação (lida antes da primária):**
> - por semente, D_s = média, no banco de 20 pistas inéditas (`testTrackSeed`, espelhadas, CPU double, regra V2), dos 5 melhores do TR − a mesma medida dos 5 melhores do TR0;
> - Wilcoxon pareado exato, unilateral (TR > TR0), α = 0,05;
> - se falhar: leitura (c).
>
> **Seleção dos corpos medidos (por rodada):**
> - o conjunto é o de todas as silhuetas distintas das populações salvas até o corte;
> - **TR:** estágio 1 com K = 1 na pista 0 do banco → as 15 melhores → estágio 2 com as 20 pistas do banco → os **5 melhores de silhuetas distintas** pela média;
> - **TR0:** estágio 1 com K = 1 na pista plana → 15 → estágio 2 com K = 10 perturbações de frequência (S2-f) na pista plana espelhada → 5 melhores;
> - tudo em CPU double, regra V2.
>
> **PRIMÁRIA:**
> - ramificação = 1 − V/V_casco (`shape_metrics`, sem simulação);
> - **unidade = a rodada:** a mediana dos 5 corpos;
> - Mann-Whitney exato bilateral entre as medianas dos dois braços (6 × 6; menor p possível ≈ 0,002), α = 0,05; Hodges-Lehmann (TR − TR0) com IC de 95% por bootstrap; δ de Cliff;
> - **não** juntar os corpos como se fossem independentes.
>
> **SECUNDÁRIAS** (exploratórias, sem correção, rotuladas):
> - **S1:** pés no chão, medidos **na pista plana** para os dois braços (comparável), K = 10;
> - **S2:** altura ÷ comprimento;
> - **S3:** composição (nº de voxels, fração de músculo e de osso) e a energia de manutenção. Serve para interpretar: se a nota no TR é pouco discriminativa, o objetivo de energia do AFPO pesa mais, e uma diferença de forma pode vir daí, e não dos obstáculos;
> - **S4:** famílias de silhueta (r = 50) até o corte;
> - **S5:** nota cega "parece bicho?" (protocolo do SH_f8: 5 × 12 retratos embaralhados, dois avaliadores);
> - **S6:** matriz de especialização 2 × 2 (os 5 melhores de cada braço no banco de obstáculos e na pista plana, K = 10);
> - **S7, robustez ao atrito de parede:** a razão, para os 5 melhores do TR, entre a média no banco com `wallFrictionScale` = 0,5 e com 1,0. Mediana por braço descrita; se a razão mediana for < 0,5, declarar que a habilidade em obstáculos depende de "agarrar" a parede.
>
> **DESCRITIVAS:**
> - razão de generalização (banco ÷ treino);
> - obstáculos vencidos e o maior degrau e a maior cerca vencidos;
> - taxa de inválidas **por motivo** (voxel invertido, NaN, explosão, centro de massa) e de picos, por braço;
> - atividade dos operadores por braço (genocídios, fração de gerações com a mutação variável no teto);
> - em 2B, o "até onde" (se a primária for B);
> - o RE_lim como 3º braço descritivo (as diferenças de desenho listadas na auditoria de 23/11, E3-5).
>
> **Leitura declarada antes:**
> - **(a)** manipulação ok e ramificação TR > TR0 (p < 0,05) → nesta grade, com este controle cego e esta física, o terreno muda a forma. Citar S3 e S7 como ressalvas de mecanismo;
> - **(b)** manipulação ok e sem diferença → o terreno sozinho não basta para criar membros; aponta para os sentidos (nível 2) e/ou para a representação. Relatar o IC: "não significativo" ≠ "sem efeito";
> - **(c)** manipulação falhou → o treino em pista não produziu habilidade em pista; nada se conclui sobre a forma; rever a dificuldade (buraco fatal, mínimo de 80% encadeado);
> - **(d)** ramificação TR < TR0 (p < 0,05) → o terreno favorece corpos compactos; é publicável, e a S3 ajuda a entender.
>
> **Custo:**
> - ~50 h de GPU (GTX 1050, 2B, n = 6) ou ~25 h (B); na RTX 4070 Super, 4 a 12 h com n = 10 [estimativas];
> - ~3 h de CPU (3 threads) na análise;
> - ~3 h do piloto de ida-ou-não (semente 11, critério na AUDITORIA_TERRENO_2 §4.3), que precisa ter passado antes do lançamento.

---

## 7. Conclusões do DIARIO de 24/11 que precisam de ressalva

1. **"Limite físico para não atravessar o chão: 5 cm por sub-passo = 120 m/s":** errado. Em degrau não há tunelamento; numa cerca de ≥ 10 cm, ele exige > 240 m/s (§2.2).
2. **"Máximo da lombada 0,240":** escrever "≥ 24 cm, censurado (a curva não chega a 10%)". O IC 21,6–24,0 não deve ser citado (§2.1).
3. **"σ²_resíduo 78%"** tratado como ruído: o resíduo inclui a interação corpo × pista (§2.3).
4. **"A estimativa de 1,6/s do E2 vale também para a pista":** vale com **uma** rodada e a máquina livre. Com 2 simultâneas ainda não foi medido.
5. **`audit.csv`, coluna `notas_cpu`, no modo pista:** são notas da GPU float. Renomear (§3.2, item 4).

---

## 8. Perguntas abertas

1. **Felipe:** a RTX 4070 Super estará disponível até 27/11? Se sim, n = 10 por braço. Se não, GTX com n = 6.
2. **Felipe:** aceita a regra "2B se lançar até 28/11 às 12:00, senão B"? Ou prefere B de saída, para ter folga para a fase 4?
3. **Felipe:** o buraco de 1 m que "mata" (32% das paradas) é o perigo desejado? Mudar agora exigiria recalibrar o buraco e uma régua nova. Proponho manter nesta campanha e discutir só se o piloto de ida-ou-não falhar.
4. **Orquestrador:** o espelho muda a pista do site (corrida de fantasmas). As raias devem mostrar os dois lados, ou só +x, com os corpos já orientados?

---

## Apêndice. Reprodução (fora do repositório)

- **Diretório:** `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/auditor_terreno2/`.
- **`obst.cpp`:** imprime os obstáculos de `makeTrack(semente, calibratedTrackSpec())` até 15 m, para as 20 sementes do banco. Junto com `e0_banco.csv`, deu a tabela "onde parou" da §2.1.
- **`vol.cpp`:** um degrau único, regra V2, com o detector de volume ligado ou desligado. É o corpo E2_atual_s7 id 12757, rotação 2:
  - 30 cm com o obstáculo a 1,5 m: volume mínimo −0,003, nota 0 nos dois casos;
  - 20 cm com o obstáculo a 1,8 m: volume mínimo 0,142, nota 0 → 1,131 m, sem passar.
- **Custo total:** ~3 min de CPU.
