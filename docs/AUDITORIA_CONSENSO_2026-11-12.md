# Consenso entre os auditores (2026-11-12)

> Base: `AUDITORIA_ESTRATEGIA_2026-11-12.md` (Auditor 1) e `AUDITORIA_ESTRATEGIA_REPLICA_2026-11-12.md` (Auditor 2). Escrito pelo Auditor 1 depois de conferir os pontos contestados. Rótulos como nos relatórios.

## 1. O que o Auditor 1 aceita da réplica (correções ao próprio relatório)

- **Nadizar 2023: citação errada.** A Tabela 1 vai até **3.521** parâmetros (comb, rich, RNN), e o artigo diz que a eficiência ("g80") "is not as different as one could expect" entre [210, 625] e [1575, 3521] [VERIFICADO: nd.txt:832, 909–915, 1030]. Eu li só a linha de 625. O erro também está na ESPEC §6. Os meus "100 a 250 parâmetros" e "8 a 16 amostras" eram números sem base: **retirados**. O argumento que fica de pé é estrutural, e não numérico. Na versão 1 o terreno é 1D (H(x)), então uma grade 2D repete a mesma informação em todas as colunas. E corpo fixo (Nadizar, Pigozzi) não é coevolução.
- **Cheney 2018, o "1/4":** comparei tratamentos diferentes. Dentro do mesmo tratamento, a razão é de 0,43 a 0,52 [VERIFICADO: c18.txt:409–425]. Mantenho a recomendação (controle residual que começa em zero), mas pelo motivo da réplica.
- **"O mesmo corpo em 15 a 22 de 25":** vale para a **silhueta**. Com o material, o máximo é de 2 a 6 de 25. "Monomórfica" vale para a forma, não para a composição.
- **"O corpo congela cedo":** escolhi as 4 rodadas mais precoces; nas outras 5, a última troca foi nas gerações 229 a 478. Retirado como afirmação geral.
- **Controle da simetria: n = 2**, e não 1 (a T2_a20_f10_s6 tem a mesma configuração, com outra semente).
- **Contagens:** são 9 populações finais, e não 10; a síntese aparece de 1 a 5 vezes; "cerca de 10%" é, no total, **7%** (44 de 630) dos genomas com mais de 25% de erro.
- **Cheney 2018 e o limiar:** em 10³, o artigo diz que resetar a idade só com mais de 20% dos voxels mudados "produces optimal results" [VERIFICADO: c18.txt:383–387]. O texto é ambíguo sobre qual braço fez 60,7 e qual fez 43,3 voxels (c18.txt:408–416). **O DIARIO de 10/11 ("60,7 é da proteção sem limiar, igual à nossa; nada a mudar") lê o artigo com mais certeza do que ele permite**, e precisa de ressalva.

## 2. Achados acordados (severidade final)

