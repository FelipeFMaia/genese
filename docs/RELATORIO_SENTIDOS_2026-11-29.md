# Relatório da campanha dos sentidos: análise e veredito (O Auditor, 2026-11-29)

> Régua pré-registrada: `docs/PLANO_SENTIDOS_2026-11-27.md` §5.3 a §5.7, com as condições C1 a C4 de `docs/AUDITORIA_SENTIDOS_2026-11-27.md`. A aprovação do Felipe está no DIARIO de 27/11.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**. Toda nota deste relatório é de **CPU double**, regra V2, pista espelhada, nota = |dx| em metros. Não usei a GPU para nenhuma nota, só para a conferência float × double (§6). Não alterei código do núcleo nem o git.
> CSVs: `runs/sentidos_analise/CF/` e `runs/sentidos_analise/CO/s12|s13/`. Scripts e a cópia da ferramenta com as colunas de trabalho (fora do git): `runs/sentidos_analise/scripts_auditor/` (`cf_analise.py`, `co_analise.py`, `resumo.py`, `terreno_cpu_w.cpp`).

---

## 0. Em meia página

**O cérebro ajudou?** Ajudou nos 3 corpos, mas **a régua não passa por inteiro**.
- O ganho foi de +29%, +62% e +15%, com mediana de **+29%**.
- Os critérios (i), (ii) e (iii) passam.
- O critério **(iv)** falha no corpo s13: só 80% das simulações do cérebro no banco foram válidas, e o mínimo era 90%.
- Pela leitura do DIARIO ("ganho ≥ 20% **nos 3** corpos"), o s14 também falha, com +15%.
- **Veredito: NÃO APROVADO pela régua.** A frase permitida é descritiva: "o cérebro melhorou o bicho nos 3 corpos testados, de 15 a 62%, mas em um deles à custa de 20% de simulações quebradas".

**Ele usa a visão?** **Não.** Com a visão trocada pela de uma pista plana, a nota cai 7,6% (s12), **sobe** 14,7% (s13) e cai 6,5% (s14). A régua pedia queda ≥ 20% nos 3 corpos.
- Já o cérebro desligado (δ = 0) derruba a nota em 40%, 55% e 30%. **O cérebro trabalha, mas não pela visão.**
- O ganho aparece ainda maior na **pista plana** (×2,3; ×2,8; ×2,3).
- **[INFERÊNCIA]** O que o cérebro aprendeu é, sobretudo, uma **marcha melhor** (malha fechada com o próprio corpo, ou só uma onda mais rica), e não uma resposta ao obstáculo visto. A ablação "sem sentidos" não foi rodada, então não dá para separar sentir de onda.

**Coevolução (CO):** o SENS ficou **abaixo** do TR cego nas 2 sementes, no banco novo: −8% (s12) e −18% (s13). Nas SENS, desligar o cérebro quase não muda a nota (−13% e +7%): o cérebro mal foi usado.

---

## 1. O que entrou e como conferi

| bloco | rodadas | executável | conferência |
|---|---|---|---|
| CF | `CF_cego_s1{2,3,4}`, `CF_cerebro_s1{2,3,4}`, 400 gerações, sementes 112 a 114 | `runs/bin_sentidos_cf` | `exeMd5=860673b1…` nos 6 `config.txt` e `md5sum -c experiments/sentidos_cf.md5` OK [VERIFICADO]. Os dois braços de cada corpo diferem só em `name`, `brainOn` e no bloco `brain.*` [VERIFICADO: diff]. Os **1.025 indivíduos** de todas as populações salvas de cada rodada têm o corpo do arquivo (224/27; 499/430; 500/450 voxels/músculos) [VERIFICADO: varredura dos `population_g*.jsonl`]. As rodadas de `runs/_invalidos/` não entraram. |
| CO | `SENS_s12`, `SENS_s13` (540 gerações, `--brain media`) × `TR_s12`, `TR_s13` | `runs/bin_sentidos` | `exeMd5=500b0919…` e `md5sum -c experiments/sentidos.md5` OK. O diff TR × SENS mostra só nome, proveniência e as linhas do cérebro. A geração 0 é idêntica à do TR nas 2 sementes (log sem `seconds`) [VERIFICADO]. |

