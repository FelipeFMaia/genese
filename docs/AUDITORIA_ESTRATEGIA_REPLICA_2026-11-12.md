# Réplica à auditoria das estratégias (Auditor 2, 2026-11-12)

> Revisão crítica de `docs/AUDITORIA_ESTRATEGIA_2026-11-12.md` (Auditor 1). Tudo o que está marcado como VERIFICADO foi refeito por mim: contas sobre `runs/*/population.jsonl`, `log.csv`, `confirmacao_cpu.csv`, leitura de `core/evo/neat.cpp` e `core/genome/cppn.cpp`, e citações literais dos textos de Cheney 2018, Nadizar 2023 e Pigozzi 2022.
> Programas de verificação (sem GPU, só CPU, com `nice`): `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/feab666a-0276-4282-9b0e-31f2e871dbad/scratchpad/popbody.cpp` (expressa a CPPN de cada indivíduo da população final e compara os corpos célula a célula), `popdetail.cpp`, `popcount.py` e `err.py`, no mesmo diretório.
> Rótulos: **[VERIFICADO: fonte]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.

---

## 1. Veredito sobre o relatório do Auditor 1

O relatório é bom e, na maior parte, honesto: os números que conferi batem, e três achados resistem à checagem (A1, A2 e o mecanismo geral de C1). Mas ele tem **quatro problemas que mudam o plano**:

1. **C1 acusa o culpado menor.** Ele põe a culpa da monomorfia na síntese e no genocídio. Nos dados, o canal que mais rejuvenesce a linhagem dominante é a **própria proteção do estreante, do jeito que está implementada**: qualquer troca de material de um voxel conta como "mudança de corpo" e zera a idade. Em cada população final, de 12 a 15 dos 25 indivíduos são "mutação (corpo)", a maioria com a **mesma silhueta** do campeão e idade baixa. A síntese entra com 1 por geração. E Cheney 2018 diz, **na mesma resolução 10³ que usamos**, que a proteção sem limiar é a pior variante. O Auditor 1 trata isso como "agravante", mas é o ponto principal.
2. **A divergência sobre "o mesmo corpo"** foi resolvida: os dois contaram coisas diferentes, e cada um está certo sobre a sua (ver §2.1). As populações são monomórficas na **silhueta** e polimórficas no **material** e na **fase**.
3. **A citação de Nadizar está errada**, tanto no relatório quanto na ESPEC. O máximo testado não é 625 parâmetros, mas **3.521**, e o artigo diz que a eficiência da busca **quase não piorou** entre ~600 e ~3.500. A redução para "100 a 250 parâmetros" e "8 a 16 amostras" é, ela mesma, uma **economia por reflexo**.
4. **"Cheney 2018: o neural direto anda 1/4 do seno" é exagero.** Ele compara tratamentos diferentes. Dentro do mesmo tratamento, a razão fica entre 0,4 e 0,5.

Sobre a severidade: C1 é **ALTO, não CRÍTICO**. Não existe nenhuma rodada AFPO sem síntese e sem genocídio [VERIFICADO: `config.txt` de todas as rodadas AFPO têm `predationSynthesis=1` e `genocide=1`], então "anulam a proteção" é hipótese, não fato. As conclusões que ele quer invalidar já eram de piloto (n = 1 a 3) de qualquer jeito.

---

## 2. O que eu CONFIRMO (com evidência minha)

### 2.1 C1, o mecanismo: a síntese e o genocídio agem depois do Pareto e removem justamente os corpos novos

