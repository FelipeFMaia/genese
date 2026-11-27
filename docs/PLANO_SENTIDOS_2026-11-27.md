# Plano: sentidos e cérebro completos (controle de nível 2) — O Auditor, 2026-11-27

> Pedido: decisão nova do Felipe (27/11) de fazer a versão **completa** dos sentidos e do cérebro, e não a mínima ("fazer o mais complexo e completo é o caminho. Fazer vários sentidos [...] E tinha que aumentar a capacidade de neurônios etc."), com uma campanha de 1 ou 2 sementes por braço, no máximo.
> Escopo deste documento: **planejar**. Não alterei código, não lancei rodadas, não usei a GPU e não fiz commit.
> Rótulos: **[VERIFICADO: fonte]** (conferido por mim: arquivo:linha, número de um log ou citação literal); **[VERIFICADO por terceiros]** (conferido por outro agente num documento do projeto, sem reconferência minha); **[INFERÊNCIA]** (raciocínio meu, explicado); **[NÃO VERIFICADO]** (com o que faltou).
> Textos dos artigos baixados nesta sessão (pdftotext): `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/pdfs_sentidos/` (`att.txt` = Pigozzi et al. 2022, arXiv 2204.06481; `nd.txt` = Nadizar et al. 2023, Applied Soft Computing 145; `eg.txt` = Evolution Gym, arXiv 2201.09863). A conversa de 12/11 foi extraída para `.../scratchpad/conv.txt`.

---

## 0. Em meia página

**O que se decidiu em 12/11 e o que ficou aberto.** Na conversa de 12/11, os "6" de que o Felipe se lembra são os **6 lados** do voxel: 6 mensagens chegando e 6 saindo, uma por face, com zero onde não há vizinho. Não eram 6 sentidos. Ele aprovou isso com as palavras "algo assim mesmo, 6 lados". Também ficaram combinados:
- **cada vizinho separado, e não a média**, conferido no artigo;
- **uma rede de visão separada** que resume as alturas do chão;
- **o controle começando desligado**, idêntico ao cego.

**O tamanho da rede nunca foi decidido.** A história foi esta:
1. O orquestrador propôs ~200 genes.
2. O Felipe achou pouco e o orquestrador subiu para 300–400 e depois para 600–1.000.
3. Os auditores propuseram 100–250 e depois retiraram o número.
4. O consenso foi "um teste curto decide", e esse teste nunca foi feito.

**Decisões deste plano (detalhes e evidência na §3):**
1. **Atuação residual com autoridade total:** s = 1 + A·rampa·clip(sin(2πft+φᵢ) + δᵢ, −1, 1), com δᵢ = 2·tanh(·) saindo da rede.
   - Com δ = 0, o bicho é o cego, bit a bit.
   - Com δ livre, a rede pode impor qualquer contração em [−A, +A], ou seja, é um **superconjunto** da atuação direta. Isso responde à crítica do "parece PID" sem dar ao bicho com cérebro um músculo mais forte que o do cego.
2. **"Frente" do corpo:** vem de um ajuste afim de casamento de forma (o eixo x do corpo deformado, Σ αᵢ·xᵢ, com pesos fixos calculados no repouso). Ele é barato, determinístico e igual na CPU e na GPU.
   - A visão é **simétrica, para frente e para trás**, porque na pista espelhada o bicho pode andar nos dois sentidos.
3. **Nove sentidos**, em três grupos:
   - por voxel: tato, estiramento, velocidade local e altura sobre o chão;
   - globais: equilíbrio e rumo (inclinação, direção, velocidade e altura do centro de massa), e a visão;
   - internos: relógio, os 6 lados (mensagens) e memória.
   Cada voxel também recebe a sua identidade (posição no corpo e tecido).
4. **Visão:** faixa 1D de 61 alturas (de −1,5 m a +1,5 m, a cada 5 cm), no referencial do corpo, processada por uma **convolução 1D**: 3 camadas, *max-pooling* e uma camada densa que gera 12 números. Ela roda uma vez por bicho e os 12 números vão para todos os voxels.
   - Escolhi convolução por compartilhamento de pesos e equivariância à translação, não por gosto.
   - A grade 2D fica para o terreno 2D: no perfil H(x) atual, ela é função exata da faixa 1D e do rumo, que já entram.
5. **Rede por voxel:** uma só, com pesos compartilhados, rodando em **todos** os voxels (osso e mole também sentem e repassam mensagens; só o músculo atua).
   - 50 entradas, 32 neurônios ocultos (tanh) e 17 saídas: a atuação δ, 6 lados × 2 canais de mensagem e 4 de memória recorrente.
   - Ela age a 15 Hz, com interpolação linear entre as decisões.
6. **Tamanho:** "completa" = **~3.170 genes** (visão 976 + voxel 2.193). Fica dentro da faixa já evoluída na literatura de robôs de voxels (24 a 3.521 em Nadizar 2023), mas no topo dela. A alternativa "média" (~1.210 genes) só serve para o piloto escolher entre as duas por uma regra escrita antes.
7. **Genoma:** o cérebro vira a **terceira parte** (corpo / ritmo / cérebro).
   - Corpo 50%, ritmo 25%, cérebro 25%, sorteados com o **mesmo número aleatório** que hoje escolhe entre corpo e ritmo. Assim a taxa de mutação de corpo fica igual à do TR.
   - Mutação gaussiana em todos os pesos, com escala sorteada por filho, de 0,01 a 0,3.
   - A camada de saída começa em zero; as outras começam aleatórias, num fluxo de números aleatórios separado.

**Portão de identidade:** vale, e com uma vantagem.
- Com o cérebro desligado, o executável novo tem de reproduzir o **prefixo** da `runs/TR_s12` (log, linhagem e populações). O `experiments/portao_prefixo.sh` já faz isso, e a GPU nem precisa rodar o congelado.
- Com o cérebro ligado e mudo, a geração 0 é idêntica à do TR, porque o sorteio é o mesmo e o cérebro é inicializado fora do fluxo principal.
- Assim, **TR_s12 a s14 servem de braço cego pareado**, desde que nenhuma outra mudança de comportamento entre no executável (por exemplo, **não corrigir o achado A1** do corpo inviável antes da campanha).

**Campanha (§5):**
- **mínima:** coevolução SENS × TR nas sementes 12 e 13;
- **recomendada:** mais o **corpo fixo**: 3 corpos campeões do TR × (cego, com cérebro), 400 gerações, que é o teste mais limpo de "os sentidos ajudam";
- **completa:** mais duas ablações (sem visão, sem sentidos).
- GPU: ~9 h na mínima, **~24 h na recomendada** e ~39 h na completa, além dos portões e do piloto.
- Código: **4 a 6 dias** de Coder, mais a revisão.

**Os 3 maiores riscos:**
1. **Prazo:** o código fica pronto por volta de 1 a 3/12, e a análise sai em cima da apresentação.
2. **Teto físico:** os campeões cegos do TR vencem no máximo cercas de ~12–13 cm, com a pista indo até 27,7 cm. Se o limite for o corpo, e não a informação, o cérebro não ajuda.
3. **A realimentação amplifica a divergência float (GPU) × double (CPU):** mais campeões-fantasma. Mitigação: sentidos contínuos, sem limiares duros, e a confirmação na CPU obrigatória com um critério de concordância.

---

## 1. O que foi discutido e decidido (recuperação das fontes)

### 1.1 A conversa de 12/11 (UTC 00:30–03:00): o que achei

Extraí só as mensagens de texto desse intervalo do transcript `feab666a-…jsonl` (script em `.../scratchpad/ext.py`; resultado em `conv.txt`). Em ordem:

1. **00:34, Felipe:** "como que vamos dar 'sentido' ao bicho? [...] Colocar genes para isso? Fazer o treinamento em diferentes pistas? [...] O que vamos dar de dados para ele?" [VERIFICADO: conv.txt:79]
2. **00:37, orquestrador:**
   - propõe uma "colônia de células com reflexos": cada voxel de músculo com o mesmo "mini-cérebro";
   - entradas: tato, propriocepção, "o vizinho" (o que as células ao lado fazem) e o relógio;
   - "poucos números, umas dezenas";
   - a visão seria um "bigode" (altura do chão adiante), tratada como opcional.
   [VERIFICADO: conv.txt:87–104]
3. **01:01, Felipe:** não entendeu ("bigode, outra cérebro, outra cego"). O orquestrador refaz, sem analogia:
   - tamanho(t) = 1 + A·(1 + ΔA)·sen(2πft + φ + Δφ);
   - entradas: toque, deformação, **média** dos vizinhos e alturas do chão a 10, 20 e 30 cm à frente;
   - ~50 pesos que **começam em zero**.
   [VERIFICADO: conv.txt:188–229]
4. **01:12, Felipe:** "Tem que ser a média dos vizinhos? Não talvez cada um dos vizinhos especificados? Nos artigos é falado se isso foi testado [...]?" [VERIFICADO: conv.txt:231]
5. **01:14, resposta, depois de o Literato reler Pigozzi:**
   - "Cada voxel recebe **um valor separado de cada vizinho** [...] **Não é a média**";
   - o valor é uma **mensagem** gerada pela rede do vizinho no passo anterior;
   - zero onde não há vizinho;
   - "Média contra cada vizinho separado nunca foi comparada nos trabalhos que lemos";
   - a proposta para 3D: "**6 lados**: 6 mensagens chegando e 6 saindo". Entradas: toque, deformação, 3 alturas, ritmo e 6 mensagens. Saídas: 2 correções mais 6 mensagens. "~200 genes".
   [VERIFICADO: tool-result `ban9vun9p.txt`, linhas 4–28]
6. **01:23, Felipe:** "EU gostei do que tá propondo e é o que eu falaria, algo assim mesmo, **6 lados**. [...] essa fórmula aí, parece controle PID. Tá me parecendo pouco sofisticado [...] Você mesmo falou que 200 genes é pouco [...] Não podemos ter medo disso. [...] Eu ainda não entendi isso de 3 alturas." [VERIFICADO: idem, linha 30]
7. **01:24, orquestrador:**
   - "Não é PID", e sim um "oscilador com reflexos";
   - mesmo assim, propõe "**a rede manda no músculo, e o ritmo vira só mais uma entrada**", como em Pigozzi e no EvoGym;
   - tamanho: "começar em torno de **300 a 400**";
   - as 3 alturas foram "escolha minha, sem base" e o certo seria 11, como no EvoGym.
   [VERIFICADO: idem, linhas 46–75]
