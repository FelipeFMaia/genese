# Conferência final dos números: README, site e texto do grupo (O Auditor, 2026-12-03)

> **Pedido.** Conferir os números do `README.md`, do site (`web/data/*.json`, páginas em `web/`) e do texto do grupo (`docs/texto_grupo/index.html`, fonte do PDF `docs/Genese_explicado_para_o_grupo.pdf`) contra os relatórios em `docs/`. Listar cada número errado ou desatualizado, com arquivo e linha. **Não corrigi nada**: o orquestrador corrige.
> **Rótulos:** **[VERIFICADO: fonte]** conferi pessoalmente; **[NÃO VERIFICADO]** não consegui conferir; **[INFERÊNCIA]** raciocínio meu.
> **Estado do repositório conferido:** HEAD `5348966` (02/12 19:08), com `web/inicio.js` e `web/viewer/data/index.json` modificados e não commitados (não conferi a diferença).

---

## 0. Resumo

- `python3 analysis/verificar_ciencia.py`: **252 conferências OK, 0 erros** [VERIFICADO: rodei em 02/12 19:1x]. O verificador cobre `ciencia.json`, `cartas.json` e `custo.json`; ele **não** cobre o README, o texto do grupo nem os textos fixos das páginas (`web/index.html`, `web/cerebro/`).
- O README (§7.1 a §7.4) bate número a número com os relatórios do E2, da campanha longa, do RE/SH, do terreno e dos sentidos [VERIFICADO, lista na §3].
- **Errados ou desatualizados: 13 itens** (§1 e §2). Os mais importantes:
  1. a evolução incremental (README §1 e §7.5; texto do grupo §12, §13 e o roteiro de 2 minutos) agora **tem** resultado na CPU (`docs/RELATORIO_INCREMENTAL_2026-12-03.md`), e o texto do grupo usa números de **treino na GPU** com uma leitura ("±5%") que a medida na CPU não confirma;
  2. o texto do grupo e o site discordam no "quanto custou" (124 × 125 rodadas; 57.340 × 56.836 gerações; ~460 × 468 dias), e o `custo.json` conta uma rodada que foi morta e relançada;
  3. três afirmações de método que não se sustentam como escritas: "diverge ~1%" (README), "idêntico bit a bit ao que rodou na evolução" (abertura do site) e "todo número final é refeito no processador, dez vezes, com perturbações" (texto do grupo);
  4. "otimizações posteriores baixaram isso para uns 4 segundos" (texto do grupo) não tem fonte em nenhum documento.

---

## 1. Errados (o número ou a frase não bate com a fonte)