- **Código.** A seleção de Pareto vem primeiro [VERIFICADO: neat.cpp:516–523]. Depois, os indivíduos são ordenados por `fitness` crescente [neat.cpp:530]. O genocídio troca todos, menos os 5 melhores, e zera `lastGlobalImprovement_`, ou seja, repete a cada 20 gerações enquanto não houver recorde [neat.cpp:533–544]. Senão, a síntese troca o **pior por distância** pelo consenso, com `age` padrão 0 [neat.cpp:545–551; neat.hpp:130]. O indivíduo de síntese não passa pelo Pareto na geração em que nasce.
- **Genocídios por rodada:** 9, 17, 16, 15, 13, 15, 15, 17 e 15 (L500 s4–s6, T1–T3, M planície/Lua/gelo) [VERIFICADO: `grep -c genocid log.csv`]. Na M_plains_s7, de 414 a 494, foram 5 seguidos.
- **Quem a síntese e o genocídio removem.** Na população final da M_plains_s7, os **8 indivíduos de menor nota são exatamente os 8 com silhueta diferente da dominante** (notas de 1,2 a 7,7 m; a silhueta dominante vai de 10,7 a 31,5 m) [VERIFICADO: `popdetail`]. Como a síntese troca o pior e o genocídio troca os 20 piores, **os dois apagam primeiro a novidade de forma**. O argumento do Auditor 1 está certo na direção.
- **A síntese copia um genótipo dominante.** Na M_plains_s7, as 5 sínteses têm grade de material **idêntica** à de indivíduos já presentes (inclusive à do campeão, com nota igual em 6 casas: 31,490846). Na L500_s6, a síntese reproduz o corpo do indivíduo de idade 215 [VERIFICADO: `popdetail`]. Uma ressalva: a cópia nem sempre é do campeão; às vezes é de outro genótipo comum.

### 2.2 A divergência "15 a 22 de 25" contra "no máximo 6 de 25": os dois estão certos

Expressei a CPPN de cada indivíduo (grade e piso lidos do `config.txt` de cada rodada) e comparei os corpos célula a célula [VERIFICADO: `popbody`]:

| Rodada | Mesma **silhueta** (máx. de 25) | Silhuetas distintas | Mesma silhueta **e** materiais | Mesma silhueta, materiais **e** fases |
|---|---|---|---|---|
| L500_s4 | 15 | 7 | 5 | 4 |
| L500_s5 | 17 | 6 | 6 | 4 |
| L500_s6 | **22** | 2 | 3 | 3 |
| M_ice_s7 | **22** | 4 | 5 | 4 |
| M_moon_s7 | 19 | 4 | 4 | 4 |
| M_plains_s7 | 17 | 8 | 3 | 3 |
| T1_a06_f25_s6 | 3 | 16 | 2 | 2 |
| T2_a20_f10_s6 | 15 | 8 | 3 | 3 |
| T3_a06_f10_s6 | 15 | 9 | 3 | 2 |

- O Auditor 1 contou pelo **nº de voxels**. Por coincidência, esse número dá o mesmo máximo que a silhueta exata em 8 das 9 rodadas. O orquestrador contou por **(voxels, músculos)**, que se aproxima da grade de materiais, e achou no máximo 6, 4 e 4: também correto.
- **Leitura:** em 8 de 9 rodadas, a **forma** está fixada (15 a 22 de 25 com a mesma silhueta), mas há de 17 a 22 distribuições de material diferentes por população. "Quase monomórfica" vale para a forma e é falso para a composição. Como a pergunta do projeto é sobre a **forma** (a cunha), a substância de C1 se mantém. A frase "o mesmo corpo" é que está errada.
- **Erros de contagem do Auditor 1:** são **9** populações finais, não 10 (as S_bi ainda rodam e as p5 são anteriores à gravação da população); a regra vale para 8 de 9. A síntese aparece de **1** a 5 vezes por população (T1: 1), e não de 2 a 5. Os imigrantes sobrevivem em 1 de 9 (T1) [VERIFICADO: `popcount.py`].

### 2.3 A1: a nota caótica e a maldição do vencedor (confirmado e fortalecido)