8. **01:36, base biológica** (Matthis 2018, "two to four steps ahead" e "constant look-ahead time of roughly 1.5 s"; EvoGym hob(d) = 2d+1 colunas):
   - a conta deu "**20 pontos à frente e mais 5 embaixo e atrás, 26 no total**";
   - a proposta foi resumir isso numa redezinha de 4 números.
   [VERIFICADO: idem, linhas 120–135]
9. **01:41, Felipe:** a compressão "simplificaria demais [...] O bicho perde quase que totalmente a noção espacial [...] quando mudarmos [...] para uma corrida ou para a arena [...] o mesmo indivíduo base se especializou para diferentes tarefas". [VERIFICADO: idem, linha 191]
10. **01:42–01:43, orquestrador:**
    - grade **2D** presa ao corpo e processada "como uma retina" (convolução);
    - depois de conferir Rudin 2022 (108 medidas) e Miki 2022 ("exteroceptive encoder", uma MLP): "na casa das 100 a 150 medidas", uma rede de visão separada que gera "**uns 16 números**";
    - "o genoma do controle fica entre **600 e 1.000 genes**", com o CMA-ES como candidato se a evolução simples não der conta.
    [VERIFICADO: idem, linhas 206–261]
11. **02:04, Felipe:** "Usar convolução é minha casa, pois trabalho com visão computacional, mas deixemos isso para O Auditor ver." Pede que O Auditor seja criado (sem rodar ainda). [VERIFICADO: idem, linha 273]

### 1.2 Os "6 sentidos por voxel"

**O que achei:** a conversa não tem "6 sentidos". O que tem 6 são as **mensagens pelos 6 lados** (uma por face do cubo), que o Felipe aprovou explicitamente (item 6 acima) [VERIFICADO]. A ESPEC §6 registra o mesmo: "mensagens separadas pelos 6 lados (zero onde não há vizinho)" [VERIFICADO: docs/ESPEC_TERRENO.md §6].

Os sentidos propriamente ditos eram quatro (toque, deformação, vizinhos e alturas do chão) mais o relógio [VERIFICADO: conv.txt:203–210]. Este plano amplia a lista para nove (§3.3), de acordo com o pedido de "vários sentidos".

### 1.3 Média × cada vizinho

**Decidido em 12/11: cada vizinho separado** [VERIFICADO: conversa, itens 5 e 6]. Reconferi no texto de Pigozzi 2022 §4.1.1:

> "a 'communication-based' MLP (hereon MLP-Comm), that takes as input the local sensor readings and the 4 values generated by the four adjacent voxels (if any, or zeros, otherwise) at the previous time step. Then, it outputs the local actuation and the 4 values that will be used by the adjacent voxels at the next time step." [VERIFICADO: att.txt:311–318]

Nenhum artigo lido compara a média com os vizinhos separados [VERIFICADO por terceiros: DIARIO 11/11, correção do mesmo dia]. Fica a variante por lado.

### 1.4 A capacidade da rede

**O que achei:** a sequência ~50 pesos → ~200 genes → 300–400 → 600–1.000 (orquestrador, 12/11, itens 3, 5, 7 e 10) → "100 a 250" (Auditor 1, A3) → **retirado** (consenso: "Os meus '100 a 250 parâmetros' [...] eram números sem base: **retirados**") → "Tamanho da percepção e da rede: sem número agora [...] **Calibração anunciada:** 2 ou 3 tamanhos num corpo fixo" [VERIFICADO: docs/AUDITORIA_CONSENSO_2026-11-12.md §1 e §3].

A ESPEC §6 continua com 600 a 1.000, já com a correção de Nadizar [VERIFICADO].

**O que não achei:** nenhuma decisão de número de neurônios, de camadas nem de recorrência. A calibração de tamanho nunca foi rodada [VERIFICADO: não há rodada nem entrada no DIARIO; o código de sentidos não existe, `core/control/` só tem `open_loop.hpp`].

### 1.5 O que as auditorias deixaram

- **AUDITORIA_ESTRATEGIA (A3 e decisão 4):**
  - faixa 1D à frente e atrás;
  - convolução "pelo motivo certo" (compartilhamento de pesos e um detector de cerca igual a 50 cm ou a 1 m);
  - controle residual começando em zero;
  - mensagens por lado;
  - pesos como terceira parte do genoma com mutação gaussiana;
  - nada de CMA-ES completo;
  - primeiro sobre corpos fixos;
  - o referencial do corpo, a frequência de controle e o ruído "faltam no desenho".
  [VERIFICADO: AUDITORIA_ESTRATEGIA §7, item 4]
- **RÉPLICA:**
  - o tamanho sai de um teste curto;
  - "na coevolução, cada mudança de corpo desajusta o controle (Cheney 2018), e isso pesa mais do que o tamanho";
  - Cheney 2018: o neural direto fica entre 0,43 e 0,52 do seno no mesmo tratamento.
  [VERIFICADO por terceiros: réplica X2 e X3, citando c18.txt:409–425]
- **AUDITORIA_FASE3 §1.3** (a lista do que falta):
  - amostragem no referencial do corpo;
  - rede por voxel e mensagens;
  - segmento do genoma e operador;
  - kernel da GPU (memória compartilhada de 48 KB);
  - WASM e visualizador;
  - `tanh` determinístico;
  - testes.
  Risco técnico ALTO, custo de "6 a 10 dias de código" [VERIFICADO]. A recomendação de então era adiar; o Felipe decidiu agora o contrário, aceitando o risco.

### 1.6 O que não achei

- O texto de Medvet et al. 2020 (o Literato não conseguiu baixar em 12/11; tudo dele vem via Pigozzi) [NÃO VERIFICADO].
- O tamanho do codificador de Miki 2022 (fica no suplemento S6, não lido) [NÃO VERIFICADO].
- Qualquer decisão sobre a frequência de controle, o ruído nos sensores ou o alcance da visão depois do consenso.
- Uma comparação, na literatura, de corpo cego × com sentidos contra obstáculos (o DIARIO de 11/11 diz que nenhum trabalho lido faz isso; continua sendo a lacuna que o nosso experimento cobre).

---

## 2. O ponto de partida hoje

### 2.1 Os dados do terreno cego (TR × TR0, sementes 12 a 14)

Fonte: `runs/terreno_analise_seguinte.out`, tabela final de 26/11, 19:08 [VERIFICADO].

| medida | s12 TR | s12 TR0 | s13 TR | s13 TR0 | s14 TR | s14 TR0 |
|---|---|---|---|---|---|---|
| banco de 20 pistas, média dos 5 [m] | 3,27 | 1,36 | 3,98 | **6,32** | 3,37 | 1,25 |
| pista plana, média dos 5 [m] | 3,51 | 16,77 | 6,20 | 26,41 | 6,59 | 16,88 |
| obstáculos vencidos por pista | 1,71 | 0,09 | 2,45 | 3,49 | 1,61 | 0,16 |
| maior cerca vencida [cm] | 12,1 | 8,0 | 13,1 | 13,5 | 11,2 | 8,9 |
| maior degrau vencido [cm] | 12,6 | 11,4 | 12,6 | 15,5 | 11,8 | 10,5 |
| inválidas no treino [%] | 2,35 | 0,99 | 1,95 | 3,22 | 3,04 | 0,74 |

Leituras que pesam no desenho:
1. **A evolução cega no terreno estaciona.**
   - O melhor `best_raw_mean` do TR oscila entre 2,3 e 6 m por bloco de 50 gerações, sem tendência clara nas 540 gerações.
   - A mediana da população fica entre 0,6 e 1,7 m.
   - Já o TR0 sobe de forma contínua (s13: de 9,8 para 29,6 m).
   [VERIFICADO: blocos de 50 gerações no mesmo arquivo]
   [INFERÊNCIA] Isso combina com a hipótese de que o controle cego bate num teto na pista. É a pergunta que o cérebro deve responder.
2. **Teto de obstáculo:** o máximo vencido é de ~12–13 cm de cerca e ~12–16 cm de degrau. A pista calibrada vai de 7,0 a 27,7 cm (cerca) e de 7,8 a 27,9 cm (degrau). A calibração foi feita com 22 campeões da planície: 80% passam no mínimo e 10% no máximo [VERIFICADO: `core/physics/terrain.hpp`, comentário de `calibratedTrackSpec()`].
   [INFERÊNCIA] Há espaço físico acima do que o TR vence, porque corpos cegos da planície passam cercas maiores com alguma taxa. Mas parte do teto pode ser do corpo (TR tem 9 a 43% de músculo, s12, e corpos com 86% de osso na mediana das silhuetas), e não da informação.
3. **A manipulação TR × TR0 não é consistente:** na s13, o TR0 ganha do TR no banco (6,32 × 3,98 m) [VERIFICADO]. A variância entre sementes é grande, o que pesa contra conclusões da coevolução com 2 sementes e a favor do **corpo fixo** (§5.3).
4. **Custo medido:** a TR_s12 levou 22.110 s para 540 gerações e 27.677 simulações, com 2 rodadas ao mesmo tempo na GTX 1050. Isso dá ~41 s por geração e ~1,25 simulação/s por rodada (~2,5/s no par) [VERIFICADO: última linha do `runs/TR_s12/log.csv`; TR0_s12: 23.729 s].
5. **Defeito conhecido (A1):** corpo inviável recebe energia 0 e nunca é dominado no Pareto (até 15 de 25 vagas no TR_s12) [VERIFICADO por terceiros: RELATORIO_TERRENO_2026-11-26 §0]. **Para o TR servir de controle, esse defeito tem de continuar igual no braço com sentidos** (§4.7).

### 2.2 Fatos do código que determinam o desenho

- **Músculo, CPU:** `SoftBody::updateMuscleScales` chama `ctrl_.scale(t, phase)` = 1 + A·(rampa·sin) em cada sub-passo (40 por quadro) [VERIFICADO: soft_body.cpp:322–342; open_loop.hpp].
- **Músculo, GPU:** a escala do músculo é calculada **em double** (`muscleScaleAt`), já com a mesma ordem da CPU [VERIFICADO: physics_gpu.cuh:86–96]. Somar o δ aqui custa nada e preserva a identidade.
- **Memória compartilhada cheia:** o kernel da física (`stepFrameGatherKernel`, um bloco de 256 threads por criatura, um lançamento por quadro) usa 2 cópias das posições e os cantos dos voxels, ou seja, 2·1.331·12 + 1.000·16 ≈ **47,9 KB dos 48 KB** [VERIFICADO: gpu_eval.cu, cálculo de `shm`].
  - **Não cabe nada do cérebro ali.**
  - As posições voltam para a memória global no fim de cada quadro [VERIFICADO: physics_gpu.cuh, `xGlobal[i] = x[i]` no fim do kernel], então um **kernel separado** entre dois quadros consegue ler o estado sem tocar no kernel da física.
