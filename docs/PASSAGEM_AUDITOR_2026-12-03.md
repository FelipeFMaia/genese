# Passagem do Auditor (2026-12-03): tarefas 2 (CFB e Natureza) e 3 (conferência dos números)

> Escrito pelo Auditor que fez a tarefa 1 (veredito do incremental, `docs/RELATORIO_INCREMENTAL_2026-12-03.md`), por causa do limite de contexto. Rótulos: **[VERIFICADO]**, **[NÃO VERIFICADO]**, **[INFERÊNCIA]**.
> Scripts e ferramentas (fora do git): `SP=/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/fim`.

---

## 1. Tarefa 2: opção B (CFB) e Natureza

### 1.1 Estado das filas (02/12, ~19h20)
- **CFB** (`experiments/sentidos_CFB_jobs.txt`, `runs/bin_sentidos_cf`, md5 `860673b1…`): relançada às **19:10** de 02/12 pelo `lancar.sh` (fumaça OK; `runs/sentidos_CFB_jobs.log`). 4 rodadas, 2 vagas: primeiro `CFB_{cego,cerebro}_RE13`, depois `CFB_{cego,cerebro}_E210`. Ritmo medido às 19:16: ~55 s/geração com 4 processos na GPU → cada par ~4,5–5 h [INFERÊNCIA]. Fim provável: RE13 ~00–01h, E210 ~05–07h de 03/12.
- **Histórico a registrar no relatório** [VERIFICADO: `runs/SANIDADE_ALERTAS.log`]: no 1º lançamento (manhã de 02/12) o vigia matou `CFB_cerebro_RE13` (11:04, "22 simulações com NaN/explosão") e `CFB_cego_RE13` (11:50, 21) e parou a fila. O orquestrador mudou a regra para **taxa > 2%** (commit `a3ef4a4`; era contagem > 20; a taxa real era ~0,3%). A máquina caiu depois; a fila foi relançada do zero, mesmas sementes. Não é defeito do código, mas a regra do vigia mudou no meio da campanha: declarar.
- **Natureza** (`experiments/natureza_jobs.txt`, `runs/bin_natureza`, md5 `a6066ce9…`): `runs/natureza_agora.sh` roda o **portão de identidade de 40 gerações na GPU** (`runs/_portao_natureza/`, `old.out`/`new.out`) e, **só se passar**, lança a fila (6 rodadas `NAT_{cego,cerebro}_{quad,lagarta,hexa}`, 2 vagas, 300 gerações). Às 19:20 o portão estava na geração ~1. A saída do script vai para `runs/natureza_agora.out` (estava vazio). **Conferir primeiro se o portão passou** (linhas "IGUAL"/"DIFERE" e "portão OK; lançando a natureza").
- Ninguém relança nada; se algo falhar, registrar a causa (`runs/SANIDADE_ALERTAS.log`, `runs/*.sanidade.log`, `runs/<fila>.log`).

### 1.2 Ferramentas de análise já compiladas e conferidas (ABI, SANIDADE §7)
| ferramenta | fontes | biblioteca | conferência |
|---|---|---|---|
| `$SP/tcpu_cf` | `git archive ee76066 core analysis/terreno_cpu.cpp` (o commit da correção do `--fixed-body`; o executável foi feito de `7c07da3` + essa correção, `gitDiffMd5=92b443d7…`) | `runs/bin_sentidos_cf/libgenese_core.a` | reproduz **bit a bit** (17 dígitos) a linha do `CF_cerebro_s12` id 10355, pista 40, intacto e lesão `visao`, de `runs/sentidos_analise/CF/` [VERIFICADO] |
| `$SP/tcpu_nat` | `git archive 0799fed ...` (HEAD do congelamento da Natureza) | `runs/bin_natureza/libgenese_core.a` | reproduz a mesma linha do CF bit a bit [VERIFICADO]; **não** testado num genoma com `fixedGrid` (não havia rodada NAT pronta) — conferir 1 indivíduo da g000 de uma NAT contra a nota que o `genese-gpu-check` congelado der em double, ou ao menos que os voxels/músculo/osso batem com o `config.txt` |
- As revisões de comentário mescladas em `824a657` não mudam código (só linhas de comentário) [VERIFICADO: `git diff 0799fed 824a657 -- core gpu apps wasm` sem linha de código].
- **Nunca** compilar a ferramenta com `-Icore` da árvore atual contra uma `.a` congelada (dá `std::bad_alloc` ou, pior, números errados em silêncio).