- **T2: o campeão da geração 346 dá 29,0 m na GPU e 2,27 m na CPU** [VERIFICADO: `T2_a20_f10_s6/confirmacao_cpu.csv`, linha `campeao,346,404`]. A retidão na CPU é de 0,076, ou seja, na CPU ele gira em círculos.
- **O caso mais grave não é esse.** O campeão da L500_s6 nas gerações 159 a 178 tem 24,8 m na GPU e é **inválido na CPU** (nota 0, `valido_cpu = 0`). Há 5 casos de inválido na CPU e válido na GPU (L500_s5 ×2, L500_s6, M_plains_s7 e T2, este com 28,7 m na GPU) [VERIFICADO]. O Auditor 1 não os menciona.
- **A assinatura da maldição do vencedor está nos dados, mas o Auditor 1 não a mostrou:** o viés médio (CPU − GPU) ÷ GPU é **negativo em todas as 10 rodadas com confirmação** (de −0,0% na L500_s4 a −10,5% na Lua), e a CPU dá menos que a GPU na maioria dos genomas em 9 de 10 rodadas [VERIFICADO: `err.py`]. Ruído simétrico com seleção pelo máximo produz exatamente isso [INFERÊNCIA].
- **Correção de escala:** o "cerca de 10%" do Auditor 1 é, somando tudo, **44 de 630 = 7%** com mais de 25% de erro, e a cauda está concentrada: **3 de 10 rodadas têm zero casos** (L500_s4, M_ice, p5B_s1) e a T3 tem p90 de 7% [VERIFICADO]. A tabela dele mostra só as 5 piores rodadas. A conclusão (a cauda importa) continua de pé; o quadro é que estava inclinado.

### 2.4 A2: "na Lua, a evolução descobriu o pulo" não se sustenta (confirmado, com uma ressalva)

- A geração 0 já ficava **86,5%** do tempo no ar, com 2,57 m na CPU [VERIFICADO: `M_moon_s7/confirmacao_cpu.csv`]. No fim, 21 dos 25 da população final ficam mais de 50% no ar.
- **Ressalva ao Auditor 1:** a frase "a evolução diminuiu o tempo no ar" também simplifica. A trajetória do campeão tem forma de **U**: 87% (ger. 0) → 24 a 32% (ger. 14 a 310, com notas de 4 a 10 m) → **49 a 55%** (ger. 311 em diante, com as melhores notas, de 9,8 a 12,4 m na CPU) [VERIFICADO]. Primeiro a evolução domou o pulo; depois, as melhores marchas voltaram a passar metade do tempo no ar. A frase defensável: "na Lua, ficar no ar é o padrão de qualquer corpo pulsante; a evolução transformou um pulo que não avança (2,6 m) num que avança (9,8 m)". Falta a linha de base de CPPNs aleatórias na Lua para dizer mais que isso.
- **Gelo:** o campeão final tem exatamente **100 voxels**, que é o piso (`minFill = 0,10` × 1.000) [VERIFICADO: `popcount.py`, `config.txt`]. A confusão com o objetivo de energia, apontada pelo Auditor 1, é real.

### 2.5 Outros pontos confirmados

- **M1:** a geração 0 da S_bi_s7 tem o melhor com 186 voxels, contra 894 na M_plains_s7 [VERIFICADO: `log.csv`].
- **A estatística com n = 3:** com 3 contra 3, o menor p bilateral do Mann-Whitney é 2/C(6,3) = **0,10**; com 5 contra 5, é 2/252 ≈ **0,008** [INFERÊNCIA: tabela exata do U]. A regra "≥ 5 sementes por braço" está certa.
- **Pigozzi 2022:** "|𝜽| = 73 parameters for biped", morfologias fixas, 20.000 avaliações [VERIFICADO: att.txt:250, 410].
- **Cheney 2018 em malha fechada:** "trials with the morphological change threshold significantly outperform all other treatments (as they travel 31.313 voxels – while trials with no protection, controller protection, and morphological innovation protection with no threshold travel 13.941, 15.356, and 17.224 voxels" [VERIFICADO: c18.txt:420–425].

---

## 3. O que eu CONTESTO

### X1 — ALTO: o principal canal de rejuvenescimento é a proteção sem limiar, e não a síntese