| # | arquivo:linha | o que está escrito | o que a fonte diz | gravidade |
|---|---|---|---|---|
| E1 | `docs/texto_grupo/index.html:236` | "levava, na época, cerca de 24 segundos [...] (otimizações posteriores baixaram isso para uns 4 segundos)" | Nenhum documento registra 4 s por avaliação na CPU. O último número medido é ~24 s (DIARIO 05/11, l. 241; PASSAGEM l. 118). Em 01/12, 60 simulações de 20 s de 3 corpos de 160 a 244 voxels levaram 9 min com 2 threads, ou seja, ~18 s por simulação por núcleo [VERIFICADO: PROXIMOS_PASSOS_2026-12-01 §1.6]; a análise do incremental de hoje roda na mesma ordem de grandeza | ALTO (frase falsa no texto que o grupo vai repetir) |
| E2 | `web/index.html:90` | "o simulador [...] é **idêntico bit a bit** ao que rodou na evolução" | A evolução rodou na GPU em **float**; o WASM é idêntico bit a bit à **CPU em double** (a confirmação), não à GPU. O README diz isso certo (l. 76) [VERIFICADO: README l. 76; DIARIO 19/11] | MÉDIO |
| E3 | `README.md:76` | "em `float` [...] diverge ~1%" | Vale para a planície "na maioria das criaturas" (PROJETO_TECNICO §14, passo 3b). Na pista com obstáculos, a diferença média \|CPU − GPU\| dos 5 escolhidos de cada braço do incremental vai de 0,13 a 3,7 m em notas de 1,6 a 10 m, e de 0 a 10 das 50 simulações mudam de validade [VERIFICADO: `runs/incremental_analise/*/float_double.csv`]. O próprio DIARIO 19/11 manda dizer "até ~12× em 1 a 4% dos campeões" | MÉDIO |
| E4 | `docs/texto_grupo/index.html:509` | "todo número final é refeito no processador, dez vezes, com perturbações" | Só na planície (S2-f, K = 10). No terreno, nos sentidos e no incremental, cada bicho é simulado **uma** vez por pista (K = 1) em 20 pistas [VERIFICADO: RELATORIO_SENTIDOS §1 "nota na plana do CF com K = 1"; `experiments/incremental_analise.py` (teste sem réplicas)] | MÉDIO |
| E5 | `docs/texto_grupo/index.html:108` e `:453` | "124 rodadas" | `web/data/custo.json`: **125** rodadas [VERIFICADO] | BAIXO (mas o site e o texto vão ser mostrados juntos) |
| E6 | `docs/texto_grupo/index.html:454` | "57.340 gerações" | `custo.json`: **56.836** [VERIFICADO] | BAIXO |
| E7 | `docs/texto_grupo/index.html:457` | "~460 dias de vida simulada" | `custo.json`: 467,7 dias (40.406.136 s) [VERIFICADO]. "~470" ou "~1,3 ano" | BAIXO |
| E8 | `README.md:308` | "a suíte atual rodou **5082** verificações" | O relatório do Coder de 29/11 dá 5128 e o DIARIO de 02/12 (Natureza) dá **5237**. 5082 < 5128 no mesmo código-base (`b231a2e`) [VERIFICADO: merge-base do ramo do README] sugere que parte dos testes foi pulada (talvez os de GPU, com a GPU ocupada) [INFERÊNCIA]. Rodar `./build/genese-tests` no HEAD com a GPU livre e citar o número | BAIXO |

## 2. Desatualizados (eram verdade quando escritos; deixam de ser com os relatórios de 03/12)

| # | arquivo:linha | o que está escrito | o que muda |
|---|---|---|---|
| D1 | `README.md:48` | "Uma campanha de evolução incremental está em andamento e ainda não tem relatório de resultados" | Terminou; relatório em `docs/RELATORIO_INCREMENTAL_2026-12-03.md` |
| D2 | `README.md:308` (§7.5) | "**ainda não tem relatório de resultados**; nenhum resultado é reivindicado aqui" | Idem. A §7.5 precisa do veredito da régua (ver o relatório, §0) |
| D3 | `README.md` §7 (falta) | — | Faltam a opção B (CFB) e a Natureza: `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md` |
| D4 | `docs/texto_grupo/index.html:395–405` (tabela) | "Metros na pista de treino [...] O veredito oficial virá da medição no processador em 20 pistas inéditas" | O veredito na CPU existe. A tabela de treino (GPU float, média do melhor nas últimas 50 gerações) pode ficar como "prévia", mas a tabela principal tem de ser a da CPU (relatório, §2) |
| D5 | `docs/texto_grupo/index.html:406` | "liberar um sentido não deu ganho claro [...] (as diferenças são da ordem de ±5%, do tamanho do ruído)" | Na CPU, as diferenças I3 − C3 e I4 − C4 vão de −7% a +16% (relatório, §2); "±5%" não vale. A conclusão "sem ganho claro pela régua" continua de pé, mas a frase do tamanho tem de mudar |
| D6 | `docs/texto_grupo/index.html:424` | "Já está rodando na GPU uma versão do teste do corpo fixo com corpos bons" | Terminou; resultado no relatório CFB/Natureza |
| D7 | `docs/texto_grupo/index.html:500` | roteiro: "testamos a ideia do professor de liberar um sentido por vez: não deu vantagem clara" | Continua certo pela régua; conferir a frase com o veredito do relatório (§0) antes de gravar o vídeo |
| D8 | `web/data/custo.json` | 125 rodadas, "em_andamento": `CFB_cego_E210` | Calculado em 02/12 12:14, antes da queda. Depois disso a fila CFB foi morta (vigia, 11:04 e 11:50) e relançada inteira às 19:10; a pasta `runs/CFB_cego_E210` daquela hora não existe mais [VERIFICADO: `ls runs/CFB_*` às 19:1x]. Regenerar com `python3 analysis/custo_computacional.py` depois das filas CFB e Natureza, e só então copiar os totais para o texto do grupo |
| D9 | `web/ciencia/` | não há seção da evolução incremental, da opção B nem da Natureza | Não é erro (o site não reivindica nada), mas a página Ciência termina nos sentidos de 29/11 |

