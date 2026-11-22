# Auditoria: régua da validação RE e revisão do código do Coder (O Auditor, 2026-11-22)

> Escopo: (1) a régua do bloco RE_lim_s12..17 (`--reeval-survivors --robust-perturb freq`); (2) a revisão do código novo (executável congelado `runs/bin_fase3/`, md5 3cd6e07f…), à procura de erros que invalidem o SH_f8 ou o RE.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Não alterei código nem a fila.

---

## 0. Veredito

- **Nenhum erro grave no SH_f8. A fila NÃO precisa parar.** A queda radial está gravada no genoma e é lida por todos os caminhos que o SH_f8 usa: a evolução, a confirmação (com `CHECK_BIN` apontando para o `gpu-check` novo) e o `genese-reeval`, este pelo `config.txt`. O WASM do site ainda não a conhece (M1, não bloqueia).
- **A reavaliação está correta, e as reavaliações na GPU de fato mudam a nota.** Uma dúvida minha era se uma perturbação relativa de 10⁻⁸ "sumiria" no float. Não some: na rodada de teste do Coder, 182 de 182 indivíduos com mais de uma avaliação têm média ≠ 1ª nota (mediana |média/1ª − 1| = 0,4%; p90 = 9,5%) [VERIFICADO: `scratchpad/idr/cost_on/lineage.csv`].
- **A ordem SH primeiro está boa.** Só há um cuidado com o portão (§1.6).
- **As linhas do RE estão corretas.** `--gens 260` basta, com margem de ~10 gerações (§1.2). Não é preciso mexer na fila em execução, e não recomendo mexer.

---

## 1. Régua da validação RE (para colar no DIARIO antes de criar `experiments/re_regua.ok`)

### Texto exato da régua

> **Régua da validação RE (escrita antes de rodar; Auditor, 22/11).**
> **Braço RE_lim** = a configuração da LG_lim + `--reeval-survivors` (cada pai válido é reavaliado a cada geração com a frequência × (1 ± d), |d| em [10⁻⁹, 10⁻⁸]; a nota de seleção é a média acumulada, sem teto) + `--robust-perturb freq` (a auditoria do recorde na CPU perturba a frequência, e não a posição). Sementes 12 a 17, 260 gerações, executável `runs/bin_fase3/` (md5 3cd6e07f…). É um **pacote** de duas mudanças (a reavaliação e a auditoria do recorde por frequência); a comparação mede o pacote.
> **Controle** = as LG_lim_s12..17 (executável 922c2a63; o portão ID2 provou a identidade com as opções desligadas). A geração 0 é a mesma por semente (pareado).
> **Orçamento:** corte em **B = 12.999 avaliações, com as reavaliações CONTADAS** (cada uma é uma simulação de GPU igual às outras). g_B = 1ª geração com `evaluations` ≥ 12.999: ~250 no RE, ~480 na LG_lim. O RE faz ~metade das gerações: **é o preço da reavaliação, e é isso que se quer medir**. Para o projeto, a pergunta é "vale a pena gastar metade da GPU reavaliando?", e o recurso escasso é a GPU, não as gerações. **EXPLORATÓRIO:** a mesma comparação com a LG_lim na geração 250 (mesmo nº de gerações, metade das simulações).
> **Medida base (S2-f):** na população salva mais próxima de g_B (≤ g_B), cada indivíduo é reavaliado na CPU com K = 10 por frequência (`genese-reeval-f --k 10 --perturb freq`), como a S2-f do E2. Na LG_lim, é o `s2f_B_k10.csv` já em cálculo. No RE: `nice -n 19 runs/bin_reeval/genese-reeval-f runs/RE_lim_s{12..17} --k 10 --perturb freq --out s2f_B_k10.csv --threads 4` (1.500 simulações, ~30 min).
> **"Nota do algoritmo"** = a coluna `fitness` da população salva: no RE é a média acumulada; na LG_lim é a amostra única da GPU. É o que a seleção usou.
> **PRIMÁRIA, inflação dos melhores:** por rodada, a média, sobre os **5 melhores pela nota do algoritmo**, de (nota do algoritmo − média S2-f). RE × LG_lim: Mann-Whitney exato bilateral, α = 0,05, mais HL e IC de 95% por bootstrap. Esperado: menor no RE.
> **SECUNDÁRIAS** (sem correção; HL e IC sempre):
> (S1) **caos dos melhores:** fração dos 5 melhores pela nota do algoritmo com CV > 10% na S2-f;
> (S2) **distância:** o maior valor médio da S2-f por rodada (D_B). A perda só fica "demonstrada" se o IC 95% do HL estiver inteiro abaixo de 0. Com n = 6, não-inferioridade não é demonstrável; reportar o IC;
> (S3) **diversidade:** a SD (janela de 6.500 a 12.999; filtro de 50% com a nota do algoritmo; sensibilidade com `first_fitness` no RE) e as famílias com r = 10 e r = 50 nos snapshots da janela. Perda demonstrada pelo mesmo critério do IC;
> (S4) **inflação da população inteira:** a mediana sobre os 25 de (nota do algoritmo − média S2-f).
> **DESCRITIVAS:** `mean_neval` e a fração das simulações que foram reavaliações; o nº de gerações em que o 1º da população tinha nota do algoritmo ≥ 1,5 × a S2-f dele (via `confirmar_cpu`); recordes aceitos e rejeitados (`audit.csv`); genocídios.
> **Leitura declarada antes:**
> (a) inflação menor (p ≤ 0,05), sem perda demonstrada em D_B nem na SD → **adotar** a reavaliação na campanha do terreno (que precisa dela de qualquer forma, com a pista nova a cada geração);
> (b) inflação menor, **com** perda demonstrada em D_B ou na SD → a reavaliação funciona, mas o custo de metade das gerações pesa; no terreno ela entra mesmo assim (é a pista nova), e na planície testar depois um teto (`--reeval-max`);
> (c) inflação não menor → **não** começar a campanha do terreno com esse mecanismo sem entender por quê (conferir `mean_neval`, a distribuição de |média − 1ª|, o caso id 8167).
> "Não significativo" ≠ "sem efeito". Com n = 6, o poder é limitado; o tamanho do efeito (HL) é o resultado principal.

