# Relatório do Coder: terreno, etapas 1 a 3 (23/11)

Etapas 1, 2 e 3 estão feitas e commitadas. A decisão que bloqueia a campanha é o atrito de parede, descrita no item 4 abaixo.

**Commits** (sem linhas de atribuição ao Claude; `web/viewer/data/index.json` modificado ficou de fora, não é meu):
- `9dfe6aa`: etapas 1 e 2 (calibração, `calibratedTrackSpec()`, DIARIO, gráficos `docs/figuras/trackcal_*.png`, o `PASSAGEM_CODER_2026-11-23.md`). O código do trackcal já estava no `c6818fe`.
- `fdde897`: etapa 3.

## Calibração (1.200 simulações de obstáculo e 100 de parede, 8 campeões do E2, K = 5)
Critério à risca: mediana entre os campeões, 80% → 10%, primeiro cruzamento. "Inválido" conta como falha, como na evolução (nota 0).

| tipo | tamanhos (cm) | passam (mediana) | inválidas (mediana) |
|---|---|---|---|
| degrau | 2/5/8/10/15/20/30 | 100/100/0/60/10/0/0 % | 0/0/100/0/20/30/10 % |
| cerca | 5/10/15/20/30/40 | 90/0/0/0/0/0 % | 0/50/70/70/10/40 % |
| buraco | 10/20/30/40/50/60 | 100/100/40/0/0/0 % | 0/0/10/70/100/30 % |
| lombada | 2/4/6/8/12 | 100/50/60/0/0 % | 0/50/0/90/90 % |

**TrackSpec escolhida** (`calibratedTrackSpec()` em `core/physics/terrain.hpp`; o `TrackSpec()` padrão e a pista `--world track` antiga não mudaram):

| campo | mínimo | máximo |
|---|---|---|
| degrau | 5,6 cm | 7,7 cm |
| cerca | 5,6 cm | 9,4 cm |
| buraco | 23,3 cm | 37,5 cm |
| lombada | 2,8 cm | 7,7 cm |

O início plano é `startFlat` = 1,5 m. Ela é provisória pelos motivos abaixo.

## O que achei ao desconfiar dos dados
1. **394 das 1.200 simulações (33%) foram invalidadas por "velocidade impossível" (> 25 m/s).**
   - Sete dos oito campeões têm 13 a 78% de simulações inválidas; só a lagarta e o E2_atual_s8 ficam em 0%. Na planície nenhum é inválido.
   - O pico vem no primeiro contato, até num degrau de 2 cm (E2_lim_s6: 26,9 m/s).
   - Por diagnóstico, o ponto que dispara está em voo livre e acelera de 25 a 33 m/s em ~6 sub-passos. É energia elástica liberada depois de o corpo ficar preso.
   - Numa cópia local da física sem o atrito estático de parede, vários casos viram válidos e passam (E2_puro_s6 passa degraus de 2 a 10 cm), mas outros continuam inválidos. A causa é parcial e não está isolada. **Não mexi na física.**
2. **Duas leituras dão dificuldades bem diferentes.** Contando só as simulações válidas, as faixas dão degrau 16,0 → 19,5 cm, cerca 11,0 → 14,5, buraco 32,0 → 39,0 e lombada 6,8 → mais de 12. A primeira tabela é o que a seleção vê hoje; a segunda seria a dificuldade de escalada sem o catapultamento. Os dois conjuntos estão no DIARIO.
3. **As curvas por corpo não são monótonas e são quase tudo-ou-nada.** A perturbação de frequência de 1e-8 quase nunca separa as 5 réplicas, então o n efetivo é 8 corpos e a mediana é grosseira.
4. **O `startFlat` medido foi 1,0 m, e a spec diz 1,5 m, como você pediu.** Seis simulações de conferência mostram casos individuais mudando de resultado (E2_puro_s6, degrau de 5 cm: inválido com 1,0 m, válido e 26 m com 1,5 m). Não medi o efeito agregado.
5. **O quadrúpede feito à mão anda só 0,5 m em 20 s na planície.** Ele nunca chega ao obstáculo (0% em tudo) e é inútil na calibração.
6. **Parede e poço de 1 m: nenhum corpo passou (0/50) e nenhum escapou do poço (0/50).**
   - O critério do plano ("ponto mais baixo > 5 cm por mais de 1 s") disparou em 2 campeões (até 2,75 s). Quadro a quadro são pulos de 0,2 a 0,4 s ao bater na parede, não corpo pendurado.
   - Conclusão: sem exploit de escalada. O critério soma tempo no ar e não distingue pulo de pendurado.