## 3. Conferidos e certos (amostra; cada linha contra a fonte)

- README l. 276–281 (E2 e campanha longa): 8,16 × 3,04, U = 2, p = 0,0087, δ = +0,89, HL +4,99 [1,90; 7,58]; p = 0,94; 25,7 e 22,2 m, p = 0,48; 9,20 × 3,93, U = 4, p = 0,026, δ = +0,78, HL +5,25 [2,95; 10,97]; 2,2 × 1,8, p = 0,26; 27,6 m; 36,17 m (CV 0,000); +2,3 a +2,6 m (~9 a 11%); 12% com 10⁻⁹ [VERIFICADO: RELATORIO_E2 §1 e §3; RELATORIO_CAMPANHA_LONGA §1].
- README l. 285–286 (RE e SH): 0,14 × 0,37 m, HL −0,14 [−0,81; +0,33], p = 0,39; casca 0,56 → 0,07; p = 0,59; 24,6 → 12,5 m, U = 1, p = 0,0043, HL −13,75 [−19,10; −6,32] [VERIFICADO: RELATORIO_RE_SH §0].
- README l. 292–295 (terreno): 1,71 e 0,09 obstáculo; 3,27 e 1,36 m; 3,51 e 16,77 m; 0,324 × 0,476; 86% de osso; −2,34 e +2,12 m; 0,110 × 0,284 e 0,118 × 0,319; 15 das 25 na g340 [VERIFICADO: RELATORIO_TERRENO §0 e apêndice].
- README l. 299–304 (sentidos): 400 gerações, 100 simulações por célula; +29/+62/+15% (mediana +29%); 80% de validade; −7,6/+14,7/−6,5%; 40/55/30%; −8 e −18% [VERIFICADO: RELATORIO_SENTIDOS §0, §1, §2]. (O DIARIO de 29/11 escreve "lesão da visão: 7,6%, −14,7%, 6,5%", com o sinal da queda; o README e o relatório usam o sinal da mudança. Não é erro, mas a convenção difere.)
- README l. 35 (0,5 a 4 Hz; 20%), l. 259 (×1,5 a cada 4 gerações, teto 4,0), l. 260 (o 2º pior é reiniciado), l. 262 (20 gerações, 5 melhores) [VERIFICADO: `core/genome/cppn.cpp:31`; `core/evo/neat.hpp:161–168`; `core/evo/neat.cpp:440–446`].
- README l. 77 e `web/index.html:90` ("41 campeões") e `web/index.html:85` (1.500 gerações, 40.918 corridas): [VERIFICADO: `web/data/campeoes.json` tem 41; `runs/LG_lim_s17/log.csv` g1499 `evaluations` = 40918].
- Texto do grupo: 36,17 m e 149 voxels; geração 0 = 299 voxels e 1,47 m; 58 recordistas; último na g1.408 por mutação de ritmo [VERIFICADO: `web/data/trilha_LG_lim_s17.json`]; 1,75 / 10,72 / 21,05 m e 1 × 10⁻¹³ [VERIFICADO: DIARIO 19/11]; 2,4 → 6,3 m em 6 s, ~3,4× a lagarta [DIARIO l. 45]; 999 voxels; 28 a 31 × 18,4 m [DIARIO l. 261 e 283]; 5 a 12 trocas de forma, até 64% de osso [DIARIO l. 345–347]; cerca de 10 cm ~60% (62%) e 30 cm ~5% [DIARIO 24/11]; tabela de treino (2,41 ... 8,74) = PROXIMOS_PASSOS §1.5 [VERIFICADO]; 5,2 m e 7,3 m do controle positivo [PROXIMOS §1.6]; cercas de 20 cm 5/5 e 30 cm 2/5 [PROXIMOS §1.2]; "os sentidos são nove" [PLANO_SENTIDOS l. 114].
- Texto do grupo, legenda da figura dos bichos (`:289`): "o maior de todos (4) [...] 22,8 m" = `E2_corr_s7`, 677 voxels, 22,81 m [VERIFICADO: `campeoes.json`]. "o vice (2), de 35,8 m": **[NÃO VERIFICADO]** — nenhum campeão do `campeoes.json` tem 35,8 m (o 2º maior é `E2_lim_s6`, 34,92 m); 35,8 m é o RE_lim_s13 id 6597 na planície (PROXIMOS §1.6), que não está no site. Conferir de que bicho é a foto (2).