**Ferramenta (C4).**
- Usei `analysis/terreno_cpu.cpp` compilado contra a biblioteca **congelada** de cada bloco: a do `bin_sentidos_cf` para o CF e a do `bin_sentidos` para a CO.
- Para medir o trabalho muscular (achado 1 da auditoria), fiz uma cópia **fora do repositório** que só acrescenta duas colunas no fim, `trabalho` e `cot`. As 16 primeiras colunas saíram **idênticas** às da ferramenta padrão (B0_s12, 20 pistas) [VERIFICADO: `diff`].
- **O md5 do CF serve?** Entre o congelado da CO e o do CF, o código só muda em `runAfpo`/`InnovationTracker::reserveFor` (neat.cpp, cppn.cpp/hpp) [VERIFICADO: `git diff 2820c5f HEAD -- core`]. Nada muda na avaliação. As duas bibliotecas dão notas **bit a bit iguais** num genoma cego e num com cérebro (4 pistas cada) [VERIFICADO].
- A ferramenta com cérebro reproduz o estágio 2 antigo do TR, 10/10 notas com 17 dígitos em cada semente [VERIFICADO: `TR_conf_banco01.csv` × `runs/terreno_analise/s1x/TR_estagio2.csv`].
- O cérebro está de fato ligado na ferramenta: a lesão δ = 0 muda as notas [VERIFICADO: §3].

**Procedimento (como pré-registrado).**
- **CF:**
  - estágio 1: todos os genomas distintos (por conteúdo) das populações g380, g390 e g399, nas pistas 60–64 do banco (61 a 70 por rodada);
  - estágio 2: os 5 melhores nas pistas 40–59;
  - B0: o corpo inicial, nas mesmas 40–59;
  - lesões dos 5 do cérebro: visão de pista plana, δ = 0, tato zerado, mensagens zeradas.
- **CO:** o procedimento do `terreno_campanha.py` aplicado às SENS (corte g_2B, uma silhueta por representante, estágio 1 na pista 20, os 15 melhores no banco 0–19, os 5 melhores). Os 5 do TR são os da análise de 26/11. Os dois braços foram medidos também no banco novo 40–59.
- **Desvios declarados:**
  - nota na plana do CF com **K = 1** (só a exata, k = 0), por custo; na CO, K = 10, como no terreno;
  - lesões de tato e mensagens também na CO, só descritivas.

---

## 2. Corpo fixo (CF): a primária

Média dos 5 escolhidos nas 20 pistas 40–59 (100 simulações por célula; inválida conta 0).

| corpo | B0 (início) | CF-cego | CF-cérebro | D = cérebro − cego | ganho | válidas cego / cérebro | pistas com cérebro > cego | IC 95% do ganho (bootstrap nas 20 pistas) |
|---|---|---|---|---|---|---|---|---|
| s12 (id 5715, 224 voxels) | 4,70 | 5,46 | **7,03** | +1,57 m | **+28,8%** | 96% / **92%** | 13/20 | [+10%, +54%] |
| s13 (id 11986, 499 voxels) | 4,70 | 5,92 | **9,58** | +3,66 m | **+61,9%** | 97% / **80%** | 18/20 | [+39%, +86%] |
| s14 (id 14494, 500 voxels) | 4,18 | 5,32 | **6,10** | +0,78 m | **+14,7%** | 88% / **91%** | 12/20 | [−3%, +39%] |

[VERIFICADO: `runs/sentidos_analise/CF/*_banco.csv`; contas em `resumo.py`]

**Secundárias**, com os mesmos 5 e as mesmas 20 pistas:

| corpo | obstáculos vencidos por pista (B0 / cego / cérebro) | maior cerca [cm] | maior degrau [cm] | pista plana, K = 1 (B0 / cego / cérebro) | trabalho por metro [kJ/m] (cego / cérebro) |
|---|---|---|---|---|---|
| s12 | 2,55 / 3,04 / **4,20** | 12,0 / 13,1 / **14,7** | 11,4 / 13,2 / 13,4 | 1,50 / 3,70 / **8,67** | 27,8 / **21,4** |
| s13 | 2,70 / 3,55 / **5,97** | 11,2 / 12,2 / **15,1** | 10,5 / 13,2 / 13,4 | 8,91 / 7,37 / **20,92** | 186,7 / **153,6** |
| s14 | 2,20 / 3,31 / **3,58** | 11,2 / 12,9 / 12,2 | 10,5 / 12,4 / 12,4 | 7,88 / 4,32 / **10,00** | 448,5 / **292,0** |