- **Código:** em `varyGenomeSeparated`, a mutação de corpo para no primeiro candidato com `!sameMaterials(b, baseBody)`, ou seja, basta **um voxel trocar de material** [VERIFICADO: cppn.cpp:602]. O filho recebe idade 0 [neat.cpp:505]. Detalhe a mais: `*bodyChanged = body` é gravado **mesmo quando as 1.500 tentativas se esgotam** sem achar mudança [VERIFICADO: cppn.cpp:589–608]. O caso deve ser raro [NÃO VERIFICADO: frequência].
- **Dados:** de 12 a 15 dos 25 indivíduos de cada população final são "mutação (corpo)" [VERIFICADO: `popcount.py`]. Na M_plains_s7, 9 dos 14 têm a silhueta dominante (7 deles com idade de 0 a 2). Na L500_s6, 9 dos 12 [VERIFICADO: `popdetail`]. Com 25 filhos por geração e metade de mutações de corpo, a linhagem dominante recebe **~12 vagas de idade 0 por geração**, contra 1 da síntese [INFERÊNCIA: 50/50 em `varyGenomeSeparated`, cppn.cpp:589]. São esses quase-clones que ocupam a "camada jovem" que o AFPO reserva para a novidade. O imigrante (idade 0, nota baixa) é dominado por eles sempre que gastar tanta energia quanto eles ou mais.
- **Literatura, na nossa resolução:** "In the case of robots with higher-resolution morphologies, we find that resetting the 'morphological age' of an individual only after a mutation that changes more than 20% of their voxels produces optimal results" [VERIFICADO: c18.txt:383–386]. A motivação é exatamente o nosso caso: "as increasingly small changes can modify minor details of the morphology without affecting its overall function" [c18.txt:367–371]. A grade de "higher-resolution" deles é 10×10×10 [c18.txt:164–165].
- **Tensão que ninguém apontou:** a mutação `small` muda, em média, ~9% do corpo [VERIFICADO: PROJETO_TECNICO §6.2, medido com `genese-mutstats`]. Com o limiar de 20% de Cheney, quase nenhuma mutação de corpo zeraria a idade, e o braço "com proteção" viraria "sem proteção". O limiar precisa ser **calibrado contra a distribuição medida** do `genese-mutstats` (por exemplo, a mediana da mudança de **ocupação**, sem contar a de material) e não copiado [INFERÊNCIA].
- **Consequência:** o E2 proposto pelo Auditor 1 (puro × atual × corrigido) não separa esse fator. Se o braço "puro" continuar com a forma fixada, ninguém vai saber se a culpa é da representação ou da proteção sem limiar.

### X2 — ALTO: a citação de Nadizar 2023 está errada (no relatório e na ESPEC)

- Relatório: "625 parâmetros é o **máximo** testado". ESPEC §6: "acima do maior valor visto em evolução de VSRs (625, Nadizar 2023)". **As duas estão erradas.** A Tabela 1 vai até 2.845 no bípede (rich, RNN) e até **3.521** no pente: "|θ| ranges from 24 for case biped, touch, SNN (and SNN-H) to 3521 for the case comb, rich, RNN" [VERIFICADO: nd.txt:829–832, 905–915].
- A frase que o Auditor 1 cita é literal ("the number |θ| of parameters does impact the search efficiency"), mas ele cortou o que vem logo depois: para sight, com |θ| ∈ [210, 625], e rich, com |θ| ∈ [1575, 3521], "the g80 is not as different as one could expect, given the rather large difference in |θ|", e a busca com sight, que tem **menos** parâmetros, pode ter "a fitness landscape [...] harder to be explored" [VERIFICADO: nd.txt:1026–1037, 1058].
- **Orçamento comparável:** Nadizar usa 20.000 avaliações por rodada [nd.txt:858–862]; as nossas rodadas de 500 gerações fazem **~13.800** [VERIFICADO: coluna `evaluations` do `log.csv`]. Com corpo fixo, 1.500 a 3.500 parâmetros evoluíram em 20 mil avaliações.
- **Consequência:** "100 a 250 parâmetros" e "8 a 16 amostras" são números **sem base** (o 11 do EvoGym ficou NÃO VERIFICADO pelo próprio Auditor 1). Ele condena o reflexo do orquestrador e comete o mesmo. O argumento que fica de pé é outro: na **coevolução**, cada mudança de corpo desajusta o controle (Cheney 2018), e isso pesa mais do que o tamanho da rede [INFERÊNCIA]. A decisão de tamanho deve sair de um experimento barato, não de uma citação.