### 1.1 Por que a inflação é a primária (e não a distância)
- A inflação é o que o mecanismo promete corrigir (RELATORIO_E2 §5: o "sortudo" nunca reavaliado; 11,3 m de inflação na lim_s8).
- Ela é medida **por fora**, na CPU com 10 perturbações, e não pela nota que o próprio algoritmo calcula. Por isso não é verdadeira por construção.
- A distância e a diversidade são as perguntas de custo ("sem perder…"). Por isso são secundárias, com o critério de perda pelo IC.

### 1.2 As linhas do RE estão certas? [VERIFICADO]
- `experiments/re_jobs.txt` = as linhas `RE_` da fila (diff vazio). Elas trazem a configuração da LG_lim + `--protect-threshold 0.004 --reeval-survivors --robust-perturb freq --gens 260 --save-pop-at 0,…,250`.
- **O ritmo medido na rodada de teste do Coder:** de 25 para 693 avaliações em 13 gerações, ~51,4 por geração, uniforme [VERIFICADO: `cost_on/log.csv`]. Então g_B ≈ (12.999 − 25) ÷ 51,4 ≈ 252. Cada genocídio soma +20 (a LG_lim teve de 0 a 2 até a geração 250), o que antecipa g_B.
- Com 260 gerações, a margem é de ~8 a 10 gerações. **Suficiente.**
- O snapshot ≤ g_B será o g250. Ele está na lista do `--save-pop-at`.
- **Não editar a fila em execução** (ver §1.6). Se uma rodada não chegar a 12.999, ela fica fora da análise e é refeita com `--gens 280`. Declarar isso agora.

### 1.3 Custo de CPU da régua
- S2-f do RE: 1.500 simulações (~30 min com 4 threads).
- Exploratória na geração 250 da LG_lim: `--gens 250` na LG_lim, +1.500 simulações.
- As famílias e a SD: sem simulação.