- **FMA:** o CUDA compila com `--fmad=false` [VERIFICADO: CMakeLists.txt:127, 145, 152] e o C++ com `-ffp-contract=off` [VERIFICADO: CMakeLists.txt:23].
- **`det::tanh`** = (e^{2x} − 1)/(e^{2x} + 1), com `det::exp` em polinômio e `ldexp`, e saturação em ±20 [VERIFICADO: detmath.hpp:119–124]. A GPU já tem uma cópia manual de `det::sin` (`detSin`), mas não de `exp` nem de `tanh`.
- **O sorteio entre corpo e ritmo** é o primeiro número aleatório de `varyGenomeSeparated`: `rng.chance(0.5)` [VERIFICADO: cppn.cpp:600], e `chance(p) = uniform() < p` [VERIFICADO: rng.hpp:67]. Logo, o mesmo `u` pode decidir entre três partes sem gastar um número a mais.
- **A fase da CPPN existe em todo voxel**, não só no músculo [VERIFICADO: cppn.cpp:531, `grid.set(..., det::PI * det::tanh(out[4]))` para todo material].
- **O JSON do genoma não tem verificação de versão.** O leitor procura chaves por busca de texto ("bilateral", "falloff"…) [VERIFICADO: cppn.cpp:401–404]. **Um executável antigo leria um genoma com cérebro e o avaliaria cego, em silêncio.** Ver §4.3 e §6.
- **A pista sorteada por geração depende só da semente e da geração** (`trackSeedForGeneration(seed, geração)`) [VERIFICADO: `config.txt` do TR_s12, `trackSeedRule`]: o TR e o braço com sentidos de mesma semente veem **as mesmas pistas** em cada geração.

---

## 3. O desenho, decisão por decisão

### 3.1 Residual com autoridade total, e não "correção pequena" nem "atuação direta pura"

**Fórmula:**

    s_i(t) = 1 + A · rampa(t) · clip( sin(2π f t + φ_i) + δ_i(t),  lo_i, hi_i )
    lo_i = min(−1, sin(·)),  hi_i = max(1, sin(·))      (ver o porquê abaixo)
    δ_i  = 2 · tanh(z_i)      (z_i = saída da rede do voxel i; interpolada entre decisões, §3.6)

Por que esta forma:
- **Começa idêntica ao cego.** Com z = 0, δ = 2·tanh(0) = +0 e o clip não age. É o caso particular "rede muda" [INFERÊNCIA: aritmética IEEE; teste T3 na §4.6].
  - Os limites `lo`/`hi` usam o próprio seno para que, se `det::sin` passar de 1 por um ulp, o clip não altere o valor com δ = 0.
  - Mesmo assim, o caminho cego não passa por essa linha (§4.2).
- **Autoridade total.** Como |δ| ≤ 2, sin + δ alcança qualquer valor em [−1, 1] em qualquer instante. A rede pode **substituir** o ritmo (manter uma contração, "segurar" o corpo antes de uma cerca, empurrar só quando o pé toca). É um superconjunto da atuação direta do Pigozzi ("it outputs the local actuation" [VERIFICADO: att.txt:316]). A crítica do Felipe ("parece PID, pouco sofisticado") deixa de valer: nada fica proibido à rede, ela só começa do ritmo que já funciona.
- **Sem músculo mais forte.** O clip mantém a deformação máxima em ±A, igual à do cego.
  [INFERÊNCIA] Sem o clip, o braço com cérebro teria até 2A de amplitude e qualquer ganho seria confundido com força. Esse cuidado não estava em nenhum documento anterior.
- **A evidência para começar do seno:**
  - em Cheney 2018, o controle neural direto anda de 0,43 a 0,52 do seno, no mesmo tratamento [VERIFICADO por terceiros: réplica X3];
  - o EvoGym afirma que a atuação periódica em malha aberta "prevents robots from learning complex non-periodic" tarefas [VERIFICADO: eg.txt:123, 384–386], mas sem experimento.
  Começar do seno e deixar a rede livre usa as duas coisas.
- **A rampa multiplica tudo:** durante o assentamento (0,5 s), o cérebro não mexe no corpo, como hoje.

Ressalva [INFERÊNCIA]: a rede pode gerar ondas "quadradas" (o seno saturado), que entregam mais trabalho por ciclo que o seno com a mesma amplitude. Então um ganho do cérebro pode vir da **forma da onda** e não dos **sentidos**. É por isso que a ablação "cérebro sem sentidos" (§5.5) existe.

### 3.2 A "frente" de um corpo mole numa pista espelhada

O problema:
- O corpo não tem cabeça.
- Na pista espelhada, a nota é |dx| e o bicho pode andar para +x ou −x [VERIFICADO: terrain.hpp, `TrackSpec::mirror`].
- O corpo pode girar em torno do eixo vertical.

**Decisão:**
1. **Eixos do corpo pelo ajuste afim de casamento de forma** (Müller et al. 2005, "shape matching" [NÃO VERIFICADO nesta sessão; é a mesma família do `extractRotation` já usado nas métricas, que cita Müller et al. 2016]).
   - No repouso, calculam-se M = Σ mᵢ (Xᵢ − C)(Xᵢ − C)ᵀ e os pesos fixos αᵢ = mᵢ·(Xᵢ − C)·(M⁻¹ eₓ) e βᵢ = mᵢ·(Xᵢ − C)·(M⁻¹ e_y).
   - A cada decisão: **h = Σ αᵢ·xᵢ** (o eixo x do corpo deformado, F·eₓ) e **u = Σ βᵢ·xᵢ** (o eixo de cima, F·e_y). Como Σ αᵢ = 0, não é preciso subtrair o centro de massa.
   - [INFERÊNCIA] Para deformação afim, h é exatamente F·eₓ. Isso custa duas somas ponderadas por quadro (como o centro de massa), sem decomposição polar nem iteração, e é igual na CPU e na GPU se a ordem da soma for a mesma (§4.3).
   - O rumo é ĥ = (hₓ, h_z)/max(|(hₓ, h_z)|, 1e−6).
2. **Visão simétrica:** a faixa vai de **−1,5 m a +1,5 m** ao longo de ĥ, a partir do centro de massa. "Frente" e "trás" valem igualmente.
   - O EvoGym faz o mesmo no referencial do mundo: "hob(d) [...] a vector of length (2d + 1) that describes elevation information around the robot below its center of mass" [VERIFICADO: eg.txt:996–998].
   - Um corpo espelhado na pista espelhada vê a faixa espelhada: a simetria do problema se preserva [INFERÊNCIA].
3. **O rumo entra como sentido** (ĥₓ, ĥ_z). Um bicho virado 90° vê todas as amostras iguais a H(x_CM), o que é a verdade, porque o perfil não muda em z.

### 3.3 Os sentidos

Cada sentido tem nome, fórmula e escala gravados no genoma (§4.3). As escalas são [INFERÊNCIA], escolhidas pela faixa física de cada grandeza. Todos são **contínuos** (sem 0/1) para não amplificar a divergência float × double (§6, risco R3).

| # | Sentido (nome para a apresentação) | Onde | O que mede (por voxel i ou global) | Nº de entradas | Base |
|---|---|---|---|---|---|
| 1 | **Tato** | voxel | média, nos 8 cantos, de clip(1 − (y − H(x))/1 cm, 0, 1) | 1 | Pigozzi: toque por voxel [VERIFICADO: att.txt:174–176] |
| 2 | **Estiramento** (fuso muscular) | voxel | clip(V/V₀ − 1, −1, 1) (volume de 1 ponto, a mesma conta da física) | 1 | Pigozzi: área ÷ repouso [VERIFICADO: att.txt:172–174] |
| 3 | **Velocidade local** | voxel | velocidade média dos 8 cantos, nos eixos frente/cima/lado do corpo, ÷ 2 m/s, com clip | 3 | Pigozzi: velocidade x e y [VERIFICADO: att.txt:176–177] |
| 4 | **Altura sobre o chão** ("bigode" local) | voxel | clip((y_c − H(x_c))/0,5 m, 0, 1) no centro do voxel | 1 | [INFERÊNCIA]: avisa o voxel que está sobre um buraco ou encostado num degrau |
| 5 | **Equilíbrio** (vestibular) | global | eixo de cima u projetado na frente e no lado (2); velocidade do centro de massa nos eixos do corpo (3); altura do centro de massa sobre o chão (1) | 6 | [INFERÊNCIA]; o EvoGym dá orientação e velocidade ao robô [VERIFICADO por terceiros: DIARIO 11/11] |
| 6 | **Rumo** | global | ĥₓ, ĥ_z | 2 | §3.2 |
| 7 | **Visão** | global | 12 números da rede de visão (§3.4) | 12 | Miki 2022, codificador exteroceptivo [VERIFICADO por terceiros: conversa de 12/11, 01:43] |
| 8 | **Relógio** (gerador central de ritmo) | voxel | sin(2πft + φᵢ), cos(2πft + φᵢ) | 2 | o ritmo atual |
| 9 | **Os 6 lados** (mensagens) | voxel | 2 canais por face × 6 faces, vindos do vizinho no passo anterior; 0 sem vizinho | 12 | Pigozzi, MLP-Comm [VERIFICADO: att.txt:311–318]; 2 canais em vez de 1 por decisão de capacidade |
| — | **Memória** | voxel | 4 valores que o próprio voxel escreveu no passo anterior | 4 | Nadizar: "RNNs are the most effective models while MLPs are on average the weakest [...] for robots with few sensors" [VERIFICADO: nd.txt:124–126] |
| — | **Identidade** | voxel | posição de repouso (X, Y, Z) em [−1, 1] (3); tecido (mole, osso, músculo) (3) | 6 | Pigozzi codifica a posição do voxel "to let the voxels know where they are in the body" [VERIFICADO: att.txt:145–147] |

**Total por voxel: 50 entradas** (6 locais + 6 identidade + 2 relógio + 12 lados + 4 memória + 8 globais + 12 visão). Os vieses ficam em cada camada, não como entrada.

**Ruído nos sensores:** fica de fora nesta versão. Pigozzi usa σ = 0,01 [VERIFICADO: att.txt:180–181]. Aqui a dinâmica já é caótica e a pista é sorteada a cada geração. Ruído na GPU exigiria números aleatórios por criatura dentro da simulação, com a mesma sequência na CPU [INFERÊNCIA: custo e risco para o determinismo sem ganho demonstrado]. Fica como opção registrada.