### X3 — MÉDIO: "o neural direto anda 1/4 do seno" (Cheney 2018) é exagero

- O ~1/4 sai de 13,9 (malha fechada **sem proteção**) ÷ 60,7 (malha aberta **com proteção**): tratamentos diferentes. No mesmo tratamento: sem proteção, 13,941 ÷ 32,575 = **0,43**; proteção do controle, 15,356 ÷ 35,375 = **0,43**; com limiar, 31,313 ÷ 60,728 = **0,52** [VERIFICADO: c18.txt:409–425; INFERÊNCIA: as divisões].
- **Ambiguidade no próprio artigo:** o texto atribui 60,728 voxels à proteção "with no threshold" e, duas frases depois, diz que sem limiar "robots traveled 43.340 voxels" [VERIFICADO: c18.txt:409–416]. Não sei qual número corresponde a qual braço [NÃO VERIFICADO; faltaria a figura]. Em nenhuma leitura a razão chega a 1/4 dentro do mesmo tratamento.
- Ali, a malha fechada é descrita como "other more difficult trials", **em chão plano**, onde sentir o terreno não traz vantagem nenhuma [VERIFICADO: c18.txt:418–421]. Isso não diz nada sobre terreno com obstáculos.
- **Mesmo assim, concordo com a recomendação** (controle residual, começando em zero) [INFERÊNCIA]: ela mantém o campeão cego como ponto de partida e deixa o E5 limpo. O motivo é esse, não o "1/4".

### X4 — MÉDIO: "o corpo do campeão congela cedo" foi escolhido a dedo

- O Auditor 1 mostra 4 rodadas (16, 99, 96 e 138). Nas outras 5, o nº de voxels do campeão muda pela última vez nas gerações **473** (L500_s4), **453** (Lua), **478** (T1), **405** (T2) e **229** (T3) [VERIFICADO: coluna `best_voxels` do `log.csv`]. Some-se a isso que o nº de voxels não vê troca de material (§2.2). A afirmação geral não se sustenta; o que se sustenta é que **a silhueta fixa cedo em algumas rodadas**.

### X5 — MÉDIO: o controle da simetria tem n = 2, e não n = 1

- A `T2_a20_f10_s6` tem **exatamente** a mesma configuração da `M_plains_s7`, salvo a semente [VERIFICADO: `diff config.txt`]. É um segundo controle válido, embora sem par de semente. A crítica de M1 continua (falta parear as sementes 8 e 9), mas o conserto custa **2 rodadas** (controles s8 e s9), e não 10.

### X6 — MÉDIO: as correções propostas para os operadores podem apagar os operadores

- **Genocídio como "imigração em massa, sem expulsar ninguém":** isso deixa de ser genocídio. O operador do professor é "mantém os k melhores e reinicializa o resto" (PROJETO_TECNICO §8.2). A disciplina exige mostrá-lo. Proposta: manter a semântica (matar todos menos os k melhores), mas (a) com o gatilho baseado num **recorde robusto** (ver X7), (b) com paciência maior, **calibrada** contra a frequência real de recordes e não por reflexo, e (c) com os sobreviventes **mantendo a idade** e os novos com idade 0, para que o Pareto decida dali em diante [INFERÊNCIA].
- **Síntese com "a idade do mais velho que ela copia":** é defensável, mas um consenso não tem pai único, e essa idade tende a ser a mais alta da população. A síntese nasceria dominada pela cópia mais nova e morreria na geração seguinte: o operador fica inerte. Isso pode até ser um resultado honesto do E2, desde que seja **medido e dito** (quantas sínteses sobrevivem).

### X7 — ALTO (faltou no relatório): o recorde inflado pela GPU dispara o genocídio