| # | Achado | Severidade | Evidência principal |
|---|---|---|---|
| 1 | **Rejuvenescimento da linhagem dominante no AFPO**, por três canais: (a) a proteção **sem limiar** (troca de material de 1 voxel zera a idade; ~12 quase-clones de idade 0 por geração); (b) a **síntese**, depois do Pareto, troca o pior por um clone de idade 0; (c) o **genocídio** a cada 20 gerações apaga primeiro as silhuetas diferentes. Resultado: a silhueta fica fixada em 8 de 9 populações finais. | **ALTO** (hipótese forte, não demonstrada: não existe rodada sem esses operadores) | neat.cpp:505, 523–551; cppn.cpp:602; `population.jsonl` (análise silhueta × material da réplica) |
| 2 | **Nota caótica + maldição do vencedor:** 7% dos genomas com mais de 25% de erro entre GPU e CPU; viés CPU − GPU negativo em 10 de 10 rodadas; 5 genomas válidos na GPU e **inválidos na CPU** (um campeão de 24,8 m). | **ALTO** | `confirmacao_cpu.csv` |
| 3 | **Recordes falsos travam o contador do genocídio.** T2: recorde de 29,0 m na geração 346 (2,27 m na CPU) → genocídios em 366 e 386; o recorde seguinte (405, 30,2 m) também é falso (14,7 m na CPU). Nuance minha: o recorde falso **eleva a barra** e prolonga a estagnação; ele não "dispara" sozinho. | **ALTO** (junta 1 e 2) | `T2_a20_f10_s6/log.csv` [VERIFICADO por mim] |
| 4 | **"Na Lua, a evolução descobriu o pulo" é falsa:** a geração 0 já fica 87% do tempo no ar; a trajetória faz um U (87 → 24–32 → 49–55%). Frase defensável: "transformou um pulo que não avança num que avança". **Gelo:** o corpo de 100 voxels está exatamente no piso, confundido com o objetivo de energia. | **ALTO** para a apresentação (é uma frase de vitrine) | `M_moon_s7/confirmacao_cpu.csv` |
| 5 | Comparações com n ≤ 3 não dão p < 0,05 em Mann-Whitney (3 × 3: o menor p é 0,10; 5 × 5: 0,008). **≥ 5 sementes por braço** em tudo o que for apresentado. | **ALTO** | tabela exata do U |
| 6 | Citação de Nadizar errada na ESPEC §6; leitura otimista de Cheney 2018 no DIARIO. | **MÉDIO** | acima |
| 7 | Terreno: obstáculos com tamanho absoluto, contra corpos de 100 a 1.000 voxels (o risco é selecionar o tamanho, e não as pernas); dificuldade que cresce com a distância; campeões da planície precisam ser **girados para +x** antes da calibração; o custo de portar o terreno para a GPU e o WASM não estava no plano. | **MÉDIO** | terrain.cpp; DIARIO 11–12/11 |
| 8 | Falta a linhagem (id do pai); `newGeneration` não é chamado no AFPO; a §12 do PROJETO_TECNICO ainda diz 8³. | **BAIXO** | neat.cpp:289 |
| 9 | Arena fora de dezembro; a **corrida** (várias criaturas na mesma pista, sem colisão entre elas) entra no site. | decisão de escopo | — |

## 3. Divergências que restam, e o teste que resolve cada uma

| Divergência | Auditor 1 | Auditor 2 | Teste que decide |
|---|---|---|---|
| Qual canal causa a fixação da forma: proteção sem limiar ou síntese e genocídio? | os operadores pesam muito | a proteção sem limiar é o canal principal | **E2-AFPO** com 4 braços (abaixo). Se "puro" já diversifica, são os operadores; se só "+ limiar" diversifica, é a proteção. |
| Nota robusta em **toda** avaliação (K = 3) ou só para **aceitar um recorde**? | toda avaliação, se o caos for comum | só no recorde (barato) | **Medição do caos** na CPU: 50 genomas × 10 perturbações. Se mais de ~20% dos genomas da população tiverem CV > 10%, a seleção inteira é ruidosa → K = 3 em tudo; senão, só no recorde. No terreno, as pistas comuns já dão a média. |
| Síntese "com idade do mais velho" pode ficar inerte | aceitável | risco de anular o operador | Contar no E2 quantas sínteses sobrevivem uma geração. Se forem ~0, usar a idade **mediana** das cópias. |
| Juntar o "terreno cego" com a radiação (ramo pista a partir do ancestral da planície) | aceito, com ressalva | economiza ~2 dias | Ressalva: responde "o terreno tira um ancestral da cunha?", e não "o terreno cria pernas a partir do zero". Basta dizer isso; um braço da pista a partir do aleatório só se sobrar GPU (5 rodadas, ~1,5 dia). |
| Limiar de proteção: 20% (Cheney) ou calibrado? | — | calibrado, porque a mutação `small` muda ~9% | **`genese-mutstats`** medindo a mudança de **ocupação** (sem material) por mutação; o limiar fica no percentil ~75 dessa distribuição. Alguns minutos de CPU. |
| Tamanho da percepção e da rede | sem número agora | sem número agora | **Calibração anunciada:** 2 ou 3 tamanhos num corpo fixo, na pista, com 3 sementes. ~1 dia de GPU, depois do terreno na GPU. |

