# Dados do site (versionados)

Tudo aqui é pequeno e vem de `runs/` (que não vai para o git) por scripts reprodutíveis. **Nada é editado à mão.**

| Arquivo | Origem | Como regenerar |
|---|---|---|
| `campeoes.json` | genomas dos campeões do E2, da campanha longa e do experimento da queda radial | `python3 analysis/exportar_site.py` (regras em `experiments/site_campeoes.json`) |
| `campeoes_terreno.json` | (opcional) campeões do experimento de terreno TR × TR0 | `python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_terreno.json --saida web/data/campeoes_terreno.json` |
| `trilha_LG_lim_s17.json` | os recordistas da rodada `LG_lim_s17` (do `best.jsonl`), da geração 0 à 1.408 | `python3 analysis/exportar_trilha.py` |
| `ciencia.json` | números dos relatórios em `docs/`, cada um com a fonte | escrito a partir dos relatórios; conferido por `python3 analysis/verificar_ciencia.py` |

Cada campeão carrega a **origem** (rodada, id, geração da população salva), a nota medida (S2-f, CPU em double, K = 10) e
como simulá-lo para reproduzir a avaliação da rodada (`avaliacao`: grade, duração, regra de velocidade, pista).
O navegador roda o mesmo núcleo C++ em WebAssembly: a nota que ele calcula (planície, 20 s) é a `nota_n0` gravada
(conferido em 25/11 para os 41 campeões, diferença 0 em todos; ver `docs/DIARIO.md`).