- O genocídio e a mutação variável usam o **melhor de todos os tempos**, numa única avaliação [VERIFICADO: neat.cpp:557–567]. Um recorde de sorte trava o contador. **T2:** recorde de 29,0 m na geração 346 (2,27 m na CPU) → genocídios nas gerações **366 e 386**, exatamente 20 e 40 depois; o recorde seguinte (405) também é falso (30,2 m na GPU, 14,7 na CPU). **L500_s6:** campeão inválido na CPU na geração 159 → genocídios em **179 e 199** [VERIFICADO: `log.csv` e `confirmacao_cpu.csv`].
- Ou seja, A1 e C1 não são problemas separados: **parte dos genocídios é causada por recordes que não existem.** O conserto é barato: só aceitar um recorde depois de reavaliar o candidato (K = 3 perturbações ou pistas), o que custa algumas avaliações por geração, e não 3× a rodada inteira, como propõe o Auditor 1 [INFERÊNCIA].

### X8 — MÉDIO: o plano serializa a GPU atrás do desenvolvimento e esquece dependências

- O bloco G3 ("terreno cego na GPU") depende de portar o terreno para a GPU e de validá-lo contra a CPU. Hoje a GPU **recusa** terreno (o próprio relatório elogia essa trava), e esse custo de código não aparece em lugar nenhum do plano.
- "Cada bloco só começa com o anterior verificado" deixa a GPU parada enquanto o código anda. O caminho crítico até dezembro é **código** (terreno na GPU, nota robusta, sentidos, site), não GPU. A GPU deve rodar experimentos já prontos **em paralelo** ao desenvolvimento [INFERÊNCIA].
- G3 (terreno cego) e G5 (radiação) podem ser **um experimento só** (ver §5), o que economiza ~2 dias.
- A "corrida" do Felipe (várias criaturas na mesma pista, **sem colisão entre elas**) é barata e muito visual, e não aparece no plano; a Arena aparece. Concordo em deixar a Arena fora de dezembro (A4), mas a corrida cabe no site.

---

## 4. O que FALTOU no relatório (resumo)

1. A proteção sem limiar como canal principal de rejuvenescimento, e a tensão entre o limiar de 20% e a mutação `small` (X1).
2. Recordes falsos disparando genocídios (X7).
3. Os 5 casos de inválido na CPU, entre eles um campeão de 24,8 m (§2.3).
4. O viés sistemático para baixo da CPU (a assinatura da maldição do vencedor), mais convincente do que os percentis (§2.3).
5. A forma em U do tempo no ar na Lua (§2.4).
6. O custo de portar o terreno para a GPU e o WASM (X8).
7. O E2 da disciplina (PROJETO_TECNICO §12) prevê braços **por operador**. O E2 do Auditor 1 junta todos os operadores num braço só. Para a apresentação, isso pode bastar, mas o Felipe precisa decidir (§6).

---

## 5. Plano ajustado para os próximos 15 dias (12 a 26/11)

Princípios: a GPU nunca fica ociosa esperando código; todo braço tem n ≥ 5; os operadores do professor ficam em toda rodada (exceto no braço "puro" do E2, que serve justamente para demonstrá-los); nenhuma redução de escala (10³, 20 s, 500 gerações).

**Dias 1 e 2 (12 e 13/11): código e CPU. A GPU termina a S_bi e roda 2 controles.**
- Assim que a GPU liberar: os controles da simetria com as sementes **8 e 9** (configuração da M_plains_s7). Eles fecham o pareamento de M1 (n = 3 × 3) **e** já servem de sementes do braço "atual" do E2 (com a T2_s6 e a M_plains_s7, são 4).
- Código: (a) **recorde robusto** (o candidato a recorde é reavaliado com K = 3 perturbações antes de zerar a estagnação) para o genocídio e a mutação variável (X7); (b) síntese como **candidata** do Pareto, com a idade medida e registrada (X6); (c) genocídio com a semântica do professor, o gatilho robusto e a paciência calibrada (X6); (d) **limiar de proteção** opcional, sobre a mudança de **ocupação**, calibrado com o `genese-mutstats` (X1); (e) o id do pai em `best.jsonl` e `population.jsonl` (concordo com o Auditor 1); (f) gravar a população em gerações escolhidas (`--save-pop-at`), para o ancestral comum.
- CPU: medição do caos, com 50 genomas × 10 perturbações (~50 min, concordo com o Auditor 1), e linhas de base aleatórias da cunha e da ramificação, mais o tempo no ar na Lua.