### 3.4 A visão: faixa 1D, convolução, 12 números

**Alcance e resolução:**
- **±1,5 m em 61 amostras de 5 cm**, ao longo de ĥ.
- 5 cm é a célula do próprio perfil H(x), que é constante por célula. Logo, amostrar no centro de cada passo não perde obstáculo: a cerca mais fina tem 10 cm [VERIFICADO: terrain.hpp, `fenceThickMin = 0.10`, mantido pela `calibratedTrackSpec`] e o buraco mais estreito tem 28,8 cm.
- O alcance de 1,5 m do centro de massa dá ~1 m além da frente de um corpo de ~1 m [INFERÊNCIA]. Pela regra de Matthis, "constant look-ahead time of roughly 1.5 s" e "two to four steps ahead" [VERIFICADO por terceiros: conversa de 12/11, 01:36, com o texto m2.txt], e pelas velocidades medidas na pista (TR: 3,3 a 4,0 m em 19,5 s, ~0,2 m/s; TR0 na plana: ~1 m/s), o olhar de 1,5 s fica entre 0,3 e 1,5 m.
- **Valor:** clip((H(x_s) − H(x_CM))/0,3 m, −1, 1). É a altura relativa ao chão sob o corpo, como em Rudin 2022: "the distance from the terrain surface to the robot's base height" [VERIFICADO por terceiros: conversa de 12/11, 01:43]. O buraco (−1 m) satura em −1.

**Convolução × MLP: convolução.** Os motivos, que não são a preferência do Felipe:
1. **Compartilhamento de pesos:** a quantidade de genes não cresce com a resolução. Uma MLP densa de 61 → 32 → 12 já gastaria ~2.400 pesos só na primeira camada [INFERÊNCIA: 61·32 + 32·12 + vieses]. A convolução abaixo usa 976 com 3 camadas.
2. **Equivariância à translação:** o detector de "borda de cerca" é o mesmo a 30 cm ou a 1,2 m. Isso deveria ajudar a **generalizar para pistas inéditas**, que é a métrica do banco [INFERÊNCIA].
3. **A crítica da AUDITORIA_FASE3** ("uma imagem 1D de ~20 amostras não justifica convolução") valia para 20 amostras. Com 61, e com o pedido de mais capacidade, o argumento do número de genes se inverte.
4. A MLP do Miki foi treinada por RL com ordens de grandeza mais amostras [VERIFICADO por terceiros: AUDITORIA_ESTRATEGIA A3]. Não serve de guia para evolução com ~10⁴ avaliações.

**Arquitetura "completa"** (tanh em todas as camadas; *max-pooling* sem sobreposição, que é uma operação exata):

| camada | forma de saída | genes |
|---|---|---|
| entrada | 61 × 1 | — |
| conv 6 filtros, k = 5, borda com zeros | 61 × 6 | 6·5 + 6 = 36 |
| max-pool 2 | 30 × 6 | — |
| conv 8 filtros, k = 5 | 30 × 8 | 8·(5·6) + 8 = 248 |
| max-pool 2 | 15 × 8 | — |
| conv 8 filtros, k = 3 | 15 × 8 | 8·(3·8) + 8 = 200 |
| max-pool 3 | 5 × 8 = 40 | — |
| densa 40 → 12 | 12 | 40·12 + 12 = 492 |
| **total** | | **976** |

- Campo receptivo na última camada: ~32 células (1,6 m). As 5 posições finais funcionam como 5 "setores" de ~60 cm, e a camada densa preserva **onde** está cada coisa, sem *pooling* global [INFERÊNCIA: conta de campo receptivo].
- **A grade 2D fica de fora desta campanha, com código preparado.** No perfil atual, H só depende de x, então qualquer grade 2D no referencial do corpo é função exata da faixa 1D e do rumo, que já entram [INFERÊNCIA: H(x, z) = H(x)]. Ela entra com o terreno 2D (obstáculos que mudam de lado), a corrida com curvas e a Arena.
  - A estrutura de dados e o `BrainSpec` já levam "colunas laterais" (C = 1 agora); com C > 1, o código deve **recusar** com erro explícito, para não deixar código morto sem teste.
  - Se o Felipe quiser a 2D já: +0,5 a 1 dia de código e ~+150 genes, sem informação nova nesta pista.

### 3.5 A rede por voxel

- **Uma rede**, com pesos compartilhados, rodando em **todos os voxels**: mole, osso e músculo.
  - [INFERÊNCIA] Se só o músculo tivesse rede, um músculo cercado de osso ficaria isolado. Rodando em todos, o osso e o mole sentem (tato, altura) e repassam mensagens.
  - O tecido entra como identidade (§3.3); só o músculo aplica o δ.
- **Camadas:** 50 entradas → **32 ocultos (tanh)** → 17 saídas.
  - 1 de atuação (z, que vira δ = 2·tanh(z));
  - **12 de mensagem** (2 canais × 6 lados, tanh);
  - **4 de memória** (tanh).
- **Uma camada oculta**, como em Nadizar ("l* = 1 for all the models") [VERIFICADO: nd.txt:826–827]. Lá o número de neurônios era igual ao de entradas ("m1 = m0 = m") [VERIFICADO: nd.txt:827–829]. Aqui ficam 32 para 50 entradas [INFERÊNCIA: o custo da primeira camada domina; 50 ocultos dariam ~3.400 genes só nela].
- **Recorrência:** a memória (Elman pela saída) e as próprias mensagens, que formam laços pelo corpo, com um passo de atraso. Base: Nadizar, as RNNs foram as mais eficazes [VERIFICADO: nd.txt:124].
- **Mensagens:** a saída (lado d, canal c) do voxel j vai para a entrada (lado oposto d̄, canal c) do vizinho de face na direção d, no passo seguinte. Sem vizinho, a entrada vale 0. Usa buffers duplos, então não depende da ordem.
- **A parte global** (visão + equilíbrio + rumo, 20 entradas) é igual para todos os voxels. O produto W·g pode ser calculado **uma vez por bicho** (otimização sem mudar a aritmética, desde que a ordem da soma seja a mesma na CPU e na GPU; ver §4.3).

Genes da rede por voxel: 50·32 + 32 = **1.632**; 32·17 + 17 = **561**; total **2.193**. **Cérebro completo: 976 + 2.193 = 3.169 genes.**

### 3.6 Frequência de controle: 15 Hz, com interpolação

- **Decisão:** o cérebro decide a cada **4 quadros (15 Hz)**. O δ de cada músculo é **interpolado linearmente** entre a decisão anterior e a nova, ao longo dos 4 × 40 = 160 sub-passos.
- **Motivo:**
  - Pigozzi age a cada ≈ 0,33 s "to prevent VSRs from exploiting the emergence of high-frequency dynamics" [VERIFICADO: att.txt:141–143, 281–282].
  - Nadizar testou 60 e 4 Hz, e a MLP com visão a 60 Hz falhou em dois corpos [VERIFICADO: nd.txt:706, 978–980].
  - O nosso ritmo vai até 4 Hz [VERIFICADO: PROJETO §6.1]; a 15 Hz há ~7 decisões por ciclo de 2 Hz, e a onda mais rápida que a rede consegue gerar é um triângulo de 7,5 Hz.
  - [INFERÊNCIA] Sem interpolação, um degrau no comprimento de repouso dentro de um sub-passo vira um pico de força: mais "voxel invertido", que já é 100% das invalidações do treino (`inv_voxel`, §2.1).
- O valor 15 Hz é [INFERÊNCIA] e vai no genoma. A diferença de custo para 60 Hz é pequena (§4.4); a escolha é por estabilidade e contra trapaça, não por custo.

### 3.7 Tamanho do genoma do controle: "completa" (~3.170) e "média" (~1.210)

| versão | visão | rede por voxel | total | onde fica na literatura |
|---|---|---|---|---|
| **completa** (a decisão) | 976 | 50 → 32 → 17 (2 canais por lado, memória 4, visão 12): 2.193 | **3.169** | dentro da faixa de Nadizar, 24 a 3.521, e perto do topo |
| média (só no piloto) | conv 4 filtros k5, pool 2, conv 4 filtros k5, pool 3, densa 40 → 8: 436 | 38 → 16 → 9 (1 canal por lado, memória 2, visão 8): 777 | **1.213** | igual ao MLP-Comm de Pigozzi (405–440) × 3 |

Evidência para o tamanho:
- Nadizar: "|θ| ranges from 24 [...] to 3521", e a eficiência "is not as different as one could expect, given the rather large difference in |θ|" [VERIFICADO: nd.txt:831–832, 1030–1031].
- **Duas diferenças que pesam contra nós** [INFERÊNCIA]:
  1. lá o corpo é **fixo** e a rede é **central** (m sensores → n saídas, uma por voxel: biped m = 35, n = 10 [VERIFICADO: nd.txt, Tabela 1]);
  2. 20 mil avaliações por rodada, todas para os pesos [VERIFICADO: nd.txt:860–864]. Na coevolução, só ~25% das ~27,7 mil simulações por rodada serão mutações de cérebro.
- O consenso de 12/11 pedia que o tamanho saísse de um teste. Ele entra no **piloto** (§5.2), com uma regra escrita antes: a "completa" fica, salvo se a "média" for claramente melhor.

**Otimizador:** evolução dentro do AFPO, com mutação gaussiana em todos os pesos, como Nadizar (média dos melhores + N(0, σ), σ = 0,35) e Pigozzi (θ′ = θ + σ·ε) [VERIFICADO: nd.txt:741–763, 860; att.txt:215–217].
- **CMA-ES não**: [INFERÊNCIA] matriz de 3.169² ≈ 10⁷ entradas, aprendizado de covariância lento com ~7 mil amostras, e incompatível com uma população de corpos diferentes no AFPO.
- **Cruzamento não**: o AFPO do projeto não tem.

### 3.8 Inicialização: "com Δ = 0 o bicho é idêntico ao cego?"

- **Sim, por construção**, e isso vira teste (T3, §4.6).
- **Camada de saída** (atuação, mensagens e memória): pesos e vieses = **0**. Então z = 0, δ = +0, mensagens = 0 e memória = 0. O estado inicial também é zero.
- **As outras camadas** (visão, oculta): uniforme em ±√(3/fan_in) (escala de Xavier) [INFERÊNCIA]. Nadizar e Pigozzi sorteiam em U(−1, 1) [VERIFICADO: nd.txt:747; att.txt:212–213], mas com 50 entradas isso satura o tanh.
  - Se tudo começasse em zero, uma mutação num peso oculto não mudaria a saída (pesos de saída zero) e uma mutação na saída também não (oculto = tanh(0) = 0). Seria uma rede "morta". Com a oculta aleatória e a saída zero, a **primeira mutação já tem efeito**. É o mesmo princípio da "zero convolution" do ControlNet [NÃO VERIFICADO: lembrança, não conferida].