**Leitura pela régua (§5.7):**
- (i) D > 0 nos 3 corpos: **passa**.
- (ii) mediana dos ganhos ≥ 20%: **passa** (28,8%).
- (iii) cérebro > B0 nos 3: **passa**.
- (iv) validade ≥ 90%: **falha no s13** (80%).
  - Motivos no s13: 17 "voxel invertido" e 3 NaN em 100 simulações (o cego teve 2 e 1).
  - Tirar o pior indivíduo (id 10369, 10/20 válidas) não salva o critério: os outros 4 ficam com 87,5%.
- Pela leitura "≥ 20% em cada corpo" (DIARIO e o pedido): **falha também no s14**.
- **Resultado: a régua não passa.** O efeito tem a mesma direção nos 3 corpos, mas um deles fica abaixo do limiar, que é do tamanho da diferença entre o 1º e o 5º escolhidos, e outro é frágil.

**Contra a objeção "anda mais porque gasta mais".** O braço do cérebro gasta **menos trabalho por metro** nos 3 corpos (−23%, −18%, −35%) [VERIFICADO: colunas `trabalho`]. No s12, o trabalho total é praticamente igual (163 × 158 kJ) e a distância é 29% maior. No s13, gasta 62% mais em trabalho total.
- [INFERÊNCIA] Não é "mais energia injetada" de forma pura, mas isso não separa "sentir" de "onda melhor".

---

## 3. Lesões (CF, os 5 do cérebro, banco 40–59)

Queda = (intacto − lesionado) ÷ intacto. Negativo significa que a nota **subiu** com a lesão.

| corpo | intacto | **visão de pista plana** (pré-registrada) | δ = 0 (cérebro desligado) | tato zerado | mensagens zeradas |
|---|---|---|---|---|---|
| s12 | 7,03 | 6,50 (**7,6%**; IC [−8%, +22%]) | 4,20 (**40,2%**) | 6,19 (12,0%) | 5,32 (24,3%) |
| s13 | 9,58 | 10,99 (**−14,7%**; IC [−33%, 0%]); válidas sobem de 80% para 92% | 4,30 (**55,1%**) | 9,25 (3,5%) | 8,00 (16,5%) |
| s14 | 6,10 | 5,70 (**6,5%**; IC [−8%, +20%]) | 4,26 (**30,2%**) | 6,07 (0,5%) | 5,73 (6,0%) |

[VERIFICADO: `CF_cerebro_s1x_banco_{visao,delta,tato,mensagens}.csv`]

- **"Usa a visão" (C1: queda ≥ 20% nos 3): NÃO.** Fica abaixo do limiar nos 3 corpos, e no s13 a cegueira até ajuda.
- **O cérebro trabalha:**
  - com δ = 0 a nota volta para ~4,2 a 4,3 m, perto do B0 e **abaixo** do CF-cego;
  - [INFERÊNCIA] o ritmo do braço do cérebro não melhorou sozinho, e todo o ganho está no δ.
- As mensagens importam um pouco no s12 (24%). O tato quase não importa. São descritivas: zerar tira a rede da distribuição em que ela evoluiu.
- O que **não** foi lesionado: estiramento, velocidade local, altura sobre o chão, equilíbrio, rumo, relógio e memória. **[INFERÊNCIA]** O ganho pode vir da propriocepção (malha fechada com o próprio corpo) ou de uma onda mais rica sem nenhum sentido. Só a ablação "CF-sem-sentidos" separa as duas coisas.

---

## 4. Coevolução (CO): SENS × TR (descritiva, n = 2)

| medida | s12 TR | s12 SENS | s13 TR | s13 SENS |
|---|---|---|---|---|
| **banco novo 40–59**, média dos 5 [m] | **2,88** | 2,66 (−7,7%) | **3,79** | 3,10 (−18,2%) |
| banco 0–19 (o que escolheu os 5) [m] | 3,27 | 2,93 | 3,98 | 3,71 |
| pista plana, K = 10 [m] | 3,51 | 3,83 | 6,20 | 5,65 |
| obstáculos vencidos por pista (40–59) | 1,56 | 1,15 | 2,31 | 1,27 |
| maior cerca / maior degrau (40–59) [cm] | 12,0 / 13,2 | 10,9 / 10,5 | 12,2 / 12,4 | 11,2 / 12,2 |
| válidas (40–59) | 96% | 95% | 88% | 97% |
| trabalho por metro [kJ/m] | 124 | 178 | 315 | 64 |
| ramificação (mediana dos 5) | 0,32 | 0,16 | 0,11 | **0,46** |
| voxels dos 5 | 133–276 | 115–792 | 406–1000 | 152–306 |
| osso (fração) dos 5 | 0,05–0,83 | 0,00–0,88 | 0,00–0,09 | 0,00–0,88 |
| população até o corte: ramificação / osso (medianas) | 0,23 / 0,91 | 0,26 / 0,88 | 0,24 / 0,00 | **0,48 / 0,81** |

