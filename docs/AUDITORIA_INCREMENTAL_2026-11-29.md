# Auditoria pré-lançamento: evolução incremental (O Auditor, 2026-11-29)

> **Escopo:** revisar, ANTES do lançamento, o código do Coder (`antes-incremental..dadb2e0`), as 18 filas `experiments/incremental_s{12,13,14}_{A,B,C,extA,extB,extC}.txt`, as pendências que ele deixou e fazer o pré-teste da pista difícil.
> **O que eu fiz:** li o diff inteiro de `core/evo/stage.*`, `neat.cpp/hpp`, `brain.cpp/hpp`, `apps/evolve/main.cpp`, `lancar.sh`, `vigia.sh` e `incremental_analise.*`; rodei, com o executável CONGELADO, um I2 de 3 gerações e a fumaça de uma linha de extensão (GPU livre, ~3 min de GPU, tudo no diretório temporário); fiz o pré-teste da pista difícil na CPU (`nice -n 10`, 3 threads); testei em seco o agendador proposto (§6). Não alterei código, filas nem o git. Nenhum processo meu ficou rodando.
> **Incidente meu (declarado):** ao montar este relatório, um *heredoc* aninhado fez o shell executar por engano `experiments/incremental_analise.sh I2_s12 2`. O script conferiu o md5, recompilou `runs/incremental_analise/terreno_cpu_incremental` e parou porque `runs/I2_s12` não existe.
> - O binário recompilado é **idêntico** (md5 f8a4093b…) a uma compilação limpa do mesmo código com a mesma biblioteca congelada, e o script o recompila a cada chamada de qualquer jeito. Só a data do arquivo mudou.
> - O diretório vazio `runs/incremental_analise/I2_s12` que ele criou foi removido por mim.
> - O resto do comando ficou preso num `bash` à espera de entrada; matei esse processo (era meu, não era rodada). Nada foi lançado: `experiments/incremental_campanha.sh` não existia no repositório, e nenhuma fila, vigia ou processo da GPU foi criado.
> **Rótulos:** [VERIFICADO: fonte] conferi pessoalmente; [NÃO VERIFICADO] não consegui conferir; [INFERÊNCIA] raciocínio meu.

---

## 1. Veredito: **APROVADO COM CONDIÇÕES**

O código faz o que o plano pede e as proteções funcionam. Não achei nada que invalide a campanha. As condições abaixo são de **operação e de pré-registro**, não de código:

1. **Lançar pelo agendador de 2 vagas (§6), e não pelos arquivos A/B/C com P = 2.** Os arquivos A misturam rodadas de 900 e de 300 gerações, e B e C dependem de A. Lançar um arquivo por vez deixa uma vaga ociosa por horas; lançar dois juntos põe 4 rodadas na GPU (§2, achado 1).
2. **A régua do plano (§5) tem de ser aprovada pelo Felipe e commitada antes do lançamento.** Na mensagem de hoje constam G = 300, 3 sementes e energia mantida. A régua não consta, e ela é o pré-registro. Junto com ela, duas decisões: (a) C2 e T1 entram? (no agendador eles ficam por último e podem ser cortados sem afetar nada); (b) o que a extensão +100 significa (achado 2).
3. **Anotar a versão do driver** antes de lançar e antes de qualquer extensão (um comando no roteiro).

**Os 3 maiores riscos que continuam (nenhum é de código):**
- **R3 (float × double com cérebro) na semente 13.** No CF, só 33 de 50 simulações do cérebro tiveram a mesma validade na GPU e na CPU (DIARIO 29/11). O critério (iii) da régua (validade ≥ 90%) pode reprovar s13 em qualquer braço com cérebro. É conhecido e está declarado; não tem conserto barato agora.
- **"Corpo travado" é, na prática, "seleção entre ~20 corpos congelados".** As populações de partida têm 18 a 24 corpos distintos em 25 indivíduos (achado 3). O efeito de um sentido vai aparecer misturado com qual corpo sobrevive. Isso é legítimo (os dois braços partem do mesmo conjunto), mas o relatório final tem de mostrar a composição de corpos.
- **Prazo:** o primário fica pronto em ~39 a 62 h de GPU e tudo (com C2 e T1) em ~52 a 82 h (§5).

**Pré-teste da pista difícil (feito, §4): a variante I4-dif/C4-dif NÃO vale nesta campanha.** Os 5 melhores da população de partida (TR g539) não vencem **nenhuma** cerca difícil em s12 e s14. Em 750 simulações (TR, CF e g539), nenhuma cerca acima de 19,4 cm foi vencida, e ~80% da faixa de cercas difíceis está acima disso.

---

## 2. Achados (do mais grave ao menos grave)