- **Os pesos aleatórios saem de um fluxo PCG32 separado** (por exemplo, `Rng(seedDaRodada, fluxo = id do indivíduo)`), sem gastar números do RNG principal. Assim, com o cérebro ligado, a geração 0 tem **os mesmos corpos e ritmos** do TR, e as notas da geração 0 são idênticas, porque o cérebro está mudo [INFERÊNCIA; teste T7b].

### 3.9 O operador de variação e o AFPO

- **Três partes: corpo 50%, ritmo 25%, cérebro 25%**, todas pelo mesmo `u = rng.uniform()`:
  - corpo se u < 0,5 (é exatamente o `chance(0.5)` de hoje);
  - ritmo se 0,5 ≤ u < 0,75;
  - cérebro se u ≥ 0,75.
- **Motivo:** a pergunta científica do projeto é a forma (ramificação). Manter a taxa de mutação de corpo **igual à do TR** tira uma confusão da comparação: o braço com sentidos não explora menos corpos.
  - [INFERÊNCIA] O custo é o ritmo receber metade das mutações. Isso não é confusão nova, porque o cérebro, com autoridade total, também ajusta o ritmo.
  - A alternativa "1/3 para cada" muda a taxa de corpo e fica registrada como não adotada.
- **Mutação de cérebro:**
  - sorteia uma escala σ log-uniforme em [0,01; 0,3] (um número por filho);
  - soma N(0, (σ·gₗ)²) a **todos** os pesos, com gₗ = √(3/fan_in) da camada (a perturbação relativa fica igual em todas as camadas);
  - a mutação variável do professor (nOps de 1 a 4) aplica nOps perturbações seguidas.
  - [INFERÊNCIA] A escala sorteada cobre a incerteza sobre o σ certo sem gastar sementes calibrando: alguns filhos ajustam fino e outros saltam.
  - "Até mudar": a mutação de cérebro sempre muda o genoma; a mudança de comportamento só se vê simulando (aceito).
- **Idade:** só a mutação de corpo zera a idade (proteção com `--protect-threshold`, como hoje). As mutações de cérebro e de ritmo herdam a idade.
- **Imigrante** (predação randômica): genoma novo, com cérebro mudo inicializado como em §3.8.
- **Síntese:** o consenso da CPPN, como hoje, mais a **mediana elemento a elemento** dos cérebros da população. A ordenação é determinística (por valor e, no empate, por id).
- **Genocídio:** aleatórios com cérebro mudo.
- **O defeito A1 fica como está** (§2.1 e §4.7).

### 3.10 O que fica de fora, e por quê

| item | decisão | motivo |
|---|---|---|
| grade 2D | código preparado, não usado | sem informação nova no H(x) (§3.4) |
| ruído nos sensores | não | §3.3 |
| atenção local (Pigozzi) | não | é uma alternativa à comunicação ("performs better or comparatively to both") [VERIFICADO: att.txt:343–344]; o Felipe escolheu os 6 lados; fica como trabalho futuro |
| CMA-ES e cruzamento | não | §3.7 |
| 60 Hz | não | §3.6 |
| média dos vizinhos | não | §1.3 |

---

## 4. Arquitetura do código

### 4.1 Arquivos

| arquivo | o que entra |
|---|---|
| `core/control/brain_spec.hpp` (novo) | `BrainSpec`: amostras e alcance da visão, filtros e núcleos, latente L, ocultos H, canais por lado M, memória, período de controle k, escalas dos sentidos, máscaras de ablação (`maskVision`, `maskSenses`), `columns` = 1. Contagem de genes e mapa dos pesos (deslocamento de cada camada). Presets "completa" e "media". |
| `core/control/brain_math.hpp` (novo) | `GENESE_HD` = `__host__ __device__` sob nvcc e vazio no C++. Cópias **literais** de `det::exp` e `det::tanh` (com `::floor`/`::ldexp`, exatos em IEEE) e as funções de propagação (conv1d, maxpool, densa, MLP do voxel) em laços de ordem fixa. **O mesmo código compila para CPU, WASM e GPU.** Não mexer em `detmath.hpp`. |
| `core/control/senses.hpp/.cpp` (novo) | pesos αᵢ, βᵢ (no construtor do corpo); reduções de ordem fixa (§4.3); faixa da visão; sentidos por voxel; vizinhos de face (6 por voxel, −1 sem vizinho, a partir de gx, gy, gz). |
| `core/control/brain.hpp/.cpp` (novo) | `BrainRuntime`: buffers por criatura (mensagens duplas, memória, δ antigo e novo); `think(SoftBody&, Terrain*)` a cada k quadros. |
| `core/physics/soft_body.*` | ramo **novo e separado** em `updateMuscleScales`: com o cérebro ativo, s = 1 + A·(rampa·clip(sin + δ_interp)); sem cérebro, **a linha antiga, intocada**. `Topology` ganha vizinhos, α, β e o mapa voxel → músculo. |
| `core/eval/evaluate.*` | `Evaluation` recebe um `BrainRuntime*` opcional e chama `think` **antes** de `stepFrame` nos quadros de controle. Sem cérebro, nada muda. |
| `core/eval/creature.hpp` (novo, recomendado) | **uma fábrica só**, `makeCreature(genoma, BodySpec, SimParams, mundo)` → corpo + controle + cérebro. Todo avaliador (evolução, gpu-check, gpu-proto, terreno_cpu, trackcal, live.cpp, replay, inspect) passa por ela. Evita que algum esqueça o cérebro: é a lição do `centerFalloff`. |
| `core/genome/cppn.*` | `Genome::brain` (`std::vector<double>`) e `Genome::brainSpec`. JSON: um bloco `"brain"` **no fim**, com chaves de nome único (sem colidir com "freq", "amp", "falloff", "nodes"…, que o leitor procura por texto), e `"version": 2` só quando há cérebro. Sem cérebro, o JSON fica **byte a byte igual**. `varyGenomeSeparated` com 3 partes (§3.9); `mutateBrain`. |
| `core/evo/neat.*`, `run_config.hpp`, `apps/evolve/main.cpp` | opções `--brain completa\|media`, `--brain-mask vision\|senses`, `--fixed-body genoma.json` e `--body-mutation 0` (corpo fixo, §5.3); síntese com mediana; config.txt: o `BrainSpec` inteiro, só quando ligado; leitor único com ausente = desligado. |
| `gpu/brain_gpu.cuh` (novo) e `gpu/gpu_eval.cu` | `brainKernel<<<n criaturas, 256>>>` **separado**, lançado antes do kernel da física nos quadros de controle; buffers em memória global; pesos por criatura (lidos com `__ldg`). A física só ganha um ponteiro `deltaOld/deltaNew` (nullptr = caminho antigo) e o índice do sub-passo no período. |
| `gpu/check_eval.cpp`, `gpu/sim_batch.cu` (gpu-proto) | avaliam cérebros em CPU double, GPU double e GPU float (para o e34 e o banco). |
| `analysis/terreno_cpu.cpp`, `analysis/terreno_campanha.py` | aceitam genomas com cérebro; **lesões** (§5.6). |
| `wasm/live.cpp`, `web/viewer/` | `LiveCreature` via a fábrica; exporta δ por voxel e a faixa vista. O visualizador desenha a faixa ("o que ele vê") e acende o músculo pelo δ. |
| `tests/test_core.cpp`, `tests/determinism_wasm.sh` | seções novas [cérebro 1..N] e um caso novo no WASM. |

### 4.2 Fluxo de um quadro

**CPU e WASM** (o mesmo código):

    Evaluation::step():
      se cérebro e (frame % k == 0):          // decisão no começo do período
          senses.calcular(corpo, terreno)        // reduções de ordem fixa, faixa, sentidos por voxel
          brain.pensar()                         // visão 1×; MLP em cada voxel (laço em ordem crescente de voxel)
          δ_antigo ← δ_atual; δ_novo ← 2·tanh(z); mensagens e memória → buffer seguinte
      corpo.stepFrame(mundo)                     // a cada sub-passo j do período: δ = δ_antigo + (δ_novo − δ_antigo)·(j+1)/(k·40)

**GPU:**

    para cada quadro f:
      se cérebro e ((f−1) % k == 0): brainKernel<<<n, 256>>>(…)   // mesmo fluxo; memória global
      stepFrameGatherKernel<<<n, 256, shm>>>(…, P.brainSub = ((f−1) % k)·40)

Os dois kernels vão na mesma fila (*stream*): a ordem está garantida.

### 4.3 Determinismo (o que pode quebrar e como evitar)

1. **O caminho cego não pode mudar nenhum bit.**
   - Ramo separado em `updateMuscleScales`/`muscleScaleAt`.
   - Nenhum número do RNG principal gasto com o cérebro desligado.
   - JSON e config.txt iguais.
   - `detmath.hpp` intocado.
2. **Reduções que alimentam o cérebro** (centro de massa, Σαx, Σβx, Σmv): a ordem é definida uma vez e reproduzida igual nos dois lados, por exemplo, 256 somas parciais por (i mod 256), em ordem crescente de i, e depois uma árvore binária fixa.
   - [VERIFICADO] A CPU hoje soma o centro de massa em sequência (`centerOfMass`) e a GPU por árvore: as métricas atuais não são bit a bit entre elas.
   - **Não reaproveitar essas reduções no cérebro.**
3. **Somas dentro da MLP:** sequenciais por thread, na mesma ordem de índice da CPU. A parte global pré-calculada (§3.5) tem de somar na mesma ordem nos dois lados.
4. **tanh/exp na GPU:** cópia literal, com teste de igualdade bit a bit sobre ≥ 10⁶ entradas, incluindo ±20, 0, ±1e−300 e a vizinhança de ±709.
5. **`--fmad=false`** em todo alvo CUDA novo. Proibido `-use_fast_math`.
6. **O cérebro roda em double na GPU** [INFERÊNCIA: custo de ~1–5%, §4.4]. Assim o modo de validação GPU double = CPU double continua bit a bit (`experiments/e34_verificacao.sh`). No modo float, as posições em float viram double nos sentidos.
7. **Coordenadas locais na GPU:** a visão e o tato consultam o terreno no x **global** (offX + x local), como `groundContact` [VERIFICADO: physics_gpu.cuh, `terrainOf` e `offX`]. O rumo e as velocidades não dependem da origem.
8. **Genoma com cérebro em executável antigo:** os congelados (`runs/bin_*`) e o `genese-live.wasm` atual **ignoram a chave nova e avaliam cego**. Regras:
   - novo diretório congelado `runs/bin_sentidos/` com md5 em `experiments/sentidos.md5`;
   - todo script de análise de rodadas SENS confere o md5;
   - o leitor novo recusa `"version"` maior que o que conhece;
   - o site só mostra criatura com cérebro depois de o WASM ser recompilado.