### 1.4 Ordem SH primeiro: está boa
O tempo total da GPU é o mesmo, e a régua do RE fica escrita antes do bloco dele. Nada a mudar.

### 1.5 Portão ID2
Às 11:35 ele estava rodando. O resultado precisa ser "portão OK" antes de os SH valerem como comparáveis às LG_lim [NÃO VERIFICADO: ainda não tinha terminado quando escrevi].

### 1.6 ATENÇÃO: como o `GATE test -f experiments/re_regua.ok` funciona de fato [VERIFICADO: `experiments/fila.sh`]
- O `fila.sh` executa um GATE **no momento em que a leitura do arquivo chega nele**, e não quando as rodadas anteriores terminam.
- Com P = 2, a leitura chega ao GATE logo depois de **lançar** a SH_f8_s17, ou seja, quando a 4ª SH terminar (~9 a 10 h a partir de 11:35).
- **Se o arquivo `re_regua.ok` não existir nesse instante, a fila cria o STOP e para.** As SH em andamento terminam; o RE não roda.
- **Crie o `re_regua.ok` assim que a régua estiver no DIARIO,** antes de ~20 h de hoje.
- **Não edite o `fase3_jobs.txt` com a fila rodando.**
  - O `bash` lê pelo mesmo descritor de arquivo. Um editor que grava um arquivo novo (`sed -i`, a maioria dos editores) não é visto pela fila.
  - Uma reescrita no mesmo arquivo com tamanhos de linha diferentes antes da posição atual desalinha a leitura.

---

## 2. Revisão do código do Coder

### 2.1 Queda radial no genoma (G2): correta [VERIFICADO]
- `Genome::falloff`, gravado no JSON só quando ≠ 0 (`toJson`), e `fromJson` lê a chave (`cppn.cpp`, diff de e70c106).
- `expressBody` usa a do genoma se ≠ 0, senão a do `BodySpec`. Não conta em dobro.
- `stampRunGenes` grava a queda da rodada (neat.cpp:20–26) e é chamada em `makeRandom` (neat.cpp:142): população inicial, imigrantes e genocídio.
- A **síntese** copia a queda do `pop_[0]` (neat.cpp, `synthesize`: `g.falloff = pop_[0].genome.falloff`).
- Os **filhos** são cópias do genoma do pai e herdam.
- A viabilidade da população inicial é testada antes do `stampRunGenes`, mas com o `cfg.body` que já tem a queda de 8. O corpo testado é o mesmo [VERIFICADO: neat.cpp:139–142 e a regra do `expressBody`].
- **Quem lê a queda:**

| Leitor | Lê a queda? | Como [VERIFICADO] |
|---|---|---|
| `runs/bin_fase3/genese-evolve-gpu` | sim | a string `"falloff"` está no binário |
| `runs/bin_fase3/genese-gpu-check` (a confirmação) | sim | a string está no binário; a fila roda com `CHECK_BIN=runs/bin_fase3/genese-gpu-check` (ambiente do processo `fila.sh`) |
| `runs/bin_reeval/genese-reeval-f` (S2-f/S3) | **pelo `config.txt`** | o binário NÃO conhece a chave do genoma, mas lê `centerFalloff` do `config.txt` (apps/reeval/main.cpp:148), que vale 8 no SH. Mesmo corpo |
| `web/viewer/wasm/genese-live.wasm` (o site) | **não** | 0 ocorrências da string; o Coder restaurou o `.wasm` antigo de propósito |
| `build/genese-reeval` (19/11) | não | igual ao reeval-f; usar sempre com o `config.txt` |

- **Código-fonte = executável:** nenhum arquivo de `core/`, `apps/`, `gpu/`, `cmake/` ou do `CMakeLists.txt` é mais novo que o `runs/bin_fase3/genese-gpu-check` (10:52) nem que o `genese-evolve-gpu` (11:07) [VERIFICADO: `find -newer`]. O commit 8198652 contém o código que gerou o binário.
- O `config.txt` grava `gitDescribe = 2f4c29c…-dirty`, porque o build é anterior aos commits. Registrar no DIARIO que `runs/bin_fase3` corresponde ao código do commit 8198652.