### 1.3 Script pronto (não rodado)
`$SP/scripts/cfb_nat.py <OUT> <threads> [fases]` — o procedimento do CF de 29/11 (`runs/sentidos_analise/scripts_auditor/cf_analise.py`), adaptado:
- estágio 1: genomas distintos de g280, g290, g299, pistas `bank:60-64`; os 5 melhores pela média (inválida = 0; o CF não tinha filtro de validade);
- estágio 2: os 5 no `bank:40-59`; B0 (CFB: o genoma do arquivo de `experiments/sentidos_corpos/`; NAT: o 1º da `population_g000.jsonl`, os 25 são cópias) no mesmo banco; plana k = 0;
- lesões do braço com cérebro: fase `les` = `visao` e `delta`; fase `les2` = `tato` e `mensagens`;
- variável `SO=RE13,E210,quad,lagarta,hexa` para rodar só alguns corpos; pula o par se a `population_g299.jsonl` ainda não existe; retomável.
- Exemplo: `cd <raiz>; SO=RE13 nice -n 15 python3 $SP/scripts/cfb_nat.py $SP/cfbnat 2 b0 e1 e2 plana les` (saída fora de `runs/`).
- Custo estimado [INFERÊNCIA]: ~400 simulações por braço cego e ~600 por braço com cérebro; CFB ~10 s/simulação, NAT ~5 s → ~5 h com 2 threads, ~2,5 h com 4 (só depois de a GPU liberar).

### 1.4 O que medir e escrever (`docs/RELATORIO_CFB_NATUREZA_2026-12-03.md`, descritivo)
- tabela B0 / cego / cérebro no banco 40–59, validade, obstáculos por pista, maior cerca e degrau, plana; ganho do cérebro; lesões δ = 0 e visão (≥ 20% de queda = "usa");
- **comparar com o CF de 29/11** (corpos 5715/11986/14494: cego 5,46/5,92/5,32; cérebro 7,03/9,58/6,10; lesão da visão −7,6/+14,7/−6,5%) e com o **controle positivo** dos mesmos corpos cegos e sem treino (PROXIMOS_PASSOS §1.6, banco 100–119: 6597 7,26 m; 9966 3,53 m, 11/20 válidas) — atenção: bancos diferentes (40–59 × 100–119);
- pergunta central: "com um corpo capaz, o cérebro e a visão passam a servir?" (Pigozzi 2023);
- n = 2 corpos (CFB) e 1 semente por corpo (NAT): **descritivo**, sem régua;
- Natureza: os corpos partem de ~0,3–0,4 m com ritmo aleatório (DIARIO 02/12); o hexápode tem pernas de 1 voxel que se esmagam ("voxel invertido") → olhar a validade;
- indicar 2 ou 3 bichos para o site/vídeo (rodada + id), com a nota no banco e na planície, e conferir que o `exportar_site.py` aceita genomas com `fixedGrid` e que o WASM do site foi recompilado com a Natureza (DIARIO 02/12, limite iii: "o site só desenha esses genomas depois de recompilar o WASM").
- Lembrete do incremental (tarefa 1): a validade dos bichos com cérebro cai na pista (s13: 90–94%); o float × double muda a validade em até 10 de 50 simulações.

## 2. Tarefa 3: conferência dos números

- **Rascunho já escrito:** `docs/CONFERENCIA_FINAL_2026-12-03.md` (README, site e texto do grupo; 8 errados e 9 desatualizados listados com arquivo:linha; a §3 lista o que conferi e está certo).
- `analysis/verificar_ciencia.py`: 252 OK, 0 erros (02/12 ~19h15) [VERIFICADO]; ele não cobre o README, o texto do grupo nem os textos fixos das páginas.
- **Falta:** (a) acrescentar os itens que dependem do relatório CFB/Natureza (README §7, texto do grupo l. 424, site); (b) reconferir depois que o orquestrador corrigir; (c) o PDF em si (conferi só a fonte HTML); (d) `web/inicio.js` tem diferença não commitada (não conferi); (e) "o vice (2), de 35,8 m" da legenda (`docs/texto_grupo/index.html:289`) — não achei o bicho no `campeoes.json`; (f) `custo.json` tem de ser regenerado depois das filas (conta uma rodada morta e relançada), e só então o texto do grupo copia os totais.

## 3. Processos
- Nenhum processo meu ficou rodando (03/12 ~06h15): matei a minha análise extra (C2_s14 parcial; I1 não rodado) às 03:24 para dar CPU à régua, e a análise mínima de I4_s14/F_s14 terminou às 06:04.
- A passada do orquestrador (`runs/incremental_analise_todas.log`) continua em C4_s14 e depois fará I4_s14 e F_s14 completos (ponte, difícil, plana, lesões). Os meus CSVs de seleção/teste/visão de I4_s14 e F_s14 em `$SP/runs/incremental_analise/` são idênticos por construção; se quiser poupar ~2 h, o orquestrador pode copiá-los para `runs/incremental_analise/<braço>/` (o script pula etapas prontas). Ao fim, conferir que os números da passada completa batem com os do relatório incremental §2.
- Atenção: a análise incremental compete pela CPU com a análise CFB/Natureza; rodar uma de cada vez.