### 4.4 GPU: memória e custo estimado

- **Memória compartilhada:** o cérebro não toca na do kernel da física (47,9 KB). O `brainKernel` usa a própria: faixa e mapas da visão em double, (61·6 + 30·8 + 15·8 + 40) × 8 B ≈ 6 KB, mais as reduções (2 KB) [INFERÊNCIA: conta].
- **Memória global por criatura** [INFERÊNCIA: conta]:
  - pesos: 3.169 × 8 B ≈ 25 KB;
  - estado por voxel (mensagens 2 × 12, memória 4, δ antigo e novo, entradas montadas): ~45 doubles ≈ 360 B × 1.000 voxels ≈ 0,36 MB;
  - lote máximo (`kMaxBatch` = 256): ~100 MB, contra 4 GB da placa.
- **Custo de cálculo** [INFERÊNCIA]:
  - ~2,2 mil multiplicações-somas por voxel por decisão + 49 tanh ≈ 6 kFLOP, × ~500 voxels ≈ 3 MFLOP por decisão;
  - × 293 decisões (15 Hz × 19,5 s) ≈ 0,9 GFLOP em double por avaliação;
  - × ~51 avaliações por geração ≈ 46 GFLOP por geração;
  - com a GTX 1050 a ~1/32 em double (~55 GFLOPS de pico) e ~50% de eficiência, **~1,7 s a mais por geração**, contra os ~41 s medidos. Ou seja, **+4%**.
  - Na CPU (análise e WASM): +2 a 3% sobre a física [INFERÊNCIA].
  - **Medir (T8) antes de qualquer campanha.** Se passar de +15%, permitir cérebro em float só no modo float.
- **Lançamentos:** +293 por avaliação de lote, desprezível perto dos 1.200 da física.

### 4.5 WASM, site e vídeo

- O WASM é o `core/` compilado. Com a fábrica (§4.1), `LiveCreature` herda o cérebro.
- **Para a apresentação**, a parte mais visível do trabalho:
  - a faixa da visão desenhada à frente e atrás do bicho (pontos que acendem perto de cercas e buracos);
  - o músculo brilhando pelo δ (quanto o cérebro está desviando do ritmo);
  - um botão "lesão" que desliga a visão ao vivo: o bicho com cérebro ficando "cego" na mesma pista é a demonstração mais forte de que ele usa o que vê (§5.6).
- A corrida de fantasmas recebe os campeões com cérebro sem mudança de arquitetura.

### 4.6 Testes (critério de pronto de cada etapa)

| teste | o que garante |
|---|---|
| **T1** brain_math | `tanh`/`exp` HD = `det::` bit a bit (≥ 10⁶ entradas); a propagação dá o mesmo resultado em duas chamadas; contagem de genes = a do `BrainSpec` (976, 2.193, 3.169; 436, 777, 1.213) |
| **T2** sentidos | corpo feito à mão numa pista conhecida: a cerca aparece no índice certo da faixa; o corpo girado 180° vê a faixa invertida; o corpo girado 90° vê a faixa constante; vizinhos de face corretos (contagem e lado oposto); tato e altura nos casos limite (pé no chão, no buraco, encostado na parede) |
| **T3** cérebro mudo = cego | lagarta, quadrúpede e 2 genomas do TR_s12, 20 s, na planície, na pista calibrada espelhada e na pista plana espelhada: **hash das posições idêntico** com o cérebro mudo e sem cérebro (CPU); o mesmo na GPU double e na GPU float (cada uma contra si mesma sem cérebro) |
| **T4** cérebro ativo determinístico | duas execuções iguais; **CPU = WASM** bit a bit (caso novo no `determinism_wasm.sh`); **CPU double = GPU double** bit a bit (gpu-proto/e34) em 4 criaturas × 3 pistas |
| **T5** float × double | 50 genomas com cérebro aleatório (escala σ = 0,1 na saída) × 5 pistas do banco: distribuição do erro relativo GPU float × CPU double e concordância de validade, **comparadas com as mesmas 50 criaturas sem cérebro**. Critério: concordância de validade ≥ 95%; mediana do erro ≤ 2× a do cego |
| **T6** genoma | JSON de ida e volta (17 dígitos) com cérebro; JSON sem cérebro **byte a byte** igual ao de antes; a mutação de cérebro só mexe no cérebro e a de corpo não mexe nele; com o cérebro ligado, a geração 0 tem corpos e ritmos idênticos aos do cérebro desligado (fluxo separado); o leitor novo recusa uma versão desconhecida |
| **T7** portão | §4.7 |
| **T8** custo | segundos por geração com e sem cérebro, na mesma carga (10 gerações, configuração do TR); memória da GPU |
| **T9** antitrapaça e energia | 100 corpos com cérebro aleatório de escala alta (σ = 0,3) na pista: taxa de inválidas e picos contra os mesmos corpos cegos; o teste de balanço de energia (`enableNetWorkAccounting`, AUDITORIA_TERRENO §4.3) com o cérebro ativo: E(t) − E(0) ≤ trabalho líquido dos músculos |

### 4.7 O portão de identidade, e por que o TR vale como braço cego

1. **Portão de prefixo, sem gastar GPU com o congelado:** o executável novo, **cérebro desligado**, com a linha de comando exata do TR_s12 e `--gens 41 --save-pop-at 0,10,20,30,40`. Depois, `experiments/portao_prefixo.sh` adaptado para comparar `log.csv` (sem `seconds`), `lineage.csv`, `audit.csv` e as populações g000 a g040 com as de `runs/TR_s12`.
   - [VERIFICADO: o script existe e compara log, linhagem e g030]
   - Custo: ~41 × 51 simulações ÷ 1,8/s ≈ 20 min de GPU sozinha.
   - O mesmo com a linha do TR0_s12 (10 min a mais).
   - O portão antigo de 40 gerações na planície (`experiments/portao_identidade.sh`, contra `runs/bin_fase3`) também precisa passar.
2. **Portão do cérebro mudo (T7b):** o mesmo, com `--brain completa` e a **probabilidade de mutação de cérebro igual a 0** (u ≥ 0,5 vira sempre ritmo). Todas as colunas numéricas do `log.csv` e a linhagem devem ficar **idênticas** às do TR_s12 em 10 gerações.
   - Os genomas no JSON diferem (levam o bloco do cérebro), e isso é esperado.
   - É a prova de que os sentidos e o kernel do cérebro, com a saída zero, não perturbam a física float.
3. **O TR vale como controle se:**
   - (a) os portões 1 e 2 passam;
   - (b) a linha de comando das rodadas SENS é a do TR mais **só** as opções do cérebro. O `diff` dos `config.txt` deve mostrar apenas `name`, as linhas do cérebro e a proveniência;
   - (c) **nenhuma outra mudança de comportamento** entra no executável da campanha. Em especial, **não corrigir o A1** (corpo inviável não dominado) nem mudar `wallFrictionScale`, percentil ou pistas de validação. Correções ficam atrás de opções desligadas;
   - (d) a análise usa o mesmo procedimento (`terreno_campanha.py`, régua §6) nos dois braços.
   - Com isso, a geração 0 é a mesma, as pistas de treino e de validação são as mesmas em toda geração, e a única diferença é o cérebro.
   - [INFERÊNCIA] As trajetórias divergem na primeira geração em que um filho de cérebro entra na população. O pareamento é das condições iniciais e do ambiente, não da história.

---

## 5. A campanha

### 5.1 Antes de gastar GPU (lista de verificação)

1. `genese-tests` sem falhas (as 4.377 atuais + as novas), `determinism_wasm.sh` idêntico, e T1–T9 passando, com os números no relatório do Coder.
2. Portões 1 e 2 (§4.7) passando, com os md5 registrados.
3. `runs/bin_sentidos/` congelado e `experiments/sentidos.md5`.
4. As filas com `GATE md5sum --status -c experiments/sentidos.md5`.
5. **A régua da §5.7 aprovada pelo Felipe antes de lançar.**

### 5.2 Piloto de ida-ou-não, com escolha de tamanho (1 semente, ~1,5 h de GPU)

- **Rodadas:** `SENS_p11_completa` e `SENS_p11_media`, semente 11, 100 gerações, linha de comando do `TR_p11` mais `--brain …`, as duas ao mesmo tempo. Controle: o `TR_p11` existente (critério de então: 1,761 m nas pistas 0–9 do banco, com os 5 escolhidos da geração 99) [VERIFICADO por terceiros: DIARIO 25/11; RELATORIO_TERRENO §1.2].
  - Ressalva: o `TR_p11` saiu do `runs/bin_piloto_espelho`, e não do `bin_terreno`. Os dois diferem só nos contadores de inválidas, que são inertes [VERIFICADO por terceiros: DIARIO 25/11]. Conferir com o portão de prefixo contra o `TR_p11` antes de usar.
- **Vai** se:
  - inválidas no treino ≤ 2× as do `TR_p11` na mesma geração;
  - segundos por geração ≤ 1,3× (mesma carga);
  - concordância de validade float × double ≥ 90% nos 5 escolhidos;
  - nenhum NaN nem explosão sistemática.
- **Tamanho** (regra escrita antes): fica a **completa**, salvo se a média dos 5 da **média** no banco 0–9 (CPU double) superar a da completa em mais de 25%. É calibração com n = 1 e não evidência; a preferência do Felipe desempata para a completa.

### 5.3 Corpo fixo (CF): o teste mais limpo de "os sentidos ajudam" (recomendado)

- **Por quê:** a coevolução mistura forma e controle, e a variância entre sementes é grande (§2.1, item 3). Com o corpo fixo, a única diferença entre os braços é o controle (o desenho de Pigozzi e de Nadizar, e o "primeiro sobre corpos fixos" da AUDITORIA_ESTRATEGIA).
- **Corpos:** 3, um por semente do TR. Para cada um, o primeiro dos "5 melhores de silhuetas distintas" pelo banco: id **5715** (s12, 4,22 m), **11986** (s13, 4,54 m) e **14494** (s14, 3,92 m) [VERIFICADO: `terreno_analise_seguinte.out`].
  - Esses números estão inflados pela escolha no próprio banco 0–19 (maldição do vencedor). Por isso **todas as medidas do CF usam um banco novo, pistas 40–59**, e o campeão inicial também é medido nele (linha de base B0).