### Achado 1 — ALTO (operação): as filas por arquivo não enchem a GPU e não podem ser sobrepostas
- **O que é.** `incremental_s1X_A.txt` tem F (900 gerações), I2 (300), C2 (300) e T1 (900), nessa ordem. Com o `fila.sh` em P = 2, F e I2 começam juntos; depois do I2 entra o C2 e depois o T1. O B (I3, C3), que é o caminho crítico, só pode ser lançado quando houver vaga. Se o B for lançado com P = 2 enquanto o A roda, a GPU recebe 4 rodadas.
- **Evidência.** [VERIFICADO: `experiments/fila.sh`, laço `wait -n` com P vagas por arquivo; `lancar.sh` lança um `fila.sh` novo por chamada, sem saber das outras filas]. [VERIFICADO: `incremental_s12_A.txt`, ordem F, I2, C2, T1].
- **Impacto.** Custa horas a dias de GPU, ou causa disputa (4 rodadas: tempo por geração pior e memória da GPU de 4 GB sem medida para 4 cérebros).
- **Recomendação.** Usar o agendador do §6, com no máximo 2 rodadas ao mesmo tempo. Cada rodada é lançada sozinha pelo `lancar.sh` (P = 1, com fumaça e vigia), a partir de uma cópia literal da linha oficial, e só quando a dependência terminou com código 0. **P = 2 é o certo:** 2 rodadas juntas rendem 2,25 simulações/s, contra 1,81 de uma sozinha (+24%) [VERIFICADO: DIARIO, piloto TR 25/11]. P = 3 nunca foi medido com cérebro. Custo: 1 script de 90 linhas, testado em seco (§6.3). Risco: baixo (ele só lança; não mata nada).

### Achado 2 — MÉDIO (desenho): a extensão +100 não forma uma cadeia de 400
- **O que é.** As filas B e C partem de `runs/I2_s1X/population_g299.jsonl` e `runs/I3_s1X/population_g299.jsonl`. As extensões (`*_s1Xx`) continuam cada etapa até 400 numa pasta nova, mas a etapa seguinte já partiu da geração 299.
- **Evidência.** [VERIFICADO: linhas `I3_s12`/`I4_s12` (`--init-pop runs/I2_s12/population_g299.jsonl`, `runs/I3_s12/...g299`) e `I3_s12x` (`--resume runs/I3_s12/state_g299.ckpt`)].
- **Impacto.** Com a extensão, as comparações **pareadas** I2×C2, I3×C3 e I4×C4 a 400 gerações continuam válidas (mesmo início, mesmas pistas por instante). Já **P3 (I4 × F) só existe a 300 por etapa** (cadeia 900 × F 900); I4x × F compararia 1.000 com 900. "400 por etapa" no sentido da cadeia exigiria refazer B e C a partir de g399.
- **Recomendação.** Registrar no DIARIO e na régua: "a extensão serve só às comparações pareadas a 400; P3 é sempre a 300/900". Custo zero.

### Achado 3 — MÉDIO (interpretação): o conjunto de corpos congelados é grande, e a síntese por grupo vira quase uma cópia
- **Evidência.** [VERIFICADO: contagem de (voxels, músculos, osso) nas `population_g539.jsonl`]:

| semente | corpos distintos em 25 | maior grupo | voxels (mediana; mín–máx) |
|---|---|---|---|
| s12 | 18 | 4 | 115; 0–226 |
| s13 | 24 | 2 | 114; 0–417 |
| s14 | 24 | 2 | 515; 102–569 |

- O consenso da síntese por grupo junta 2 a 4 indivíduos, o que é quase uma cópia do membro de menor id [INFERÊNCIA: com 2 membros, `t.count > half = 1` exige os 2; com 1 membro, copia tudo; `neat.cpp:286–296`, `synthesizeOf`].
- **Impacto.** Não invalida nada: os braços irmãos partem do mesmo conjunto. Mas "o cérebro aprendeu a usar o sentido" e "a seleção ficou com outro corpo" se confundem. A régua já pede "corpos distintos ao longo das etapas" (S10 e secundárias).
- **Recomendação.** Na análise, relatar para cada braço o corpo (silhueta) dos 5 escolhidos e quantos corpos sobrevivem em g100, g200 e g299. Se I3 e C3 terminarem em corpos diferentes, dizer isso junto do número. Custo: minutos de CPU.

### Achado 4 — MÉDIO (declarar): um indivíduo inviável na origem de s12 e de s13
- **Evidência.** [VERIFICADO: o meu I2 de 3 gerações com o executável congelado gravou `initPopReplaced=1`; as g539 de TR_s12 e TR_s13 têm um indivíduo com 0 voxels; a de TR_s14 não tem nenhum].
- **Impacto.** A geração 0 de s12 e de s13 tem o melhor por `rawMean` em duplicata. A regra está no plano e é declarada. Mencionar no relatório.

### Achado 5 — MÉDIO (conhecido): R3 na semente 13
- Ver o veredito. A régua (iii) pode reprovar s13 por validade, e não por desempenho. Recomendo pré-registrar desde já como isso será escrito: "s13 não avaliável pela régua (validade X%)", e não "não melhorou".