## Etapa 3 (`genese-evolve --track-per-gen 1 [--track-spec default|calibrated] [--track-set campo=valor,...] [--track-validation N]`)
- **Pista da geração.**
  - Uma por geração, sorteada por um PCG32 dedicado (semente da rodada + geração), comum a filhos, imigrantes, síntese, genocídio e pais reavaliados.
  - Os pais são reavaliados com a frequência exata: a fonte de variação é a pista.
  - Só K = 1 é aceito (K > 1 é recusado).
  - O avaliador em lote da GPU já lia o terreno de `cfg.world`, então o caminho normal serve.
- **Nota.** Média acumulada nas pistas vistas, sem janela. `bornGen` mais `n_eval` tornam a nota recalculável.
- **Recorde.**
  - É a média em 3 pistas de validação fixas (faixa de sementes 0x2…, disjunta do treino 0x1… e do teste 0x3… por construção).
  - Só roda quando o melhor da geração é um indivíduo novo e válido no topo (cache por id).
  - As 3 simulações vão num lote só na GPU (`trackBatchEvaluator`) e não entram em `evaluations`.
  - `--robust-record` fica desligado nesse braço.
- **Registro** (só com a opção): `config.txt` com todos os campos do `TrackSpec` (17 dígitos), K e sementes de validação; `log.csv` com `track_seed`; `lineage.csv` com `born_gen`; população com `bornGen`; `audit.csv` com as validações; replays com a pista da geração.
- **Testes.** `genese-tests` com **4239 verificações, 0 falhas**. O teste novo "[terreno 3]" usa um avaliador de mentira e cobre:
  - sementes puras e em faixas disjuntas;
  - cada geração avalia todos e só na sua pista;
  - nota do pai = média das pistas vistas;
  - a sequência aleatória principal não muda;
  - `evaluations − reevaluations` = avaliações dos filhos;
  - recorde monótono, id validado uma vez, 3 notas por validação;
  - lote com um terreno por indivíduo = chamadas em fila;
  - avaliação real na CPU: 1 thread = 4 threads bit a bit, e o recorde = média das 3 pistas recalculada à parte;
  - com a opção desligada, nada muda.
  - `genese-detcheck`: hashes das criaturas feitas à mão iguais (lagarta 8dcfd6a3bed8d1bb, quadrúpede f2170dadfc0597cf, bloco 03ca562d d208e13a).
- **Portão de identidade.** Config da LG_lim, semente 12, **40 gerações na GPU**, opção desligada. O executável novo (md5 3724f249…) contra o congelado `runs/bin_fase3` (md5 3cd6e07f…): `log.csv` (sem `seconds`), `lineage.csv`, `audit.csv`, `best.jsonl`, `population.jsonl` e as populações das gerações 0, 10, 20, 30 e 39 saem **byte a byte idênticos**. A única mudança de código depois dessa compilação foi uma guarda no construtor (`trackPerGen` ignorado, com aviso, se a seleção não é AFPO), que não age com a opção desligada.
- **Teste curto na GPU.**
  - 8 gerações com pop 25, 10³ e 20 s rodaram e gravaram todos os arquivos.
  - O recorde de 3,32 m foi aceito.
  - Levou ~50 a 70 s por geração com a máquina disputada.

## Pendências e riscos
1. **Decisão sua: o atrito de parede.** Mexer ou não nele (opção desligada por padrão, terreno plano continuando bit a bit igual) antes de gastar GPU na campanha. Se mexer, refaço a calibração (o trackcal é retomável, 1 a 7 h de CPU). Até lá a `calibratedTrackSpec()` é provisória.
2. **Regra de pai inválido.** Na pista, nascer inválido vale nota 0 e o indivíduo morre. Mantive a regra existente de que um pai inválido na avaliação original nunca é reavaliado. Isso pressiona contra corpos violentos, não contra corpos que não sobem.
3. **Validação do recorde.** Usa o avaliador da população (GPU em float) quando há GPU. A confirmação em double na CPU é a etapa 4.
4. **Não feito:** etapa 4 (`gpu-check --track-seeds`, banco de 20 pistas inéditas, `confirmar_cpu.py --tracks`, razão de generalização). A etapa 0 não era para fazer.
5. **Teste adicional do Auditor** (planície com `--reeval-survivors` sem perturbação = pista plana com `--track-per-gen 1`): não dá para desligar a perturbação no modo planície, então a equivalência exata não foi testada. O terreno plano = chão antigo bit a bit já era coberto pelo teste 17. Está registrado no DIARIO.
6. **WASM.** O build WASM não foi refeito, porque nenhuma mudança toca `live.cpp` nem a física. [NÃO TESTADO] o determinismo nativo × WASM depois destes commits.
7. **Lançado:** nenhuma rodada longa. Os testes de GPU e de identidade usaram `runs` fora do repositório, no diretório temporário.