**Dias 3 a 6 (14 a 17/11): GPU no E2-AFPO. Em paralelo, o terreno na GPU.**
- E2-AFPO, planície, 500 gerações, 5 sementes por braço: **atual** (4 já existem + 1), **puro** (sem síntese nem genocídio), **corrigido** (b + c), **corrigido + limiar** (d). São **16 rodadas novas**, ou ~5 a 6 lotes de 3. Com lotes medidos de 5,7 a 10,9 h [VERIFICADO: coluna `seconds`], dá **~2 a 3 dias**.
- Medir: a distância (CPU, média de 10 perturbações), as silhuetas distintas na população final (`popbody`), as trocas de silhueta do campeão, a ramificação, os "pés" e quantas sínteses e genocídios sobrevivem. Essas métricas ficam definidas **antes** da rodada.
- Código, em paralelo: terreno na GPU e validação contra a CPU; pistas comuns por geração (concordo com o Auditor 1: números aleatórios comuns, K = 2); calibração das pistas na CPU com os campeões **girados para +x** (concordo com M3).

**Dias 7 a 10 (18 a 21/11): GPU na radiação a partir de um ancestral comum, que inclui o terreno cego.**
- Ancestral: a população da geração 250 de uma rodada do braço vencedor do E2. Ramos: **planície (controle), gelo, Lua e pista (cego)** × 5 sementes = 20 rodadas, ~7 lotes, **~3 dias**. Esse experimento responde ao mesmo tempo "o terreno, sozinho, cria membros?" (pista × planície, do mesmo ancestral) e "um ancestral, várias especializações". Com a matriz de transplante recíproco na CPU, é o E6. Assim, G3 e G5 do Auditor 1 viram um experimento só.
- Código, em paralelo: os sentidos e o controle residual (s = A·sin(2πft + φᵢ) + Δ, com Δ começando em zero), percepção 1D com convolução, compartilhamento de pesos e mensagens pelos lados. O **tamanho** sai de um teste curto de 2 ou 3 tamanhos num corpo fixo, anunciado como calibração (X2), e não de um número escolhido antes.

**Dias 11 a 15 (22 a 26/11): cérebro sobre corpo fixo (se o código estiver pronto em 22/11); se não, ele vai para a fase do artigo.**
- 3 corpos (campeões cegos de silhuetas diferentes) × cego × com sentidos, na pista, 5 sementes. É o E5.
- A partir de 24/11, o site passa a ter prioridade: a corrida (sem colisão), a árvore da radiação, os bichos ao vivo em WASM, o README e os comentários, o roteiro do vídeo. **A Arena vai para depois de dezembro.**

**Os operadores do professor ficam demonstrados** pelo E2-AFPO (braço puro × atual × corrigido) e ativos em todas as outras rodadas (os imigrantes como predação randômica, a mutação variável, a síntese e o genocídio corrigidos). Se o Felipe quiser os braços **por operador** do PROJETO_TECNICO §12, são mais 2 braços × 5 = 10 rodadas, ~1,5 dia de GPU, que cabem entre os dias 10 e 11.

---

## 6. Perguntas abertas

1. **Felipe:** o E2 precisa isolar cada operador (5 braços, como no §12) ou basta "com × sem × corrigidos"? Isso muda o custo em ~1,5 dia.
2. **Orquestrador:** com que frequência a mutação de corpo esgota as 1.500 tentativas e mesmo assim marca `bodyChanged`? (cppn.cpp:589–608)
3. **Orquestrador:** qual é a distribuição medida da mudança de **ocupação** (sem contar material) por mutação `small`? É dela que sai o limiar de proteção.
4. **Os dois auditores:** a ESPEC §6 precisa ser corrigida (Nadizar testou até 3.521 parâmetros). Quem corrige, e quando?
5. **Felipe:** a frase "na Lua, a evolução descobriu o pulo" sai do DIARIO, ou vira "transformou um pulo inútil num que avança" depois da linha de base?
6. **Felipe:** a corrida (sem colisão) entra no site de dezembro? Ela é barata e entrega boa parte do impacto visual da Arena.