### Achado 6 — BAIXO: o S6 usa a silhueta (pendência do Coder). **Aceito.**
- O `bodyHash` inclui a fase dos músculos, que é do ritmo e evolui [VERIFICADO: justificativa do Coder; coerente com `copyBodyPart`/`bodyKey`, que separam corpo e ritmo].
- A conferência **exata** está dentro do programa: todo filho tem a grade de materiais comparada com a do pai, e toda síntese com as grades da geração 0; se diferir, `std::abort` [VERIFICADO: `neat.cpp:926–944`]. O teste provoca o defeito e recebe SIGABRT [VERIFICADO: relatório do Coder; não reproduzi].
- A silhueta mais (voxels, músculos, osso) é a segunda camada. Uma troca de material que preserve as três contagens e a ocupação escaparia do S6, mas não da trava. A defesa em profundidade é suficiente.
- Numa retomada, `frozenGrids` passa a ser o conjunto da g299, e não o da g0 [VERIFICADO: `neat.cpp`, montado de `pop_` depois do `loadState`]. Esse conjunto é um subconjunto da g0, então a trava fica mais estrita, nunca mais frouxa.

### Achado 7 — BAIXO: o `--resume` não confere o driver nem a GPU (pendência do Coder). **Aceito, com uma anotação.**
- O executável traz código de máquina para a GTX 1050 (`sm_61.cubin`) [VERIFICADO: `cuobjdump --list-elf`]. Logo, o driver não recompila o PTX e uma atualização dele não deveria mudar a aritmética [INFERÊNCIA]. A máquina tem uma GPU só. Driver atual: 565.90 [VERIFICADO: `nvidia-smi`].
- **Recomendação:** gravar a versão do driver no lançamento e antes de cada extensão (roteiro, passo 1). Se mudar, a extensão continua válida como **comparação pareada** (os dois irmãos são estendidos com o mesmo driver), mas deixa de ser "idêntica a uma rodada direta de 400".

### Achado 8 — BAIXO: o pareamento de pistas F × cadeia não é conferido pelo vigia
- O S7 só compara I3×C3 e I4×C4 [VERIFICADO: `vigia.sh`, `controle_de`]. F × (I2, I3, I4) está certo por construção: mesma `--track-seed`, deslocamentos 540/840/1140 e `trackSeedOfRun` [VERIFICADO: `neat.hpp:335`, `neat.cpp:982`].
- **Recomendação:** conferir depois, com o comando do roteiro (passo 7). Custo: segundos.

### Achado 9 — BAIXO: nome de lesão na análise
- Em I4 e F, a lesão `sentidos_zerados` põe `maskSenses = 1`, que é o nível 2 e **zera também a visão** [VERIFICADO: `brainMaskLevel`, `brain.hpp`; `incremental_analise.py`, edição do JSON]. Escrever "sentidos e visão zerados" no relatório desses braços.

---

## 3. Conferência ponto a ponto do pedido

### 3.1 O código segue o plano?

| item do plano | situação | evidência |
|---|---|---|
| `--init-pop`: genoma e id exatos, idade 0, `parentId` = o próprio id, todos reavaliados, `reserveFor` com TODOS os genomas, `nextId` = maior + 1, md5 no config | OK | [VERIFICADO: `stage.cpp:113–160`, `neat.cpp:861–875`; no meu teste, `initPopMd5=c3f796fb…` e `identidadeEtapa=OK n=25`] |
| corpo inviável → cópia do melhor por `rawMean`, declarado | OK | [VERIFICADO: `initPopReplaced=1` em s12] |
| `--freeze-body`: `bodyShare` 0, sem imigrante, sem genocídio, `brainShare` 0,5, trava que aborta | OK | [VERIFICADO: `main.cpp:492–509`; `neat.cpp:926–944`] |
| síntese por grupo (maior grupo de corpos idênticos; empate pelo menor id; corpo copiado do menor id) | OK, determinística (`std::map`) | [VERIFICADO: `stage.cpp` `largestBodyGroup`, `copyBodyPart`; `neat.cpp:282–297`] |
| transição neutra: colunas novas em zero exato; visão reinicializada num fluxo próprio; mascarar de novo = erro | OK | [VERIFICADO: `brain.cpp` `brainRelease`; `zeroColumns` usa `kBrainLocalSenses`, `numLocalInputs` e `kBrainGlobalSenses`, sem números fixos] |
| identidade na partida, no MESMO avaliador, bit a bit, ou aborta | OK | [VERIFICADO: `neat.cpp:800–848` compara `fitness` e `metrics.fitness` com `memcmp` e devolve os contadores; chamada em `neat.cpp:986`] |
| pistas por tempo absoluto | OK | [VERIFICADO: `neat.hpp:335`; `trackSeedRule` muda no config só com a opção] |
| retomada exata | OK | [VERIFICADO: estado salvo = RNG com o normal guardado, rastreador, população com todos os campos em `%a`, recorde, `audited`, `validated`, contadores (`neat.cpp:716–797`); a única memória entre gerações que não vai para o arquivo (`trackRef_`) é refeita a cada geração (`neat.cpp:988, 1066`). O Coder mediu D × R byte a byte; eu não refiz esse portão] |

