# Relatório final do E2-AFPO (O Auditor, 2026-11-20)

> A régua: `docs/AUDITORIA_E2_2026-11-12.md` §5, mais as emendas de `docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md` (adendo de 19/11: a S2-f, com perturbação de frequência).
> Rótulos: **[VERIFICADO: fonte]** (conferi pessoalmente), **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Rótulos estatísticos: **PRIMÁRIA** (pré-registrada, com Holm), **SECUNDÁRIA** (pré-registrada, sem correção), **EMENDA** (declarada em 19/11, antes de usar os resultados), **EXPLORATÓRIA** (não pré-registrada).
> **Fontes:** `runs/E2_*/{log,lineage,audit}.csv`, `s2_k10.csv`, `s2f_k10.csv`, `population_g*.jsonl`, `runs/caos_freq_2026-11-19.txt`.
> **Scripts da conferência** (só leitura, sem simulação nova): `e2full.py`, `s4.py`, `pool.py`, `s1.py`, `hamm_sl.cpp` + `stats.py`, em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/`.
> **Testes:** Mann-Whitney exato bilateral (6 × 6); δ de Cliff; Hodges-Lehmann (HL) = mediana das 36 diferenças, com IC de 95% por bootstrap percentil (10.000 reamostragens).

---

## 1. Resumo em cinco linhas

1. **PRIMÁRIA P2, significativa.** Com o limiar de proteção (a idade só zera se a silhueta mudar em 5 células ou mais), sobrevivem mais silhuetas distintas entre os bons do que no corrigido: SD de 8,16 contra 3,04, U = 2, p = 0,0087 (≤ 0,025 de Holm), δ = +0,89, HL = +4,99 [1,90; 7,58].
2. **PRIMÁRIA P1, nula.** Tirar a síntese e o genocídio (puro × atual) não muda a SD: p = 0,94, HL = −0,15 [−2,71; 5,43].
3. **Distância, SECUNDÁRIA e EMENDA, sem diferença entre os braços.** O melhor indivíduo de cada rodada anda de 20 a 35 m em todos os braços (S2-f: medianas de 25,7 m no limiar e 22,2 m no corrigido, p = 0,48). O limiar ganha diversidade **sem perda demonstrada** no melhor bicho.
4. **Ressalva EXPLORATÓRIA.** Parte das "silhuetas distintas" são micro-variações. Contando "famílias" de forma que diferem em 50 células ou mais, o limiar tem 2,9 contra 1,3 (p = 0,14). O limiar reduz a fixação da forma, mas não a resolve.
5. **Caos.** A nota de 12% dos corpos varia mais de 10% com uma perturbação de 10⁻⁹ na frequência. Isso está abaixo do gatilho de 20% da regra combinada: K = 1 continua para os filhos. O dano real é outro: indivíduos de **sorte** que nunca são reavaliados (§5).

---

## 2. Desenho (lembrete)

- **Base comum:** 4 braços × 6 sementes (6 a 11); planície, 10³, 20 s, μ = 25, força de 0,20, piso de 0,10, custos 1 / 0,35 / 0,2, AFPO com proteção, mutação variável e imigrante. Corte em B = 12.999 avaliações; janela da SD de 6.500 a 12.999.

| Braço | O que muda em relação à base |
|---|---|
| atual | nada |
| puro | sem síntese e sem genocídio |
| corrigido | síntese no Pareto (idade mediana), genocídio com paciência de 50, recorde auditado na CPU com K = 3 |
| limiar | o corrigido + `--protect-threshold 0.004` |

- **Validade técnica** [VERIFICADO]:
  - **Identidade:** as 4 rodadas do braço atual reproduzem bit a bit as rodadas antigas de mesma semente (`runs/e2_jobs.log`).
  - **Pareamento:** a geração 0 é idêntica entre os braços de mesma semente.
  - **Implementação do tratamento:** o limiar agiu como projetado, com reinícios de idade ÷ mutações de corpo = 0,49 contra 1,00 no corrigido (p = 0,0022; tabela S4).

---

## 3. Primárias (P1, P2) e conferência do script

| SD, por semente (6 a 11) | Valores | Mediana |
|---|---|---|
| atual | 4,18 / 1,82 / 1,57 / 9,73 / 2,59 / 1,84 | 2,21 |
| puro | 1,68 / 15,15 / 3,30 / 1,26 / 2,22 / 2,39 | 2,30 |
| corrigido | 1,71 / 6,34 / 1,49 / 2,04 / 6,45 / 4,04 | 3,04 |
| limiar | 9,18 / 10,13 / 7,13 / 11,33 / 5,11 / 7,02 | **8,16** |

| Comparação | U | p | Holm (α = 0,05, 2 testes) | δ | HL [IC 95%] |
|---|---|---|---|---|---|
| **P2, limiar × corrigido** | 2 | **0,0087** | rejeita (0,0087 ≤ 0,025) | +0,89 | **+4,99 [1,90; 7,58]** |
| **P1, puro × atual** | 17 | 0,94 | não rejeita | −0,06 | −0,15 [−2,71; 5,43] |

- **Conferência** [VERIFICADO]:
  - `analysis/e2_sd.py` dá esses números.
  - O HL do script (+4,99, calculado com as SDs sem arredondar) bate com o meu (+4,985, calculado com as SDs arredondadas em 2 casas): é a mesma conta.
  - A janela, o corte e o filtro de 50% seguem a régua §5.1 e §5.2.
  - O único desvio é desprezível: no braço puro, g_B tem exatamente 12.999 avaliações e entra na janela; nos outros, g_B passa de 12.999 e fica de fora (1 geração em ~250).
- **Robustez da P2** [VERIFICADO, EXPLORATÓRIA]:
  - com o filtro de 80% no lugar de 50%: 4,78 contra 1,93;
  - silhuetas da população inteira: 12,8 contra 5,7 (p = 0,015).

---

## 4. Secundárias e emendas

### 4.1 S1: trocas de silhueta da campeã (SECUNDÁRIA)
Número de silhuetas que ficaram em 1º lugar por 5 gerações seguidas ou mais, até g_B [VERIFICADO: `s1.py`].

| Braço | Valores | Mediana |
|---|---|---|
| atual | 5 / 3 / 5 / 9 / 9 / 5 | 5 |
| puro | 7 / 10 / 6 / 3 / 5 / 3 | 5,5 |
| corrigido | 6 / 10 / 3 / 5 / 7 / 7 | 6,5 |
| limiar | 10 / 6 / 12 / 11 / 5 / 7 | 8,5 |

- Limiar × corrigido: p = 0,27, δ = +0,42, HL = +2 [−1; 5]. Puro × atual: p = 1,00.
- **Leitura:** a direção é a mesma da P2, mas com n = 6 o efeito não é significativo.

### 4.2 S2: distância na CPU, K = 10 por translação (SECUNDÁRIA, pré-registrada)
- **Validação** [VERIFICADO]: em 600 de 600 indivíduos, a nota exata (n0) da S2 é igual à da S2-f.
- **Limitação** (adendo de 19/11): a translação quase não perturba a dinâmica, então a S2 equivale, na prática, à nota exata da CPU. É **o número que o site (WASM) mostra**, uma amostra reprodutível, e não a distância esperada do corpo.

| Maior média por rodada (m) | Valores | Mediana |
|---|---|---|
| atual | 28,74 / 31,53 / 32,85 / 20,21 / 30,89 / 20,27 | 29,81 |
| puro | 34,03 / 24,20 / 27,01 / 24,16 / 28,61 / 29,32 | 27,81 |
| corrigido | 20,82 / 22,81 / 31,13 / 21,47 / 27,36 / 21,30 | 22,14 |
| limiar | 34,92 / 27,09 / 20,39 / 24,85 / 29,36 / 22,98 | 25,97 |

- Limiar × corrigido: p = 0,48, HL = +2,1 [−2,5; 7,7]. Puro × atual: p = 0,94.
- EXPLORATÓRIAS: limiar × atual p = 0,94; limiar × puro p = 0,82.

### 4.3 S2-f: distância na CPU, K = 10 por perturbação de frequência (EMENDA de 19/11)
**Esta é a distância a usar na apresentação.** k = 0 é a avaliação exata; k = 1 a 9 usam a frequência × (1 + d), com |d| em [10⁻⁹; 10⁻⁸] [VERIFICADO: `apps/reeval/main.cpp`, cabeçalho e linha 430].

| Maior média por rodada (m) | Valores | Mediana |
|---|---|---|
| atual | 29,11 / 31,53 / 32,85 / 20,21 / 30,88 / 20,50 | 30,00 |
| puro | 34,03 / 24,21 / 27,01 / 24,16 / 28,61 / 29,35 | 27,81 |
| corrigido | 21,61 / 22,81 / 31,14 / 21,47 / 27,36 / 21,39 | 22,21 |
| limiar | 34,89 / 27,17 / 19,85 / 24,21 / 29,37 / 22,98 | 25,69 |

- Limiar × corrigido: p = 0,48, δ = +0,28, HL = +1,8 [−3,1; 7,5]. Puro × atual: p = 0,94, HL = −1,0 [−5,4; 6,7].
- **Os melhores de cada rodada são estáveis:** o CV do melhor fica entre 0 e 3,4%, e a S2 e a S2-f diferem em no máximo 0,8 m. Os números dos campeões são confiáveis.

**EXPLORATÓRIA: a mediana das 25 médias da população** (a qualidade "típica", não a do melhor):

| Braço | Valores | Mediana |
|---|---|---|
| atual | 22,87 / 19,52 / 26,74 / 13,12 / 14,67 / 16,20 | 17,86 |
| puro | 31,55 / 17,56 / 26,64 / 21,80 / 25,59 / 25,03 | **25,31** |
| corrigido | 15,38 / 20,94 / 31,13 / 20,30 / 11,42 / 7,92 | 17,84 |
| limiar | 23,99 / 19,35 / 18,71 / 14,95 / 22,88 / 17,68 | 19,03 |

- Limiar × puro: p = 0,093, HL = −6,0 [−9,5; −0,3]. Puro × atual: p = 0,13.
- **Leitura** [INFERÊNCIA]: a população do puro (sem genocídio e sem síntese) é, em média, mais rápida. A dos outros braços carrega os recém-chegados do genocídio e, no limiar, formas diferentes ainda pouco ajustadas. É o custo esperado da diversidade. **Não afeta o melhor bicho.**

### 4.4 S4: mecanismos (descritivas) [VERIFICADO: `s4.py`, até g_B]

| Medida (mediana dos braços) | atual | puro | corrigido | limiar | Limiar × corrigido |
|---|---|---|---|---|---|
| reinícios de idade ÷ mutações de corpo | 1,00 | 1,00 | 1,00 | **0,49** | p = 0,0022 |
| genocídios | 14,5 | 0 | 5 | 4,5 | p = 1,00 |
| sínteses vivas por geração | 2,4 | 0 | 2,5 | 2,0 | p = 0,59 |
| corpos distintos (com material e fase; janela) | 22,9 | 25,0 | 22,5 | 21,9 | p = 0,70 |
| silhuetas distintas, população inteira (janela) | 6,5 | 2,6 | 5,7 | 12,8 | p = 0,015 |
| auditorias do recorde aceitas / rejeitadas (soma das 6 sementes) | — | — | 153 / 137 | 131 / 141 | — |

- Quase todos os indivíduos têm **corpos completos** distintos em todos os braços (22 a 25 de 25). O que fixa é a **silhueta**: a variação fica no material e na fase. É exatamente o canal que o limiar ataca.
- **A paciência de 50 reduziu o genocídio** de 14,5 para ~5 por rodada. Mesmo assim, ele continua disparando, então o operador do professor continua demonstrado.
- **"Inflação" do 1º pela GPU** (a nota da GPU menos a média da S2-f do 1º da população perto de g_B; EXPLORATÓRIA):
  - limiar: −0,5 / 1,1 / **11,3** / 3,3 / **7,4** / 0,0 m;
  - corrigido: 1,2 / 0,0 / 0,1 / 1,1 / 0,2 / 1,3 m;
  - p = 0,49.
  - **Hipótese [INFERÊNCIA]:** sem limiar, o indivíduo de sorte gera a cada geração "filhos repintados" de idade 0, e cada filho é uma avaliação nova. A sorte dele é testada de novo pela descendência. Com o limiar, esses filhos herdam a idade, e o sortudo fica com a nota antiga por mais tempo (o fantasma de 199 gerações da lim_s8). Se a hipótese se confirmar, **o limiar precisa vir junto com a reavaliação dos sobreviventes** (§5).

### 4.5 Famílias de forma (EXPLORATÓRIA, do relatório de 19/11)
- **Método:** grafo de distância de Hamming da ocupação (≤ r células), com componentes por ligação simples, sobre os bons dos snapshots de 250 a 470.

| Raio | limiar | corrigido | p |
|---|---|---|---|
| r = 10 | 6,1 | 2,0 | 0,028 |
| r = 50 | 2,9 | 1,3 | 0,14 |
| r = 100 | 1,4 | 1,1 | 0,07 |

- A E2_lim_s8 tem 7 silhuetas e **uma família**.
- Na replicação da campanha longa, as famílias com r = 10 e r = 50 são secundárias pré-registradas.

### 4.6 S3: não rodou (o protocolo está na §6)

---

## 5. Caos e o K das próximas campanhas (decisão)

**Os dados** [VERIFICADO]:
- **Nova MEDICAO_CAOS** (frequência, 50 genomas das rodadas antigas): CV > 10% em 18% (9 de 50; IC de Wilson ≈ 10 a 31%) e CV > 25% em 12%. Entre os top 5, 12%; entre os sorteados, 25%.
  - 6 dos 9 casos estão na T2_a20_f10_s6, que é a **mesma** rodada da E2_atual_s6 (o portão de identidade provou que os `log.csv` são iguais).
  - A S_nobi_s8 (a mesma rodada da E2_atual_s8) tem os casos de **fragilidade**: corpos de 800 a 900 voxels que viram inválidos ("velocidade impossível") com a perturbação.
- **A S2-f é uma amostra 12 vezes maior e mais representativa:** 597 indivíduos válidos das 24 populações do E2 perto de g_B, com K = 10 cada.
  - CV > 10% em **12,1% [IC 9,7; 14,9]**; CV > 25% em 5,9%.
  - Entre os 5 melhores pela GPU, **6,7% [3,4; 12,6]**; entre os outros, 13,4%.
  - Por braço: atual 22/149, puro 9/150, corrigido 15/150, limiar 26/148.
  - Nota da GPU menos a média da S2-f: mediana de +0,07 m, média de +0,90 m, p90 de +2,9 m.

**Decisão:**
1. **K = 1 continua para cada filho.** A regra pré-combinada ("mais de 20% com CV > 10% → K = 3 em toda avaliação") **não é acionada**: 18% na amostra pequena e 12,1% na grande, cujo IC exclui 20%. K = 3 em tudo triplicaria a GPU para corrigir um problema que atinge ~12% dos corpos e ~7% dos melhores.
2. **O dano real, e o que corrigir:** é o indivíduo de **sorte que nunca é reavaliado**. No AFPO, a nota do pai é herdada para sempre; foi isso que manteve o fantasma da lim_s8 por 199 gerações (11,3 m de inflação). A correção é a **reavaliação dos sobreviventes**:
   - a cada geração, cada sobrevivente ganha uma avaliação nova, com outra perturbação de frequência (na GPU, pelo mecanismo do `--gpu-replicas`, com um d diferente por geração);
   - a nota dele passa a ser a média das avaliações acumuladas;
   - custa ≈ +μ avaliações por geração (≈ 2× por geração), mas só o sortudo perde, e os estáveis não mudam;
   - é o mesmo código de que o terreno precisa (pista nova a cada geração, pais reavaliados; AUDITORIA_ESTRATEGIA §3).
3. **A auditoria do recorde passa a perturbar a frequência** (K = 3, |d| em [10⁻⁹; 10⁻⁸]) em vez de transladar. São ~10 linhas no `robustNotes` (a recomendação 1 do Coder), atrás de uma opção.
4. **Validar antes da campanha final:**
   - novo braço "limiar + reavaliação + auditoria por frequência", sementes 12 a 17, orçamento B = 12.999 avaliações (~250 gerações, porque as avaliações por geração dobram);
   - controle = as LG_lim (sementes 12 a 17) cortadas em B, que é o mesmo algoritmo do limiar;
   - métricas: SD, famílias com r = 50, S2-f e inflação do 1º;
   - custo ≈ 6 × 13 mil avaliações ≈ **14 h de GPU**, depois que a campanha longa terminar;
   - ressalva a declarar: com o mesmo orçamento, o braço novo faz metade das gerações.
5. **A T2 e a S_nobi_s8 não se excluem de nada.** Elas **são** as E2_atual_s6 e E2_atual_s8, dados legítimos do E2, e a régua não prevê exclusão. Elas ficam como estudos de caso:
   - a T2/atual_s6 é uma população em regime caótico: 60% dos seus genomas têm CV > 10%, e os top 5 também;
   - a S_nobi_s8 mostra fragilidade dos corpos gigantes perto do limite de 25 m/s do anti-trapaça.
   - **Para o site e o vídeo:** usar só criaturas com CV < 5% na S2-f. As frágeis e as caóticas podem ir para os "bloopers". Uma questão para depois: o limite de velocidade é físico ou corta corpos grandes legítimos?

---

## 6. Protocolo e comandos da S3

- **A régua (§5.2):** "os 5 melhores corpos distintos (por S2), entre todas as populações salvas até g_B: ramificação, pés no chão (CPU) e altura ÷ comprimento".
- **Com a emenda de 19/11,** "por S2" passa a ser "por S2-f".
- **Recomendo dois estágios, e não o "top 15 pela nota da GPU":**
  - O `--top N` sozinho pré-seleciona pela **nota registrada da GPU** [VERIFICADO: main.cpp:299–303]. É justamente a nota inflada pela sorte, e os fantasmas tomariam vagas. Na lim_s8, a linhagem do fantasma ocuparia o topo.
  - Com dois estágios, o pré-filtro é a CPU (K = 1), uma amostra independente da sorte que a GPU teve.

**Estágio 1:** K = 1 (a avaliação exata) em **todas** as silhuetas distintas de todas as populações salvas até g_B.
- São 5.652 silhuetas [VERIFICADO: `--dry-run`, sem simulação] e ~3,1 h de CPU livre com 2 threads; com a máquina carregada, ~4 a 6 h [INFERÊNCIA].
```
nice -n 19 runs/bin_reeval/genese-reeval-f runs/E2_{lim,corr,puro,atual}_s{6..11} --gens all --dedupe-silhouette --k 1 --out s3_k1.csv --threads 2
```

**Estágio 2:** K = 10 com perturbação de frequência, mais os pés, nas 15 melhores silhuetas de cada rodada **pela CPU do estágio 1**.
- A ordem do código é: deduplicar, ordenar pelo `--rank-by` e só então cortar com o `--top` [VERIFICADO: main.cpp:281–324].
- São 24 × 15 × 11 ≈ 3.960 simulações, ~2,2 h livres ou ~3 a 4 h carregadas. Saída: `s3f_k10.csv`.
```
nice -n 19 runs/bin_reeval/genese-reeval-f runs/E2_{lim,corr,puro,atual}_s{6..11} --gens all --dedupe-silhouette --rank-by s3_k1.csv --top 15 --k 10 --perturb freq --feet --threads 2
```

**Análise:**
- De cada rodada, as **5 silhuetas** de maior média em `s3f_k10.csv`. Por rodada, a média de cada medida (ramificação, altura ÷ comprimento, pés).
- Comparações limiar × corrigido e puro × atual, rotuladas **SECUNDÁRIAS**.
- O `analysis/e2_s2s3.py` hoje lê `s3_k10.csv`: o Coder precisa apontá-lo para `s3f_k10.csv` (ou acrescentar um `--file`).
- **EXPLORATÓRIA, depois:** as 5 melhores **famílias** (r = 50), para que 5 micro-variações da mesma forma não contem como 5 corpos. Posso fazer isso a partir dos genomas, sem simulação.

**Ressalvas:**
- Por silhueta, o `--dedupe-silhouette` mantém o indivíduo de maior nota da GPU [VERIFICADO: main.cpp:281–297]. As medidas de forma (ramificação, altura ÷ comprimento) dependem só da silhueta, mas os pés e a distância dependem do material e da fase. É um viés pequeno e igual nos 4 braços.
- A população g000 (aleatória) também entra, como manda a régua ("todas as populações salvas até g_B").
- O executável congelado `genese-reeval-f` não tem o fonte commitado; não verifiquei que o binário corresponde ao `apps/reeval/main.cpp` atual [NÃO VERIFICADO]. Recomendo gravar o md5 dele no DIARIO.

---

## 7. Leitura: o que se pode e o que não se pode dizer

**Pode dizer:**
- "A proteção do estreante, do jeito que estava (qualquer troca de material zerava a idade), contribui para a fixação da forma. Com um limiar que só protege mudanças de silhueta, sobrevivem cerca de 2,7× mais silhuetas distintas entre os bons (p = 0,0087, corrigido por Holm), **sem perda demonstrada** na distância do melhor indivíduo."
- "A síntese e o genocídio, como estavam, não explicam a fixação."
- "O melhor bicho de cada rodada anda de 20 a 35 m em 20 s. Esse número é estável a perturbações (CV < 3,4%) e é o que o site reproduz."

**Não pode dizer:**
- "O limiar **resolve** a fixação." No nível de famílias de forma (50 células), o efeito é de 2,9 contra 1,3 e não é significativo; todas as populações têm de 1 a 3 famílias.
- "Os operadores do professor não têm efeito." P1 é nula com n = 6: "não significativo" não é "sem efeito".
- "O limiar anda tanto quanto os outros." A ausência de diferença não prova igualdade: o IC do HL da S2-f contra o corrigido vai de −3,1 a +7,5 m. A replicação na campanha longa reforça ou não.
- Qualquer distância tirada da GPU ou do `robust_record`.

**Para o objetivo do Felipe** ("bichos com cara de bicho, muita variabilidade"): o limiar é um passo certo, mas pequeno. A variedade de "modelos" de corpo continua baixa em todos os braços. O próximo salto vem da qualidade-diversidade com eixos de forma (E3, MAP-Elites) e/ou de uma população maior, não de mais ajustes no AFPO [INFERÊNCIA].

---

## 8. Em linguagem simples (para o Felipe apresentar)

**A pergunta do E2.** "Por que nossos bichos ficam todos com a mesma forma?" Testamos quatro versões do algoritmo, seis vezes cada (com seis "sorteios" iniciais diferentes), e contamos quantas formas diferentes sobrevivem entre os bons.

**A categoria estreante.** O AFPO funciona como um campeonato com categoria de estreantes. Um bicho "novo" compete só com outros novatos, para ter tempo de amadurecer antes de enfrentar os veteranos.
- **O defeito:** bastava trocar o material de um único voxel (é como **repintar um carro**) para ganhar a vaga de estreante. As vagas da categoria eram ocupadas por cópias repintadas do mesmo carro, e os modelos realmente novos não tinham lugar.
- **O limiar:** agora, só ganha a vaga de estreante quem muda a **carroceria**, a silhueta, em pelo menos 5 cubinhos.
- **O resultado:** comparando as rodadas de uma versão com as da outra, nos 36 pares possíveis, a versão com limiar teve mais formas em 34. A chance disso ser sorte é de menos de 1%. E os bichos não ficaram mais lentos.
- **O limite honesto:** muitos desses "modelos novos" são o mesmo carro com um para-choque diferente. Se só contarmos como diferentes as formas que mudam bastante, o ganho fica menor e incerto. Melhoramos, mas ainda não temos um zoológico.

**Os operadores do professor.** A síntese é "o consenso da população"; o genocídio, "recomeçar quando tudo trava". Tirá-los **não** mudou a diversidade. Então eles não eram os culpados. Com 6 rodadas por versão, não dá para dizer que eles não fazem nada; dá para dizer que não são a causa principal.

**O bicho-fantasma e o caos.** Alguns bichos são como uma **moeda equilibrada na borda**: mudar o ritmo do músculo em um bilionésimo faz ele andar 2 m ou 11 m. A física não está errada; o movimento é caótico, como o "efeito borboleta" da previsão do tempo.
- **O problema:** o algoritmo mede cada bicho **uma vez só**. Um bicho que teve sorte nessa única prova fica com a nota alta para sempre, como um **aluno que tirou 10 numa prova e nunca mais fez outra**. Numa das rodadas, um desses "fantasmas" (21 m na prova dele, 1,75 m na prova de verdade) ficou em primeiro por 199 gerações.
- **O teste antigo** de "essa nota é confiável?" fazia o equivalente a **mudar o aluno de carteira**: não mudava nada, então todos pareciam confiáveis. O teste novo **muda a prova** (perturba o ritmo em um bilionésimo), e aí o fantasma aparece.
- **A boa notícia:** os campeões finais são quase todos alunos de verdade. A nota deles muda menos de 3,4% com a prova nova, então os números que mostramos estão certos.
- **A correção planejada:** de tempos em tempos, refazer a prova dos sobreviventes e usar a média.

**Os números da apresentação.** As distâncias vêm sempre da CPU, com 10 provas por bicho (a S2-f), e nunca da GPU. É o mesmo número que o site, em WebAssembly, reproduz exatamente.

---

## 9. Pendências e perguntas
1. **S3:** rodar os dois estágios (§6) e depois a versão exploratória por famílias.
2. **Coder:**
   - a reavaliação dos sobreviventes e a auditoria por frequência, atrás de opções, com teste de identidade com as opções desligadas;
   - apontar o `e2_s2s3.py` para o `s3f_k10.csv`;
   - gravar o md5 dos executáveis congelados no DIARIO.
3. **Felipe:** o experimento de validação de 14 h de GPU (§5, item 4) entra logo depois da campanha longa e antes do terreno?
4. **Campanha longa:** as 4 rodadas terminadas (LG_lim e LG_corr das sementes 12 e 13) estão com a configuração certa [VERIFICADO: `config.txt`]. As da semente 14 estão em andamento. O ritmo real é mais rápido que o estimado (~10,6 h para 1.500 gerações do limiar). **Não analisei nada dos dados dela**, para não contaminar a replicação.
5. **PROJETO_TECNICO:** atualizar a frase "erro GPU × CPU de 4%" e a §15 (simetria, sensibilidade caótica) com os números deste relatório.

---

## 10. S3, forma dos 5 melhores corpos distintos (fechamento, 22/11)

**O que rodou:** o protocolo da §6, em dois estágios.
- **Estágio 1:** K = 1 em todas as 5.652 silhuetas distintas das populações salvas até g_B.
- **Estágio 2:** K = 10 com perturbação de frequência, mais os pés, nas 15 melhores de cada rodada.
- **Conferido** [VERIFICADO]:
  - os 24 `s3f_k10.csv` têm 15 linhas cada;
  - reexpressei os 360 genomas a partir das populações salvas, e o número de voxels confere com o CSV em todos (`bits.cpp`, `s3fam.py`, scratchpad).

**Resultado (SECUNDÁRIA pré-registrada, régua §5.2; sem correção).** Médias, por rodada, das 5 silhuetas de maior média K = 10 [VERIFICADO: `python3 -I analysis/e2_s2s3.py`]:

| Medida (mediana de 6 rodadas) | atual | puro | corrigido | limiar | Limiar × corrigido | Puro × atual |
|---|---|---|---|---|---|---|
| ramificação (1 − V ÷ casco) | 0,241 | 0,233 | 0,236 | 0,187 | p = 0,24, δ = −0,44 | p = 0,59 |
| altura ÷ comprimento | 0,95 | 1,00 | 0,91 | 0,99 | p = 1,00 | p = 1,00 |
| pés no chão (CPU) | 3,3 | 3,3 | 3,8 | 5,7 | p = 0,48, δ = +0,28 | p = 0,82 |

**Versão por famílias (EXPLORATÓRIA).** Para que micro-variações da mesma forma não contem como corpos diferentes:
- os 15 candidatos de cada rodada foram ordenados pela média;
- uma silhueta só entra se diferir em mais de 50 células de todas as já escolhidas;
- as medidas foram tiradas das 5 primeiras famílias, ou de menos, se não houver 5.

| Medida (mediana) | atual | puro | corrigido | limiar | Limiar × corrigido |
|---|---|---|---|---|---|
| famílias entre as 15 melhores | 3,5 | 3,0 | 3,0 | 4,5 | p = 0,31 |
| ramificação | 0,218 | 0,231 | 0,282 | 0,198 | p = 0,13, HL = −0,10 |
| pés | 2,6 | 4,0 | 3,6 | 5,2 | p = 0,49 |

**Um achado descritivo que importa para a "cara de bicho"** [VERIFICADO: caixa envolvente dos 120 corpos top 5]:
- **todos** encostam nas duas paredes da grade em pelo menos um eixo;
- 41 encostam em dois eixos;
- **38 (32%) ocupam a caixa inteira de 10 × 10 × 10**.
- As rodadas do E2 usaram `centerFalloff = 0` [VERIFICADO: `config.txt`]. **Os melhores corpos ainda são "cortados" pelas paredes da grade.** É o mesmo diagnóstico de 10/11, que continua sem correção na evolução.

**Leitura:**
- Nenhuma diferença de forma entre os braços com n = 6.
- A direção da ramificação é a **oposta** à esperada: o limiar tem corpos um pouco **menos** ramificados (p = 0,24, e p = 0,13 por famílias).
- A diversidade extra do limiar **não** se traduz, nestas medidas, em corpos mais "animais" (mais ramificados, com mais membros). O que limita a forma parece ser a representação e a grade (o corpo enche a caixa), e não o canal de idade [INFERÊNCIA].
- **Recomendação:** um experimento barato de forma, sem distância, antes da campanha final: queda radial (`--falloff`) e/ou grade 12³ a 14³, com as famílias com r = 50 e a ramificação como métricas, e a mesma régua. Só para a planície.

**Em linguagem simples:** medimos "quanto o bicho tem de braços e pernas" (a ramificação: quanto da caixa que embrulha o bicho fica vazia) e "em quantos pés ele pisa". As quatro versões do algoritmo dão bichos igualmente "encaroçados". E um terço dos melhores bichos enche a caixa inteira de 10 × 10 × 10, como um pão que cresceu até as bordas da forma. Para ter membros, provavelmente é preciso mudar a forma (a grade) ou o jeito de desenhar o corpo, e não a regra da categoria estreante.