### 2.2 Reavaliação dos sobreviventes: correta [VERIFICADO: neat.cpp:530–640]
- **Pais e reavaliações no mesmo lote:** as reavaliações entram no mesmo lote dos filhos (`evaluateNew(kids, &rev)`). O pós-processamento só dos novos (`todo.resize(nNew)`) evita sobrescrever `sumFit`, `nEval` e o hash dos pais.
- **Perturbação:** um PCG32 dedicado (`reevalPerturbation(seed, id, nEval)`), fluxo = (id << 20) ^ n, sem tocar o gerador principal. O primeiro n é 1. Os ids da campanha (< 45 mil) cabem nos bits altos sem colidir com n < 2²⁰.
- **Inválidos:**
  - pai inválido na avaliação exata: não é reavaliado e continua com −1 no Pareto;
  - reavaliação inválida: soma 0 à média. Isso pune os corpos frágeis, como deveria (MEDICAO_CAOS: a fragilidade é a forma mais comum do caos).
- **Pareto e recorde:** com a opção, o Pareto usa `ind.fitness` (a média); sem ela, `metrics.fitness`, como antes. A identidade de 40 gerações com as opções desligadas foi provada pelo Coder e repetida no portão ID2.
- **Contabilidade:** `evaluateAll` soma `todo.size()`, incluindo as reavaliações, a `evaluations_`. `reevaluations_` conta à parte. Coerente com o DIARIO.
- **Efeito na GPU:** confirmado acima (182 de 182 médias mudam). Um detalhe: a perturbação de 10⁻⁸ na frequência só aparece no `muscleScale` em float depois de alguns segundos de simulação (a fase acumula 2π·f·t·d). Mesmo assim, o caos a amplifica [INFERÊNCIA; consistente com os dados].
- **Ponto de desenho, não erro:** sem teto (`reevalMax = 0`), um pai que vive 100 gerações ganha 100 avaliações, e quase metade da GPU vai para reavaliar. É coerente com o protocolo do terreno, em que cada geração traz uma pista nova, então mantenho sem teto na validação. O teto entra como experimento depois, se a leitura (b) acontecer.

### 2.3 Proveniência (G4) [VERIFICADO no DIARIO; li o `md5.hpp` só por amostra]
- `exeMd5` é lido de `/proc/self/exe`; há os campos `gitDescribe` e `gitDiffMd5`, e os testes usam os vetores do RFC 1321 (segundo o DIARIO).
- Não reverifiquei o RFC.
- **Limitação:** `gitUntracked` conta os arquivos novos fora do git, mas não o conteúdo deles. Com os commits frequentes, isso perde importância.

### 2.4 Achados

| # | Gravidade | Achado | Ação |
|---|---|---|---|
| M1 | MÉDIO | O WASM do site não conhece a chave `"falloff"`; as criaturas do SH_f8 apareceriam **sem** a queda no modo ao vivo | Recompilar o WASM com o código novo (Etapa 5 do plano do terreno) **antes** de qualquer SH no site; rodar o `determinism_wasm.sh` com um genoma com queda |
| M2 | MÉDIO | O `fila.sh` avalia o GATE quando a leitura chega nele, e não depois das rodadas (§1.6) | Criar o `re_regua.ok` antes de ~20 h; documentar esse comportamento no cabeçalho do `fila.sh` |
| B1 | BAIXO | O `genese-reeval-f` e o `build/genese-reeval` não leem a queda do genoma; dependem do `config.txt` | Recompilar o reeval com o código novo e congelar de novo, antes da campanha do terreno |
| B2 | BAIXO | O `gitDescribe` do `runs/bin_fase3` aponta para 2f4c29c-dirty | Anotar no DIARIO: o código = o commit 8198652 |