### 3.2 As filas
- **md5:** `md5sum -c experiments/incremental.md5` OK; `genese-evolve-gpu` c2d0b083… [VERIFICADO].
- **Linha base** idêntica à do TR/CF (mesmos 21 argumentos e `--track-spec calibrated`) [VERIFICADO: comparação com `terreno_1semente_jobs.txt` e `sentidos_CF_jobs.txt`].
- **Origens:** `runs/TR_s1{2,3,4}/population_g539.jsonl` e `runs/SENS_s1{2,3}/population_g539.jsonl` existem, com 25 linhas cada. O TR tinha `--gens 540`, então a g539 é a final [VERIFICADO].
- **Máscaras:** I2 `senses`; C2 sem cérebro; F e T1 abertos; I3 `vision`; C3 `senses`; I4 aberto; C4 `vision` [VERIFICADO].
- **Sementes:** 20012/13/14 para I2, C2, F e T1; 30012… para I3/C3; 40012… para I4/C4. **Os irmãos usam a mesma semente**, o que é desenho de números aleatórios comuns: na g0 os genomas de I3 e C3 são idênticos em comportamento e recebem as mesmas perturbações. Isso reduz a variância da diferença e é desejável [INFERÊNCIA].
- **Deslocamentos:** 540 (I2, C2, F, T1), 840 (I3, C3) e 1140 (I4, C4). O F cobre 540–1439 = I2 + I3 + I4 [VERIFICADO].
- **Encadeamento A → B → C:** correto **dentro de cada semente**. Não há dependência entre sementes. As extensões dependem de `state_g299.ckpt`, que só as filas com `--save-state-at 299` gravam (todas as do A/B/C gravam) [VERIFICADO].

### 3.3 As pendências do Coder
- **Fumaça das filas B, C e ext:** a de **extensão** eu testei de ponta a ponta [VERIFICADO]. Rodei um I2 de 3 gerações com `--save-state-at 2` e apliquei à linha oficial `I2_s12x` (só o checkpoint e o nome trocados) **exatamente** as transformações do `lancar.sh`: `--gens 6 --save-pop-at 3,4,5`, com o `--save-state-at 399` mantido. O executável congelado retomou as gerações 3–5 (código 0), e o `sanidade.py --md5` deu OK nas duas pastas.
  - A fumaça de B e C é a mesma das linhas sem `--resume`, já exercida em A, e as transições I3/I4 passaram no portão P2 do Coder (s12).
  - **O risco que sobra:** a identidade `senses→vision` e `vision→open` nos corpos de s13 e s14 nunca rodou. A fumaça do agendador pega isso na hora (aborta antes de gastar GPU).
- **S6 pela silhueta:** aceito (achado 6).
- **`--resume` sem driver:** aceito, com anotação (achado 7).
- **Custo** [VERIFICADO: o meu I2_s12, sozinho na GPU]: 24 s na g0 (com a identidade) e ~19 s/geração depois. O plano usava 45 s/geração em par para s12/s13; o real deve ficar abaixo [INFERÊNCIA: em par ~30–35 s].

---

## 4. Pré-teste da pista difícil (feito agora; CPU double, regra V2, pista espelhada, executável congelado)

**Desenho.**
- Grupos: os 5 escolhidos do TR e os 5 do CF_cerebro de cada semente (os mesmos arquivos das análises anteriores), mais os 5 melhores por `rawMean` da `population_g539` do TR, que é o material de partida real desta campanha.
- Pistas: as **mesmas 10 pistas** `bank:140-149`, uma vez com a especificação difícil do plano (`stepMin=0.179, fenceMin=0.174, holeMin=0.44, bumpMin=0.146`) e outra com a calibrada (comparação pareada).
- Usei `140-149`, e não o banco difícil oficial `120-139`, para **não gastar as pistas de teste** numa decisão.
- Ferramenta: `terreno_cpu` compilado contra `runs/bin_incremental/libgenese_core.a` (md5 conferido). Ela reproduziu bit a bit uma linha já gravada (`CF_cerebro_s12` id 10355, `bank:40`, 2,2720746550393054 m).
- Custo: ~1 h 25 min de CPU com 3 threads (mais que a 1 h prevista: os corpos de s13 têm até 1.000 voxels).

**Resultados** [VERIFICADO: `scratchpad/pretest/*.csv`, resumidos por `pretest/resumo.py`; 50 simulações por linha]:

