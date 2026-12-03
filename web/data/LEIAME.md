# Dados do site (versionados)

Tudo aqui é pequeno e vem de `runs/` (que não vai para o git) por scripts reprodutíveis. **Nada é editado à mão.**

| Arquivo | Origem | Como regenerar |
|---|---|---|
| `campeoes.json` | genomas dos campeões do E2, da campanha longa e do experimento da queda radial | `python3 analysis/exportar_site.py` (regras em `experiments/site_campeoes.json`) |
| `campeoes_terreno.json` | (opcional) campeões do experimento de terreno TR × TR0 | `python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_terreno.json --saida web/data/campeoes_terreno.json` |
| `campeoes_cerebro.json` | os bichos COM CÉREBRO (corpo fixo; CF_cerebro_s12/s13/s14, ids 10161, 9827, 10144) e o par cego do s13 (CF_cego_s13, id 10293), escolhidos pelo relatório dos sentidos (§8) | `python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_cerebro.json --saida web/data/campeoes_cerebro.json` (as notas `nota_banco`/`nota_plana` são CALCULADAS dos CSVs da análise) |
| `campeoes_cfb_nat.json` | cinco bichos de 03/12: o par de gêmeos da opção B (CFB_cerebro_E210 id 6671 e CFB_cego_E210 id 7029, mesmo corpo de 244 voxels), a lagarta e o quadrúpede da Natureza (NAT_cego_lagarta id 7492, NAT_cerebro_quad id 7661; corpo de GRADE gravado no genoma, `fixedGrid`) e o melhor do incremental (F_s13 id 38081; banco de pistas 100 a 119, diferente dos outros) | `python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_cfb_nat.json --saida web/data/campeoes_cfb_nat.json`. **Os bichos NAT só são desenhados certo pelo WASM recompilado em 03/12**; um WASM anterior à Natureza ignora `fixedGrid` em silêncio e simula outro corpo |
| `cartas.json` | o TEXTO das cartas do "Escolha seu competidor" (nome, apelido, descrição, treino) e a lista de arquivos de campeões que as alimentam. É editorial (escrito à mão) e **não pode trazer desempenho**: `verificar_ciencia.py` confere | escrito à mão; conferido por `python3 analysis/verificar_ciencia.py` |
| `custo.json` | "Quanto custou": rodadas, gerações, avaliações, dias de máquina e de vida simulada, somados dos `runs/*/log.csv` | `python3 analysis/custo_computacional.py` |
| `trilha_LG_lim_s17.json` | os recordistas da rodada `LG_lim_s17` (do `best.jsonl`), da geração 0 à 1.408 | `python3 analysis/exportar_trilha.py` |
| `ciencia.json` | números dos relatórios em `docs/`, cada um com a fonte | escrito a partir dos relatórios; conferido por `python3 analysis/verificar_ciencia.py` |

Cada campeão carrega a **origem** (rodada, id, geração da população salva), a nota medida (S2-f, CPU em double, K = 10) e
como simulá-lo para reproduzir a avaliação da rodada (`avaliacao`: grade, duração, regra de velocidade, pista).
O navegador roda o mesmo núcleo C++ em WebAssembly: a nota que ele calcula (planície, 20 s) é a `nota_n0` gravada
(conferido em 25/11 para os 41 campeões, diferença 0 em todos; ver `docs/DIARIO.md`). Conferido de novo em 03/12 com o WASM recompilado: 41 de 41 e, para os cinco bichos novos, nota do navegador = CPU nativa em `double`, 17 dígitos, em duas pistas. A referência é a **CPU em `double`** (a confirmação), não a GPU em `float` que fez a evolução.

## Como entram os bichos das próximas rodadas no "Escolha seu competidor"

1. Escolha os bichos num manifesto do mesmo formato de `experiments/site_campeoes_cerebro.json` (grupos `lista`: rodada, id, geração da população; as notas podem vir de um CSV da análise com `banco_csv`/`plana_csv` + `csv_dir`) e rode `analysis/exportar_site.py --manifesto ... --saida web/data/campeoes_<nome>.json`.
2. Acrescente o arquivo à lista `arquivos` de `cartas.json` e escreva uma carta por bicho (`chave` = `rodada_idN`, `nome`, `apelido`, `descricao`, `treino`). Cartas cujo arquivo ou chave não existe são ignoradas pelo site (por isso dá para deixar a carta pronta antes da rodada terminar).
3. `python3 analysis/verificar_ciencia.py` confere que as cartas não trazem número de desempenho e que as chaves existem.
O bicho com cérebro precisa do bloco `"brain"` no genoma (o exportador copia o genoma inteiro) e `avaliacao.cerebro = true` (lido do `config.txt`: `brainOn=1`); o WASM em `web/viewer/wasm/` já monta o cérebro sozinho.