- **Braços** (mesma semente de rodada por corpo nos dois braços, por exemplo 100 + s, para ver as mesmas pistas por geração):
  - **CF-cego:** população inicial = 25 cópias do campeão; só mutação de ritmo.
  - **CF-cérebro:** igual, com o cérebro mudo; ritmo 50% e cérebro 50%.
  - Os dois sem imigrantes e sem genocídio (eles trariam corpos aleatórios). A síntese fica ligada (consenso do ritmo + mediana do cérebro).
  - [INFERÊNCIA] Sem mutação de corpo, a idade nunca zera e o AFPO vira, na prática, seleção (μ + λ) pela nota. Os dois braços ficam iguais nisso.
- **Duração:** **400 gerações**, ~20 mil simulações, o orçamento de Pigozzi e de Nadizar ("20 000 fitness evaluations") [VERIFICADO: att.txt:410; nd.txt:864].
- **Custo:** 6 rodadas × ~20 mil ÷ 2,25 simulações/s ≈ **15 h** de GPU (3 pares).

### 5.4 Coevolução (CO): SENS × TR (o mínimo pedido)

- **Rodadas:** `SENS_s12` e `SENS_s13`, 540 gerações, a linha exata do TR mais `--brain completa`. Controle: `TR_s12` e `TR_s13` (e `TR_s14` como controle extra, sem par).
- **Custo:** 2 × ~27,7 mil simulações ≈ **7 h** (um par).
- Se o Felipe quiser 3 contra 3, `SENS_s14` custa mais 7 h (sozinha: ~4,5 h).

### 5.5 Ablações (opcionais, com corpo fixo)

- **CF-sem-visão** (a visão zerada; tato, equilíbrio, mensagens e memória continuam): responde "**a visão** ajudou?".
- **CF-sem-sentidos** (só relógio e identidade; mensagens e memória continuam): responde "o ganho vem de **sentir** ou só de uma onda mais rica?" (a ressalva da §3.1). É o controle certo para a frase "os sentidos ajudaram".
- **Custo:** 6 rodadas, **~15 h**.

### 5.6 Análise na CPU (sem GPU), incluindo as lesões

- **CO:** o mesmo procedimento da régua §6 do terreno (`terreno_campanha.py`):
  - corte g_2B, silhuetas distintas, dois estágios, banco 0–19, forma e composição;
  - **e também o banco novo 40–59** nos 5 escolhidos de cada braço, inclusive no TR (o banco 0–19 escolheu os 5 e infla os dois braços igualmente).
- **CF:**
  - estágio 1: todos os genomas distintos das 3 últimas populações gravadas, em 5 pistas de seleção (banco 60–64);
  - estágio 2: os 5 melhores no banco de teste 40–59, em CPU double.
- **Lesões** (o experimento mais barato e mais convincente; nenhuma GPU) [INFERÊNCIA: desenho clássico de neurociência; precisa da opção de máscara no `BrainSpec`]. Os 5 escolhidos com cérebro, no banco 40–59:
  - (a) intactos;
  - (b) **visão de pista falsa**: a faixa da pista plana enquanto o corpo anda na pista real;
  - (c) tato zerado;
  - (d) mensagens zeradas;
  - (e) cérebro desligado (δ = 0).
  - Se (b) derruba a nota e (e) derruba mais, o bicho **usa** o que vê e o cérebro trabalha. Zerar uma entrada também tira a rede da distribuição em que ela evoluiu; por isso a lesão (b) usa uma faixa **plausível**, e não zeros.
  - Custo: 5 corpos × 5 condições × 20 pistas × ~24 s ÷ 3 threads ≈ 1 h de CPU por braço.
- Em toda análise, reportar a concordância float × double (nota e validade) dos escolhidos.

### 5.7 Régua pré-registrada (descritiva; aprovar antes de lançar)

**O que conta como "os sentidos ajudaram" (CF, primária):**
1. D_b = média dos 5 do CF-cérebro − média dos 5 do CF-cego, no banco 40–59 (CPU double), para cada corpo b.
2. **"Ajudou"** se, ao mesmo tempo:
   - (i) D_b > 0 nos **3 de 3** corpos;
   - (ii) a mediana dos ganhos relativos D_b/cego_b é ≥ **20%**;
   - (iii) o CF-cérebro supera a linha de base B0 do próprio corpo nos 3;
   - (iv) a validade dos 5 no banco é ≥ 90% (sem trapaça).
3. Com 3 corpos, o teste de sinal unilateral tem p mínimo de 1/8 = 0,125 [INFERÊNCIA: 2³ arranjos]. **Não há significância possível**: o resultado é descritivo, e a frase honesta é "consistente em 3 de 3 corpos, com ganho mediano de X%".
4. O limiar de 20% é [INFERÊNCIA]: no TR, a diferença entre o 1º e o 5º escolhidos no banco vai de 0,8 a 1,1 m, sobre uma média de 3,3 a 4,0 m (25 a 30%) [VERIFICADO: os 5 de cada TR em `terreno_analise_seguinte.out`]. Um ganho menor que isso não se distingue da escolha do indivíduo.

**Secundárias (CF e CO):**
- obstáculos vencidos por pista;
- **maior cerca e maior degrau vencidos** (o teto de ~12–13 cm sobe?);
- nota na pista plana (o especialista com cérebro perde a planície?);
- inválidas e picos;
- concordância float × double;
- as lesões (§5.6).

**CO:**
- D_s = SENS − TR no banco 40–59 por semente (s12, s13), lido de forma descritiva: "na mesma direção nas 2 sementes, e ≥ 20%";
- a forma (ramificação, mediana dos 5), a composição (osso, que no TR_s12 foi a marca do terreno) e as famílias de silhueta, como na régua do terreno.
- **Nada da CO entra como afirmação de efeito.**

**Ablações:** "a visão ajudou" se o CF-cérebro supera o CF-sem-visão com os mesmos critérios (i), (ii) e (iv). "O ganho é de sentir, e não de onda" se o CF-cérebro supera o CF-sem-sentidos com esses mesmos critérios.

### 5.8 Custo e calendário

| bloco | GPU | CPU | quando (se o código ficar pronto em 1/12) |
|---|---|---|---|
| portões (prefixo TR e TR0, cérebro mudo) | ~0,7 h | — | 1/12 |
| T8 e piloto (§5.2) | ~1,5 h | ~1 h | 1/12 |
| **mínima:** CO s12, s13 | ~7 h | ~3 h | 1–2/12 |
| **recomendada:** + CF 3 corpos × 2 braços | +15 h | +3 h | 2–3/12 |
| **completa:** + ablações | +15 h | +2 h | 3–4/12 |
| **total recomendado** | **~24 h** | **~7 h** | análise até 4/12 |

**Código:** 4 a 6 dias de Coder [INFERÊNCIA, pela velocidade das etapas do terreno, que levaram ~1 dia cada]:
- genoma, matemática e testes: 0,5–1 dia;
- sentidos, avaliação e identidade na CPU: 1 dia;
- AFPO com 3 partes, corpo fixo e portões: 0,5–1 dia;
- GPU: 1–1,5 dia;
- WASM e visualizador: 0,5–1 dia;
- análise: 0,5 dia.

Mais a minha revisão antes da campanha. Hoje é 27/11, então o código fica pronto entre ~1 e 3/12. **Margem até a apresentação (data indefinida): pequena.**

---

## 6. Riscos

| # | risco | sev. | mitigação |
|---|---|---|---|
| R1 | Prazo: código e campanha em cima da apresentação; site, README e vídeo também pendentes | ALTO | campanha em camadas (mínima → recomendada → completa); o site mostra o que estiver pronto; o "apresentável" atual (cego) já existe |
| R2 | Teto físico: o corpo do TR não vence cercas altas mesmo com informação | ALTO | o CF mede isso direto (a maior cerca vencida sobe ou não?); a CO deixa o corpo mudar junto; se nada sobe, é um resultado ("não era informação") que se apresenta com as lesões |
| R3 | A realimentação amplifica a diferença float × double: mais campeões-fantasma e mais "válido na GPU, inválido na CPU" | ALTO | sentidos contínuos; cérebro em double; T5 com critério; toda nota reportada vem da CPU double em banco inédito |
| R4 | Um executável antigo avalia um genoma com cérebro como cego, em silêncio (JSON sem versão) | ALTO | versão 2 recusada pelo leitor novo; `runs/bin_sentidos` com md5 conferido nos scripts; WASM recompilado antes do site |
| R5 | Mudança de comportamento escondida no executável da campanha (por exemplo, corrigir o A1) e o TR deixa de ser controle | ALTO | portões 1 e 2; `diff` do config.txt; correções atrás de opções desligadas |
| R6 | 3.169 genes, com só ~25% das mutações para o cérebro na CO, evoluem devagar demais | MÉDIO | piloto com a média; o CF dá 50% das mutações ao cérebro e 20 mil simulações |
| R7 | O cérebro descobre trapaça (vibração, pico) | MÉDIO | 15 Hz, interpolação, clip em ±A, detector V2, T9 |
| R8 | Ordem de soma diferente entre CPU e GPU nas reduções e perda do bit a bit em double | MÉDIO | ordem única definida (§4.3) e T4 |
| R9 | Memória compartilhada | BAIXO | o kernel separado não toca os 47,9 KB |

---

## 7. Perguntas para o Felipe

1. **A régua da §5.7** (3 de 3 corpos, ≥ 20%, banco novo 40–59) está aprovada? Ela tem de ser fechada antes do lançamento.
2. **Mínima, recomendada ou completa?** A diferença entre a recomendada e a completa são as ablações (~15 h). Sem a "sem sentidos", a frase "os sentidos ajudaram" fica exposta à objeção da onda mais rica (§3.1).
3. **Grade 2D já** (+0,5–1 dia, sem informação nova nesta pista) **ou com o terreno 2D**?
4. A apresentação tem data? Ela decide se a CO entra com 2 ou 3 sementes.
5. O A1 (corpo inviável que nunca é dominado) **fica sem correção** nesta campanha, para o TR valer como controle. Concorda? Corrigir depois exige rodar os dois braços de novo.

---

## 8. Prompt para o Coder

> Copiar daqui até o fim do documento.

---