| grupo | sem. | pista | nota média (m) | obstáculos vencidos/sim. | sim. com ≥ 1 cerca vencida | maior cerca vencida (m) |
|---|---|---|---|---|---|---|
| TR | 12 | calibrada / difícil | 3,21 / 2,30 | 1,76 / 0,98 | 24% / 8% | 0,101 / 0,189 |
| TR | 13 | calibrada / difícil | 4,16 / 2,72 | 2,42 / 1,32 | 36% / 10% | 0,111 / 0,190 |
| TR | 14 | calibrada / difícil | 3,84 / 2,55 | 1,84 / 0,90 | 26% / 4% | 0,101 / 0,190 |
| CF cérebro | 12 | calibrada / difícil | 7,69 / 3,32 | 4,50 / 1,42 | 72% / 16% | 0,145 / 0,190 |
| CF cérebro | 13 | calibrada / difícil | 10,03 / 5,19 | 6,10 / 2,74 | 68% / 32% | 0,145 / 0,194 |
| CF cérebro | 14 | calibrada / difícil | 5,76 / 3,69 | 3,34 / 1,76 | 50% / 12% | 0,101 / 0,190 |
| **TR g539, 5 melhores** (o ponto de partida desta campanha) | 12 | difícil | 1,73 | 0,26 | **0%** (e 0 degraus, 0 buracos; 74% das simulações sem nenhum obstáculo) | 0,000 |
| **TR g539, 5 melhores** | 13 | difícil | 3,14 | 1,56 | 16% | 0,190 |
| **TR g539, 5 melhores** | 14 | difícil | 2,43 | 0,84 | **0%** (e 0 degraus) | 0,000 |

(Para a g539, rodei só a pista difícil: a calibrada foi interrompida por mim para economizar CPU, porque o resultado da difícil já decide.)

**Leitura** [INFERÊNCIA a partir da tabela]:
1. **Para os melhores de toda a história (TR e CF), a pista difícil não é um muro:** vencem 0,9 a 2,7 obstáculos por simulação, e a nota cai de 33 a 57%. **Para a população de partida (g539), em 2 das 3 sementes, é um muro.**
2. **O critério do plano** ("o melhor cego passa 10 a 50% das cercas difíceis") **fica no limite de baixo, e falha no material de partida.** O TR passa ao menos uma cerca difícil em 4 a 10% das simulações, e o CF com cérebro em 12 a 32%. Já os 5 melhores da g539, que são os corpos desta campanha, passam **0%** em s12 e s14 (s12: nenhum obstáculo difícil em 74% das simulações).
3. **Há um teto físico claro: nenhuma das 750 simulações venceu uma cerca acima de 19,4 cm** (máximo 0,194 m; 0,189–0,194 em todos os grupos). As cercas difíceis vão de 17,4 a 27,7 cm, então **~80% da faixa de cercas difíceis está acima do que qualquer bicho atual consegue** [INFERÊNCIA: (27,7 − 19,4) / (27,7 − 17,4)]. Nessa parte, a variante mede um muro, e "olhar e se preparar" não tem o que ganhar. É o risco R2 do plano de sentidos, agora medido.
4. **Recomendação: NÃO pôr a variante I4-dif/C4-dif nesta campanha.** Ela custaria ~11 a 15 h de GPU, a maior parte das cercas seria intransponível para os dois braços, e o primário já ocupa a GPU até ~1 a 2/12.
   - Se o Felipe ainda quiser uma pista "que exija olhar", o desenho certo é outro: a faixa de cerca **logo abaixo do teto** (por exemplo, 14 a 19 cm), escolhida **com base nesta medida** e declarada como tal, e não "a metade de cima" por reflexo.
   - Essa mudança exige linhas novas (`--track-set`) e uma decisão explícita do Felipe. Não está nas filas.

---

## 5. Prazo (2 vagas, na ordem do agendador)

| bloco | rodadas-geração | horas de GPU (relógio), faixa |
|---|---|---|
| primário (I2, I3, I4, C3, C4, F × 3 sementes) | 7.200 | **~39 a 62 h** |
| + secundário (T1 × 2, C2 × 3) | +2.700 | **total ~52 a 82 h** |
| extensões +100 (as 18 linhas `*x`) | +1.800 | +10 a 15 h |

- **Ponta baixa:** o meu I2_s12 sozinho (19 s/geração) com +24% de rendimento em par dá ~31 s/geração em s12/s13; para s14, a medida P4 do Coder (~34 s sozinho) dá ~56 s em par.
- **Ponta alta:** os números do plano (50 e 85 s em par).
- [INFERÊNCIA: não há medida de 2 rodadas com cérebro em par nesta versão.]
- Com lançamento hoje às ~18 h: o primário termina entre 1/12 de manhã e 2/12 de manhã; tudo, entre 1/12 à noite e 3/12 de madrugada.
- Pela ordem do agendador, a semente 12 completa (6 braços) fica pronta em ~12 a 17 h e já pode ir para a análise na CPU, com até 2 threads, para não roubar os 2 núcleos que alimentam a GPU.

---

## 6. Roteiro de lançamento (comando por comando, da raiz do projeto)

### 6.1 Antes (decisões do Felipe; sem elas, não lançar)
Aprovar a régua do plano (§5 do `PLANO_INCREMENTAL`) e registrar no DIARIO, num commit:
- (a) C2 e T1 entram? Se não, tirar `T1_s12 T1_s13 C2_s14 C2_s12 C2_s13` da `ORDEM` do agendador.
- (b) "a extensão serve às comparações pareadas a 400; P3 é a 300/900" (achado 2).
- (c) a frase para s13 se a validade reprovar (achado 5).
- (d) a variante da pista difícil fica fora (§4).