[VERIFICADO: `runs/sentidos_analise/CO/s1x/*`; TR: `runs/terreno_analise/s1x/`]

**Lesões nos 5 das SENS** (banco 40–59):

| semente | visão | δ = 0 | tato | mensagens |
|---|---|---|---|---|
| s12 | −14,5% | 12,7% | −13,7% | 7,1% |
| s13 | −10,1% | −7,2% | −9,2% | −2,8% |

- [INFERÊNCIA] Na coevolução, o cérebro quase não foi usado. Ele recebe só 25% das mutações e compete com a mudança de corpo, que é a que zera a idade e é protegida.
- A s13 das SENS foi para corpos **pequenos, ramificados e de osso**, ao contrário do TR_s13 (grandes, de músculo, sem osso). Com n = 1 por semente e trajetórias que divergem desde o primeiro filho de cérebro, **isso não é efeito do cérebro**: é outra história evolutiva.
- Nada da CO entra como afirmação de efeito (régua).

---

## 5. Sanidade: NaN, explosão e inválidas (o aviso do corpo s13)

**Treino (GPU float, `log.csv`, 20.374 simulações por rodada):**

| rodada | inválidas | NaN/explosão |
|---|---|---|
| s12 cego / cérebro | 1,9% / 2,1% | 0 / 2 |
| s13 cego / cérebro | 8,4% / 7,3% | 12 / 11 |
| s14 cego / cérebro | 5,6% / 6,0% | 9 / 0 |

- O resto é "voxel invertido" [VERIFICADO: última linha dos `log.csv`].
- **Os NaN não afetam a conclusão:** são ≤ 0,06% das simulações e aparecem igual nos dois braços.
- **A taxa de inválidas do s13 importa, mas por outro motivo.** No banco (CPU double), o cérebro do s13 tem 20% de inválidas, contra 7,3% no treino. A causa está na §6: são simulações que a GPU dava como válidas e a CPU não. É o risco R3 do plano (a malha fechada amplifica a diferença float × double), materializado num corpo.

---

## 6. Concordância float × double (os 5 escolhidos, pistas 40–49)

Feita com `runs/bin_sentidos_cf/genese-gpu-check --track-seeds`. A coluna da CPU sai **igual** à do `terreno_cpu` em 300/300 simulações [VERIFICADO].

| rodada | validade igual | válida na GPU e inválida na CPU | \|nota GPU − CPU\|, mediana |
|---|---|---|---|
| s12 cego / cérebro | 47/50 / 49/50 | 3 / 1 | 41% / 19% |
| s13 cego / cérebro | 45/50 / **33/50** | 2 / **11** | 51% / 14% |
| s14 cego / cérebro | 44/50 / 44/50 | 6 / 4 | 48% / 17% |

- O critério do piloto, "concordância de validade ≥ 90%", **falha no s13 com cérebro (66%)**.
- A nota de uma simulação isolada difere muito entre float e double nos dois braços (caos, já conhecido). [INFERÊNCIA, a conferir] A diferença é **menor com cérebro**, e a malha fechada pode estar amortecendo o caos.
- **A evolução na GPU selecionou, no s13, cérebros que são válidos em float e quebram em double.**

---

## 7. Ressalvas (para ler antes de citar qualquer número)