## 4. Plano final recomendado (13 a 27/11)

Princípios: a GPU não espera código; n ≥ 5 por braço; 10³, 20 s e 500 gerações (nenhuma redução); toda rodada com confirmação na CPU no próprio script; as métricas de forma ficam definidas **antes** (silhuetas distintas, trocas de silhueta, ramificação, pés).

| Dias | GPU | Código e CPU (em paralelo) | Verificar antes de gastar GPU |
|---|---|---|---|
| **1–2** (13–14/11) | Termina a S_bi (piloto). Depois: controles da simetria nas **sementes 8 e 9** (2 rodadas; ~0,5 dia). Fecham a simetria em 3 × 3 e viram sementes do braço "atual" do E2. | (a) recorde aceito só depois de reavaliar com K = 3; (b) síntese como candidata do Pareto; (c) genocídio com a semântica do professor, gatilho robusto e paciência calibrada; (d) limiar de proteção opcional sobre a ocupação; (e) id do pai gravado; (f) `--save-pop-at`. CPU: medição do caos; `mutstats` de ocupação; linhas de base aleatórias (cunha, ramificação, tempo no ar na Lua). Corrigir o DIARIO (Lua, gelo, Cheney) e a ESPEC §6. | Testes passam; o braço "puro" reproduz bit a bit o caminho antigo sem os operadores; config e genoma gravam limiar, síntese e genocídio. |
| **3–6** (15–18/11) | **E2-AFPO**, planície, 5 sementes por braço: atual (+1), puro, corrigido, corrigido + limiar = **16 rodadas, ~2,5 a 3 dias**. | Terreno na GPU, validado contra a CPU; pistas comuns por geração (K = 2) com os pais reavaliados; calibração das pistas na CPU (campeões girados para +x; um tipo de obstáculo por pista; curvas de sucesso × altura); teste de abuso do atrito de parede. | Métricas e análise (Mann-Whitney) escritas antes; a confirmação na CPU usa o mundo certo. |
| **7–10** (19–22/11) | **Radiação** a partir do ancestral (população da geração 250 do braço vencedor do E2): planície (controle), gelo, Lua e pista cega × 5 sementes = **20 rodadas, ~3 a 4 dias** (a pista custa 2×). Matriz de transplante na CPU. | Sentidos e controle residual (Δ começando em zero): percepção 1D com convolução, mensagens por lado, os pesos como terceira parte do genoma. Rodar a calibração de tamanho (~1 dia de GPU) assim que o código ficar pronto. | Terreno GPU × CPU dentro da tolerância (e inválidos na CPU = 0 nos campeões); as pistas foram calibradas; o ancestral está gravado e é recarregável. |
| **11–15** (23–27/11) | **E5: cérebro sobre corpo fixo:** 3 corpos × (cego, com sentidos) × 5 sementes = 30 rodadas, ~5 dias. **Se o código atrasar**, esse bloco vai para a fase do artigo e a GPU roda os braços por operador do E2 (10 rodadas, ~1,5 dia), se o Felipe quiser. | A partir de 24/11, o site tem prioridade: corrida, árvore da radiação, criaturas ao vivo em WASM, README, comentários, roteiro do vídeo. | O controle residual com Δ = 0 reproduz o cego **bit a bit**. |

**Total de GPU:** ~11 a 14 dias, com ~1 a 3 dias de folga. **Fora de dezembro:** Arena, coevolução corpo + cérebro na pista e o experimento das "cobras" (precisa ajustar uma CPPN ao molde). **Decisões do Felipe para amanhã:** (1) o E2 vai com 4 braços (acima) ou com os 5 braços por operador do §12 (+1,5 dia)? (2) A frase da Lua é reescrita já? (3) A corrida entra no site no lugar da Arena?