### 6.2 Conferências (1 minuto)
```bash
cd /home/felipe/faculdade/periodo6/sistemasEvolutivosAplicadosARobotica
ps -C genese-evolve-gpu -o pid=,args=                        # TEM de sair vazio (GPU livre)
git status --porcelain -- core gpu apps wasm experiments     # TEM de sair vazio
md5sum -c experiments/incremental.md5                        # 4 linhas "OK"
ls -d runs/inc_* runs/incremental_campanha* runs/I2_s1? runs/F_s1? runs/C2_s1? runs/T1_s1? 2>/dev/null   # nada
nvidia-smi --query-gpu=name,driver_version --format=csv,noheader | tee runs/incremental_driver.txt       # anote (hoje: 565.90)
```

### 6.3 Instalar o agendador
Testado em seco por mim (rodadas falsas em `scratchpad/drv/mock`): no máximo 2 simultâneas, dependências respeitadas (I3 só depois do I2, I4 só depois do I3), modo extensão OK.
```bash
cp /tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/drv/incremental_campanha.sh experiments/
#   (se o diretório temporário tiver sido apagado, o texto completo está no Apêndice A)
chmod +x experiments/incremental_campanha.sh && bash -n experiments/incremental_campanha.sh && echo sintaxe-ok
for j in I2_s12 F_s12 I3_s12 C3_s12 I4_s12 C4_s12 I2_s13 F_s13 I3_s13 C3_s13 I4_s13 C4_s13 I2_s14 F_s14 I3_s14 C3_s14 I4_s14 C4_s14 T1_s12 T1_s13 C2_s14 C2_s12 C2_s13; do printf "%s %s\n" "$j" "$(grep -h "^$j |" experiments/incremental_s1[234]_*.txt | wc -l)"; done   # todas = 1
git add experiments/incremental_campanha.sh && git commit -m "Agendador da campanha incremental: 2 vagas, dependências entre etapas, cada rodada pelo lancar.sh"
```

### 6.4 Lançar
```bash
setsid nohup experiments/incremental_campanha.sh > /dev/null 2>&1 < /dev/null &
```
- O agendador lança `I2_s12` (fumaça de ~1 min e, depois, a rodada) e em seguida `F_s12`.
- A cada 2 min ele confere as vagas. Quando uma rodada termina com código 0, lança a próxima pronta na ordem `I2 F I3 C3 I4 C4` (s12, depois s13, depois s14) e, por último, `T1_s12 T1_s13 C2_s14 C2_s12 C2_s13`.
- Cada rodada tem a sua fila (`runs/inc_<rodada>.log`) e o seu vigia.

### 6.5 Acompanhar
```bash
tail -n 20 runs/incremental_campanha.log                          # decisões do agendador e saída das fumaças
ps -C genese-evolve-gpu -o pid,etime,args | cut -c1-150           # nunca mais de 2
for f in runs/inc_*.log; do echo "== $f"; tail -n 2 "$f"; done   # uma fila por rodada
tail -n 20 runs/SANIDADE_ALERTAS.log 2>/dev/null                  # FALHAS do vigia
grep -H "identidadeEtapa\|initPopReplaced\|brainRelease" runs/{I2,I3,I4,C2,C3,C4,F,T1}_s1?/config.txt 2>/dev/null   # cada etapa: OK n=25
```

### 6.6 Parar e retomar
- **Parar de lançar** (as rodadas vivas terminam): `touch runs/incremental_campanha.STOP`.
- **Se o agendador parar sozinho** (fumaça que falhou, FALHA do vigia, código ≠ 0): ler `runs/incremental_campanha.log` e `runs/inc_<rodada>.log`. **Não relançar antes de entender a causa** (chamar o Auditor).
- Para retomar depois da correção:
  1. `mkdir -p runs/_falhas && mv runs/<rodada> runs/_falhas/`, só a rodada que falhou;
  2. `rm runs/inc_filas/<rodada>.lancada runs/inc_<rodada>.log runs/inc_*.STOP runs/incremental_campanha.STOP`;
  3. repetir o 6.4.
- As rodadas que já terminaram não são refeitas (os marcadores `.lancada` e os logs ficam).

### 6.7 Conferências durante e depois (CPU, segundos)
Pistas F × cadeia (o vigia só confere I3×C3 e I4×C4): salve o trecho abaixo como `/tmp/f_cadeia.py` e rode `python3 /tmp/f_cadeia.py` (tem de dar 0 divergências):
```python
import csv, os
for s in (12, 13, 14):
    p = f"runs/F_s{s}/log.csv"
    if not os.path.exists(p): continue
    F = {int(r["generation"]): r["track_seed"] for r in csv.DictReader(open(p))}
    for arm, off in (("I2", 0), ("I3", 300), ("I4", 600)):
        q = f"runs/{arm}_s{s}/log.csv"
        if not os.path.exists(q): continue
        R = [r for r in csv.DictReader(open(q)) if int(r["generation"]) + off in F]
        bad = sum(F[int(r["generation"]) + off] != r["track_seed"] for r in R)
        print(f"s{s} F x {arm}: {bad} divergências em {len(R)} gerações comparáveis")
```
Análise de um braço terminado (CPU double, até 2 threads enquanto a GPU roda): `experiments/incremental_analise.sh I2_s12 2`.