1. **Uma rodada por braço e por corpo.** Os intervalos acima só medem a amostra de pistas, não a variação entre rodadas evolutivas. Com 3 corpos, o teste de sinal tem p mínimo de 0,125 (§5.7.3). **Não há significância possível; tudo é descritivo.**
2. **A régua não passou** (s13 frágil; s14 abaixo de 20% pela leitura do DIARIO). Há ainda uma ambiguidade a registrar: o plano §5.7 pede "mediana ≥ 20%", e o DIARIO e o pedido falam em "≥ 20% nos 3". Pelas duas leituras, a régua falha.
3. **Sem a ablação "sem sentidos", não dá para dizer "os sentidos ajudaram"**, só "o cérebro ajudou na amostra". A visão, que motivou o trabalho, **não** é usada (lesão pré-registrada).
4. **A pista plana tem K = 1** no CF (5 simulações por célula), então ±30% é ruído plausível. A diferença de ×2 a ×3, porém, é grande e aparece nos 3 corpos.
5. **O treino na GPU e a CPU discordam em quem é melhor no s14:** o recorde de validação do cego (9,50) supera o do cérebro (7,61). No banco em double, o cérebro vence (6,10 × 5,32). Mais um motivo para só citar números de CPU double em banco inédito.
6. **CO:** n = 2, trajetórias divergentes e o cérebro quase não usado. Não serve para afirmar efeito, nem a favor nem contra.

**Frase honesta para a apresentação** [INFERÊNCIA, proposta]:
> "Demos a cada voxel um pequeno cérebro com visão, tato e conversa com os vizinhos. Com o corpo fixo, o cérebro fez o bicho ir mais longe nos 3 corpos testados (de 15 a 62%, mediana de 29%), vencer mais obstáculos e gastar menos energia por metro. O teste de lesão, porém, mostrou que ele **não olha para a pista**: tapar os olhos quase não muda nada, e desligar o cérebro derruba a nota em 30 a 55%. O cérebro aprendeu a **andar melhor**, não a **desviar**. Pela nossa régua, escrita antes do experimento, isso **ainda não conta como resultado confirmado**: um dos corpos ficou frágil e outro ganhou pouco."

---

## 8. Os bichos com cérebro para fotos e para o site

Critério: nota alta no banco 40–59 com ≥ 95% de simulações válidas, um por corpo.

| id | rodada | banco 40–59 | válidas | plana (K = 1) | arquivo |
|---|---|---|---|---|---|
| **9827** | CF_cerebro_s13 | 11,09 m | 19/20 | 20,49 m | `runs/sentidos_analise/CF/CF_cerebro_s13_top5.jsonl` |
| **10161** | CF_cerebro_s12 | 7,86 m | 19/20 | 11,31 m | `…/CF_cerebro_s12_top5.jsonl` |
| **10144** | CF_cerebro_s14 | 7,19 m | 20/20 | 6,14 m | `…/CF_cerebro_s14_top5.jsonl` |

- Antes do site, **recompilar o WASM** com o código dos sentidos (risco R4): o genoma tem bloco `brain` versão 2.
- Para comparar lado a lado, o par natural é o cego de mesmo corpo: CF_cego_s13 id 10293 (6,81 m, 20/20; plana 7,67 m).
- **Atenção: ids se repetem entre rodadas** (por exemplo, há um 10161 no CF_cerebro_s12 e outro no CF_cerebro_s14). Identifique sempre pelo par rodada + id.
- Para uma história de "visão", **nenhum** serve: a lesão mostra que eles não usam a visão.

---

## 9. Perguntas e próximos passos

1. **A ablação "CF-sem-sentidos"** (fila pronta em `experiments/sentidos_ABL_jobs.txt`, ~7 a 8 h de GPU para 3 corpos) é o único jeito de transformar "o cérebro ajudou" em "sentir ajudou". Vale gastar a GPU nela antes da apresentação?
2. **Por que a visão não é usada?** Três hipóteses [INFERÊNCIA]: (a) com δ limitado a ±A e o corpo de 10 cm por voxel, ver o obstáculo não dá ação útil (o teto de ~12–15 cm segue); (b) 50% das mutações para ~1.200 genes em 400 gerações é pouco para a convolução se organizar; (c) a pista sorteada por geração não recompensa a antecipação o bastante. Um teste barato: lesionar a visão no **meio** da evolução (curva de nota por geração com e sem visão).
3. **A fragilidade float × double com cérebro** (§6): adotar réplicas na GPU (`--gpu-replicas`) ou o detector de "voxel invertido" mais cedo nas próximas rodadas com cérebro?
4. **Leitura da régua:** fixar no DIARIO qual das duas leituras valia ("mediana ≥ 20%" ou "≥ 20% nos 3"), para a próxima campanha.