Você é **O Coder** do projeto Gênese (SSC0713, ICMC-USP). Leia primeiro `CLAUDE.md`, `PROJETO_TECNICO.md`, `docs/MAPA_PARA_AGENTES.md` e **`docs/PLANO_SENTIDOS_2026-11-27.md` inteiro**: ele é a especificação. Esta tarefa implementa os **sentidos e o cérebro completos** (controle de nível 2): visão por convolução 1D, rede por voxel com pesos compartilhados, mensagens pelos 6 lados, memória e atuação residual com autoridade total. Vale na CPU, na GPU (CUDA), no WASM e no visualizador.

**Regras que não se negociam**
1. **Não lance campanhas nem rodadas longas.**
   - Testes curtos na GPU (≤ 41 gerações nos portões, ≤ 10 nos outros) só quando o orquestrador autorizar e a GPU estiver livre (`pgrep -fa genese`).
   - **Nunca mate processos.**
   - Testes na CPU com `nice -n 10` e no máximo 2 threads se houver rodadas.
2. **Não faça commit** a menos que o orquestrador peça. Commits vão **sem nenhuma atribuição ao Claude** (sem Co-Authored-By, sem link de sessão).
3. **O caminho cego não pode mudar nenhum bit.** Sem cérebro:
   - `updateMuscleScales` e `muscleScaleAt` executam a linha antiga;
   - nenhum número do RNG principal é gasto;
   - o JSON do genoma e o `config.txt` saem byte a byte iguais;
   - `core/math/detmath.hpp` não é tocado.
4. **Nenhuma outra mudança de comportamento** no executável da campanha. Em especial, **não corrija o achado A1** (corpo inviável com energia 0 que nunca é dominado, `docs/RELATORIO_TERRENO_2026-11-26.md`), nem mude percentil, pistas de validação ou `wallFrictionScale`. Se precisar corrigir algo, faça atrás de uma opção desligada por padrão e avise.
5. **Determinismo:**
   - sem `-ffast-math`/`-use_fast_math`;
   - `--fmad=false` em todo alvo CUDA novo; `-ffp-contract=off` no C++;
   - `tanh`/`exp` só nas cópias literais de `det::`;
   - laços em ordem fixa;
   - **toda redução que alimenta o cérebro** (centro de massa, Σαx, Σβx, Σmv) com a mesma ordem na CPU e na GPU (256 somas parciais por i mod 256 e árvore fixa). **Não reaproveite** as reduções atuais das métricas, que não são iguais entre CPU e GPU.
6. **GPU:** o kernel da física usa 47,9 dos 48 KB de memória compartilhada. **Não acrescente `__shared__` nele.** O cérebro vai num kernel separado (`brainKernel`), lançado antes da física nos quadros de controle, com buffers em memória global. O cérebro roda em **double** na GPU.
7. **Comentários em português**, com bloco de cabeçalho em todo arquivo novo explicando o que ele faz e como se encaixa; cada fórmula com a referência (Pigozzi 2022 §4.1.1 para as mensagens; Nadizar 2023 para a memória; Müller 2005 para o ajuste afim; o plano para o resto). Identificadores em inglês.
8. **Tudo o que define a criatura vai no genoma:** o `BrainSpec` inteiro (tamanhos, período, escalas, máscaras) vai no JSON do genoma, num bloco no **fim** com chaves que **não colidam** com as que o leitor procura por texto ("freq", "amp", "falloff", "bilateral", "nodes", "conns"…). Use `"version": 2` só com cérebro, e faça o leitor novo **recusar** versões desconhecidas.
9. **Uma fábrica só** (`core/eval/creature.hpp`, `makeCreature`) monta corpo + controle + cérebro para **todos** os avaliadores: evolução, `gpu-check`, `gpu-proto`, `analysis/terreno_cpu.cpp`, `trackcal`, `live.cpp`, `replay`, `inspect`. Um avaliador que receba um genoma com cérebro e não o suporte tem de dar **erro**, nunca avaliar cego.

**Etapas, em ordem.** Não passe para a seguinte sem os critérios de pronto da atual; relate os números reais de cada uma.

**E1. Matemática, especificação e genoma (CPU)**
- `core/control/brain_spec.hpp`: presets "completa" e "media" (contagens no plano §3.4 e §3.7).
- `core/control/brain_math.hpp`: `GENESE_HD`, as cópias de `det::exp`/`det::tanh`, conv1d com zeros na borda, max-pool sem sobreposição e camadas densas.
- `Genome::brain` + JSON; `varyGenomeSeparated` com 3 partes pelo **mesmo** `u = rng.uniform()`: corpo < 0,5; ritmo < 0,75; cérebro ≥ 0,75 (com o cérebro desligado, exatamente o `chance(0.5)` de hoje).
- `mutateBrain`: σ log-uniforme em [0,01; 0,3] × √(3/fan_in) da camada, em todos os pesos, repetida nOps vezes.
- Inicialização: camada de saída = 0; as outras U(±√(3/fan_in)), num fluxo PCG32 **separado** (semente da rodada, fluxo = id do indivíduo).
- Síntese: mediana elemento a elemento dos cérebros.
- **Pronto quando:** T1 e T6 passam (ver plano §4.6); `genese-tests` sem falhas.

**E2. Sentidos, cérebro e avaliação (CPU)**
- `core/control/senses.*`:
  - α, β no repouso (M⁻¹ por inversão 3×3 em double);
  - rumo ĥ;
  - faixa de 61 amostras de ±1,5 m (valor clip((H(x_s) − H(x_CM))/0,3, −1, 1), H no x global);
  - os sentidos da tabela §3.3, todos contínuos;
  - vizinhos de face com lado oposto.
- `core/control/brain.*` com mensagens em buffer duplo, memória e δ antigo e novo.
- `SoftBody`: ramo novo com s = 1 + A·(rampa·clip(sin + δ_interp, min(−1, sin), max(1, sin))), δ interpolado linearmente nos k·40 sub-passos (k = 4).
- `Evaluation` chama o cérebro **antes** de `stepFrame` quando frame % k == 0. A fábrica `makeCreature`.
- **Pronto quando:** T2, T3 (CPU) e T9 passam, e `tests/determinism_wasm.sh` com um caso novo (genoma com cérebro ativo, pista calibrada espelhada, V2) dá CPU = WASM bit a bit.

**E3. Evolução e ferramentas**
- `--brain completa|media`, `--brain-mask vision|senses`, `--fixed-body <genoma.json>` (população inicial = cópias, sem mutação de corpo, sem imigrantes e sem genocídio) e a probabilidade de mutação de cérebro configurável (para o portão do cérebro mudo).
- `config.txt` com o `BrainSpec` só quando ligado; `run_config.hpp` com ausente = desligado.
- `analysis/terreno_cpu.cpp` com genomas com cérebro e com as lesões do plano §5.6: visão de pista plana, tato zerado, mensagens zeradas e δ = 0.
- **Pronto quando:** o portão 1 (plano §4.7: cérebro desligado, linha exata do `TR_s12` com `--gens 41 --save-pop-at 0,10,20,30,40`, comparado com o prefixo de `runs/TR_s12`: `log.csv` sem `seconds`, `lineage.csv`, `audit.csv`, populações g000–g040), o mesmo para o `TR0_s12` e o `experiments/portao_identidade.sh` antigo passam byte a byte. **Esses portões rodam na GPU: peça autorização ao orquestrador.**

**E4. GPU**
- `gpu/brain_gpu.cuh` (`brainKernel`, um bloco de 256 threads por criatura, threads sobre voxels; as funções HD de `brain_math.hpp`), buffers no `DeviceBatch` e o ponteiro `deltaOld/deltaNew` + índice do sub-passo no kernel da física (nullptr = caminho antigo).
- O mesmo em `gpu-proto`/`sim_batch` (double e float) e em `gpu-check`.
- **Pronto quando:**
  - T3 na GPU (mudo = cego, em double e em float);
  - T4 (CPU double = GPU double bit a bit em 4 criaturas × 3 pistas, via `experiments/e34_verificacao.sh` ou equivalente);
  - T5 (float × double, com os critérios do plano);
  - T8 (custo por geração com e sem cérebro: se passar de +15%, avise antes de otimizar);
  - o **portão 2** (cérebro mudo, probabilidade de cérebro 0, 10 gerações: colunas numéricas do `log.csv` e linhagem idênticas às do `TR_s12`).

**E5. WASM e visualizador**
- `LiveCreature` pela fábrica; exportar δ por voxel e a faixa da visão.
- `web/viewer`: desenhar a faixa ("o que ele vê"), acender o músculo pelo δ e um botão de lesão da visão ao vivo.
- Recompilar `web/viewer/wasm/genese-live.{mjs,wasm}`.
- **Pronto quando:** a nota do navegador = a nota gravada, num genoma com cérebro, na pista calibrada espelhada; e há uma foto do visualizador (chrome-headless-shell, ver PROJETO §13).

**E6. Congelar**
- Copiar `genese-evolve-gpu`, `genese-gpu-check` e `genese-gpu-proto` para `runs/bin_sentidos/`; md5 em `experiments/sentidos.md5`.
- Preparar (sem lançar) as filas do plano §5.2 a §5.5, com a primeira linha `GATE md5sum --status -c experiments/sentidos.md5`.
- Os scripts de análise conferem o md5.

**O que NÃO fazer**
- Lançar o piloto ou a campanha; matar processos; fazer commit sem ordem (e nunca com atribuição ao Claude).
- Mexer no caminho cego, em `detmath.hpp` ou no kernel da física além do ponteiro do δ; acrescentar memória compartilhada no kernel da física.
- Corrigir o A1 ou mudar qualquer padrão de comportamento.
- Implementar a grade 2D (C > 1 deve dar erro explícito), ruído nos sensores, CMA-ES ou cruzamento.
- Avaliar genomas com cérebro com executáveis antigos (`runs/bin_*` anteriores) ou com o WASM antigo.

**Relatório e passagem de bastão.** Ao fim de cada etapa, acrescente uma seção em `docs/RELATORIO_CODER_SENTIDOS_<data>.md` com:
- o que mudou (arquivos e funções);
- os testes e os números reais (hashes, md5, contagens, segundos por geração);
- o que ficou pendente.

Se o seu contexto ficar grande, escreva `docs/PASSAGEM_CODER_SENTIDOS_<data>.md` com o estado exato (etapa, o que passa, o que falta, as armadilhas que encontrou) antes de parar, para outro Coder continuar sem reler tudo. Registre as decisões de código que não estão no plano no `docs/DIARIO.md`, com o rótulo [INFERÊNCIA] quando forem escolha sua.

---