### 6.8 Extensões +100 (opcional; só com a campanha terminada e a GPU livre)
```bash
nvidia-smi --query-gpu=driver_version --format=csv,noheader; cat runs/incremental_driver.txt   # iguais? (achado 7)
ORDEM="I3_s12x C3_s12x I4_s12x C4_s12x I3_s13x C3_s13x I4_s13x C4_s13x I3_s14x C3_s14x I4_s14x C4_s14x I2_s12x C2_s12x I2_s13x C2_s13x I2_s14x C2_s14x" setsid nohup experiments/incremental_campanha.sh > /dev/null 2>&1 < /dev/null &
```
A ordem põe P1 e P2 a 400 antes de P0. Os irmãos rodam juntos.

---

## 7. O que está bem feito
- **A trava que aborta** (corpo e síntese) e a **identidade na partida no mesmo avaliador** transformam os dois defeitos que mais nos custaram (corpo que muda em silêncio; troca de etapa que muda a nota) em parada imediata, e não em dias de GPU perdidos [VERIFICADO: código e `identidadeEtapa=OK n=25` no meu teste].
- **Retomada com o estado inteiro em hexadecimal exato**, com o `config.txt` conferido chave a chave. Só `name`, `gens`, `savePopAt`, `saveStateAt` e a proveniência do git ficam de fora; `exeMd5` tem de bater [VERIFICADO: `main.cpp:204`].
- **Caminho antigo intacto:** o `config.txt` só ganha linhas com as opções novas [VERIFICADO no código; o portão byte a byte é do Coder].
- **Números aleatórios comuns entre irmãos** e pistas por tempo absoluto: o desenho pareado mais forte que dá para ter com n = 3.
- O relatório do Coder separa o testado do não testado, e as três pendências que ele declarou eram, de fato, as que restavam.

## 8. Perguntas abertas
1. **Felipe:** C2 e T1 valem ~13 a 20 h de GPU? O T1 é descritivo (n = 2, duas diferenças ao mesmo tempo). O C2 responde a P0, que é secundária mas barata.
2. **Felipe:** se s13 reprovar pela validade (R3), aceita a régua com esse critério em 2 sementes, ou prefere `--gpu-replicas 2` só nos braços de s13 (dobra o custo de s13)? **Decidir antes de ver os números.**
3. **Orquestrador:** o relatório final vai mostrar os corpos dos 5 escolhidos de cada braço (achado 3)? Sem isso, "o sentido ajudou" não se separa de "outro corpo venceu".
4. **Todos:** o teto de ~19 cm (§4) vale para a pista calibrada também (as cercas dela chegam a 27,7 cm). Quanto da pista atual é intransponível para qualquer bicho? Isso limita o que a visão pode mostrar em qualquer braço e deveria entrar no relatório final como contexto.
5. **Todos:** a GPU fica ocupada até ~2 a 3/12. A análise na CPU e o site/README/vídeo (exigências da disciplina) devem avançar em paralelo desde a primeira semente pronta.

---