## 4. O que eu não conferi

- Os textos de `web/corrida/`, `web/duelo/`, `web/gallery/` e `web/viewer/` linha a linha (só procurei números com unidade); a diferença não commitada de `web/inicio.js`.
- O PDF em si (`docs/Genese_explicado_para_o_grupo.pdf`): conferi a fonte HTML; se o PDF foi gerado antes de alguma edição do HTML, pode divergir.
- `PROJETO_TECNICO.md` e `docs/PASSAGEM_DE_BASTAO.md` (fora do pedido). Lembrete: o PROJETO_TECNICO §14 ainda não registra o fim da campanha incremental, da opção B e da Natureza.

---

## 5. Acréscimos de 03/12 (tarde), pelo Auditor que assumiu a passagem

> HEAD agora `4d723d7`. Entre `5348966` e o HEAD, `README.md`, `docs/texto_grupo/` e as páginas com números não mudaram; só `web/inicio.js` (modo gravação, sem nenhum número) [VERIFICADO: `git diff --stat 5348966 HEAD`]. As linhas citadas nas §1 e §2 continuam valendo; reconferi E1, E2, E3, E4, E5–E7, D5, D6 e E8 nas linhas indicadas [VERIFICADO].
> `python3 analysis/verificar_ciencia.py` às 15:41: **252 OK, 0 erros** [VERIFICADO].
> `web/data/custo.json` **regenerado** por mim às 15:41 (`python3 analysis/custo_computacional.py`), depois do fim das filas CFB (04:26) e Natureza (14:50) e com 0 rodadas "em andamento". É a única mudança que fiz fora dos relatórios.

### 5.1 "Quanto custou" (valores novos, do `custo.json` de 03/12 15:41)

| arquivo:linha | escrito | certo (fonte: `web/data/custo.json`, 15:41) |
|---|---|---|
| `docs/texto_grupo/index.html:108` | "de 4 de novembro a 2 de dezembro de 2026, fizemos 124 rodadas [...] avaliamos cerca de dois milhões de bichos" | "a 3 de dezembro", **132** rodadas, "cerca de **2,2 milhões de simulações**" (o script conta simulações, não bichos distintos: `analysis/custo_computacional.py:14-16`) |
| `docs/texto_grupo/index.html:450` | "de 4 de novembro a 2 de dezembro de 2026" | "a 3 de dezembro" |
| `docs/texto_grupo/index.html:453` | 124 rodadas | **132** |
| `docs/texto_grupo/index.html:454` | 57.340 gerações | **59.493** |
| `docs/texto_grupo/index.html:455` | "~2,0 mi bichos avaliados" | "~2,16 mi **simulações** de 20 s" (2.158.275) |
| `docs/texto_grupo/index.html:456` | ~29 dias de processamento | **~30 dias** (30,18) |
| `docs/texto_grupo/index.html:457` | ~460 dias de vida simulada | **~500 dias** (499,0; 1,37 ano) |

Substitui E5, E6, E7 e D8 (§1 e §2).

### 5.2 Novos itens