## Apêndice A — `experiments/incremental_campanha.sh` (texto completo, igual ao do diretório temporário)
```bash
#!/usr/bin/env bash
# =============================================================================
# incremental_campanha.sh — Agenda a campanha da EVOLUÇÃO INCREMENTAL na GPU (proposta do Auditor, 29/11)
# -----------------------------------------------------------------------------
# Problema que resolve: as filas experiments/incremental_s1X_{A,B,C}.txt dependem umas das outras (B precisa da população
# final do I2; C, da do I3) e misturam rodadas de 300 e 900 gerações. Lançar cada arquivo com P = 2 deixa a GPU ociosa
# (ou, se dois arquivos forem lançados juntos, põe 4 rodadas na GPU).
# Solução: no máximo VAGAS (= 2) rodadas ao mesmo tempo; cada rodada é lançada SOZINHA pelo experiments/lancar.sh (P = 1),
# com fumaça + vigia como sempre, a partir de um arquivo de uma linha copiado LITERALMENTE das filas oficiais; uma
# rodada só começa quando a sua dependência terminou com código 0. Ordem de prioridade: as primárias por semente
# (s12 inteira, depois s13, depois s14), e as secundárias (T1, C2) por último.
# Para: qualquer arquivo runs/inc_*.STOP (vigia achou FALHA), fumaça que falha, rodada que sai com código ≠ 0,
# o arquivo runs/incremental_campanha.STOP (parada à mão) ou o tempo máximo. Nunca mata nada: só deixa de lançar.
# Espera por ARQUIVO (o "fim" do log da fila), nunca por pgrep (docs/SANIDADE.md §6).
# Uso (da raiz):  setsid nohup experiments/incremental_campanha.sh > /dev/null 2>&1 < /dev/null &
# Extensões +100 (depois, se houver tempo): ORDEM="I3_s12x C3_s12x ..." setsid nohup experiments/incremental_campanha.sh > /dev/null 2>&1 < /dev/null &
# Acompanhar:     tail -f runs/incremental_campanha.log
# =============================================================================
set -u
cd "$(dirname "$0")/.."
BIN=${BIN:-runs/bin_incremental/genese-evolve-gpu}
MD5=${MD5:-experiments/incremental.md5}
LANCAR=${LANCAR:-experiments/lancar.sh}
VAGAS=${VAGAS:-2}
PAUSA=${PAUSA:-120}                       # segundos entre verificações
MAXSEG=${MAXSEG:-$((8 * 24 * 3600))}      # tempo máximo do agendador (8 dias)
ORDEM=${ORDEM:-"I2_s12 F_s12 I3_s12 C3_s12 I4_s12 C4_s12 I2_s13 F_s13 I3_s13 C3_s13 I4_s13 C4_s13 I2_s14 F_s14 I3_s14 C3_s14 I4_s14 C4_s14 T1_s12 T1_s13 C2_s14 C2_s12 C2_s13"}
D=runs/inc_filas
LOG=runs/incremental_campanha.log
STOPGERAL=runs/incremental_campanha.STOP
mkdir -p "$D"
agora() { date '+%d/%m %H:%M:%S'; }
diz() { echo "[$(agora)] $*" >> "$LOG"; }

linha_de() {  # a linha oficial (literal) da rodada; vazio se não houver exatamente uma
  local n; n=$(grep -h "^$1 |" experiments/incremental_s1[234]_*.txt | wc -l)
  [ "$n" -eq 1 ] && grep -h "^$1 |" experiments/incremental_s1[234]_*.txt
}
dep_de() {  # a rodada de que esta depende (vazio = nenhuma)
  case $1 in
    *x) echo "${1%x}" ;;                    # extensão +100 (I2_s12x etc.): depende da própria etapa de 300
    I3_*|C3_*) echo "I2_${1#*_}" ;;
    I4_*|C4_*) echo "I3_${1#*_}" ;;
    *) echo "" ;;
  esac
}
lancada() { [ -f "$D/$1.lancada" ]; }
filalog() { echo "runs/inc_$1.log"; }
terminou() { grep -q "\] fim" "$(filalog "$1")" 2>/dev/null; }                 # a fila desta rodada acabou
ok() { terminou "$1" && grep -q "$1: saiu com código 0" "$(filalog "$1")"; }   # ... e a rodada saiu com 0
rodando() { lancada "$1" && ! terminou "$1"; }

diz "agendador começou: VAGAS=$VAGAS, BIN=$BIN, ordem: $ORDEM"
t0=$(date +%s)
while true; do
  if [ $(( $(date +%s) - t0 )) -gt "$MAXSEG" ]; then diz "tempo máximo atingido; agendador encerrado (nada foi morto)"; break; fi
  # paradas: vigia (runs/inc_*.STOP), parada à mão, rodada que saiu com código != 0
  if ls runs/inc_*.STOP > /dev/null 2>&1 || [ -f "$STOPGERAL" ]; then diz "PARADA: $(ls runs/inc_*.STOP $STOPGERAL 2>/dev/null | tr '\n' ' '); nada mais é lançado"; break; fi
  falha=""
  for j in $ORDEM; do if lancada "$j" && terminou "$j" && ! ok "$j"; then falha="$j"; fi; done
  if [ -n "$falha" ]; then diz "PARADA: $falha não saiu com código 0 ($(filalog "$falha")); nada mais é lançado"; break; fi
  # vagas ocupadas
  ocup=0; pend=0
  for j in $ORDEM; do rodando "$j" && ocup=$((ocup + 1)); lancada "$j" || pend=$((pend + 1)); done
  if [ "$pend" -eq 0 ] && [ "$ocup" -eq 0 ]; then diz "campanha completa"; break; fi
  # lança, por prioridade, as prontas enquanto houver vaga
  for j in $ORDEM; do
    [ "$ocup" -ge "$VAGAS" ] && break
    lancada "$j" && continue
    d=$(dep_de "$j")
    if [ -n "$d" ] && ! ok "$d"; then continue; fi
    l=$(linha_de "$j")
    if [ -z "$l" ]; then diz "ERRO: a linha de $j não existe (ou não é única) nas filas oficiais; agendador parado"; touch "$STOPGERAL"; break 2; fi
    f="$D/inc_$j.txt"
    printf '# %s: cópia literal da linha de experiments/incremental_s1X_*.txt (agendador)\nGATE md5sum --status -c %s\n%s\n' "$j" "$MD5" "$l" > "$f"
    diz "lançando $j (dependência: ${d:-nenhuma}; vagas ocupadas antes: $ocup)"
    if BIN=$BIN "$LANCAR" "$f" 1 "$MD5" >> "$LOG" 2>&1; then
      touch "$D/$j.lancada"; ocup=$((ocup + 1))
      sleep 10
    else
      diz "PARADA: o lancar.sh recusou ou a fumaça de $j falhou (ver acima); agendador parado"; touch "$STOPGERAL"; break 2
    fi
  done
  sleep "$PAUSA"
done
diz "agendador saiu (rodadas em andamento continuam com as suas filas e vigias)"
```