| # | arquivo:linha | o que está | o que deveria estar / por quê | gravidade |
|---|---|---|---|---|
| N1 | `analysis/custo_computacional.py:33-41` (`FAMILIAS`) | os prefixos `C2_`, `C3_`, `C4_`, `F_` (controles e "tudo junto" do incremental) e `NAT_` (Natureza) não estão na lista | caem em "Outras": a família "Evolução incremental" mostra **9** rodadas, mas são **21** (I2–I4, C2–C4 e F × 3 sementes) [VERIFICADO: contagem de `runs/*/log.csv` por prefixo]; a Natureza (6) também vai para "Outras" (47 rodadas). Os totais estão certos; só a divisão por família está errada | BAIXO (aparece no site se a página mostrar as famílias) |
| N2 | `analysis/custo_computacional.py:97-99` | "em andamento" = `log.csv` modificado há menos de 15 min | marca como "em andamento" uma rodada que terminou há menos de 15 min (aconteceu às 14:51 com as duas `NAT_*_hexa`) [VERIFICADO]. Regenerar sempre ≥ 15 min depois do fim da fila, ou trocar o critério pela linha "Melhor de todos" do `.out` | BAIXO |
| N3 | `web/viewer/wasm/genese-live.wasm` (02/12 11:10, commit `e25592a`) | WASM compilado **antes** da Natureza (`aab8407`, 02/12 12:02) | o leitor de genoma dessa versão procura só as chaves conhecidas (`git show e25592a:core/genome/cppn.cpp`, `fromJson`, l. 457–510) e **ignora `fixedGrid` em silêncio**: um bicho `NAT_*` seria desenhado com o corpo da CPPN, outro bicho. Demonstrei o efeito com a ferramenta de análise antiga: o mesmo genoma do `NAT_cego_quad` g000 vira **108 voxels** (o certo é 168/32/72) [VERIFICADO: `tcpu_cf forma` × `tcpu_nat forma`]. **Recompilar o WASM do HEAD e rodar `tests/determinism_wasm.sh` antes de exportar qualquer bicho da Natureza** | ALTO se um bicho NAT for ao site; nulo se não for |
| N4 | `docs/texto_grupo/index.html:289` | "o vice (2), de 35,8 m" | 35,84 m é a nota da **GPU** do campeão do `E2_lim_s6` (`docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md:284`); o `campeoes.json` (CPU) dá **34,92 m** para o mesmo bicho [VERIFICADO: os dois números]. [INFERÊNCIA] a foto (2) é o `E2_lim_s6` e o número certo é **34,9 m**; conferir a foto | BAIXO |
| N5 | `docs/texto_grupo/index.html:470` (glossário, "Caos") | "cada bicho final é simulado dez vezes [...] e vale a média" | mesmo problema do E4: vale só para a planície (K = 10); no terreno, nos sentidos, no incremental, no CFB e na Natureza é K = 1 por pista, em 20 pistas | MÉDIO |
| N6 | `docs/texto_grupo/index.html:424` (D6) | "Já está rodando na GPU uma versão do teste do corpo fixo com corpos bons [...] para medir quanto o corpo manda e se a visão passa a servir" | Terminou. Texto sugerido: "Com dois corpos bons, o cérebro quase não acrescentou (+3% e +6%, dentro do ruído) e a visão continuou sem uso (−2,5% e −7,9% ao tapá-la); cegos, esses corpos já chegam aonde o cérebro tinha levado os corpos fracos" (`docs/RELATORIO_CFB_NATUREZA_2026-12-03.md` §0 e §2) | MÉDIO |
| N7 | `README.md` §7 (falta) | — | Acrescentar a opção B e a Natureza (`docs/RELATORIO_CFB_NATUREZA_2026-12-03.md`), como **descritivas** (n = 2 e 3 corpos, 1 rodada por braço). Números citáveis estão no §0 e no §3 do relatório | MÉDIO |
| N8 | `README.md:308` (§7.5) e D1/D2 | "ainda não tem relatório" | o relatório existe; as colunas do s14 que faltavam (ponte, difícil, plana e lesões do C4 e do I4) foram preenchidas hoje à tarde (`docs/RELATORIO_INCREMENTAL_2026-12-03.md` §2.1 e §2.3). **Nenhum veredito da régua mudou.** O F_s14 (ponte, difícil, plana e lesões) ainda rodava às 17h | — |
| N9 | `PROJETO_TECNICO.md` §14 | não registra o fim do incremental, da opção B e da Natureza | atualizar o roadmap (regra do `CLAUDE.md`) | BAIXO |
