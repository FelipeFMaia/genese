# Relatório do Coder: itens 3, 4 e 8 do terreno (24/11)

Itens 3, 4 e 8 e o banco grande float × double estão fechados e commitados em 2 commits, sem linhas de atribuição ao Claude. O piloto TR_piloto_s12 rodou 30 gerações a 1,81 simulações/s com 1,6% de inválidas. Ele achou um problema que precisa de decisão sua antes da campanha (seção "Decisões para você"). Nenhuma campanha foi lançada.

**Commits**
- `cf64e57`: código do item 3.
  - nova `calibratedTrackSpec()` e teste atualizado;
  - teto de explosão da V2 em 100 m/s, em `params.hpp`, na GPU e no `reeval`;
  - `analysis/trackcal2.py` com padrão 100;
  - 4 figuras `docs/figuras/trackcal2_*.png`;
  - `e34_verificacao.sh` com a variável `GENS`;
  - correção em `gpu/sim_batch.cu`;
  - `web/viewer/wasm/genese-live.wasm` recompilado.
- `cd8227d`: entrada do DIARIO de 24/11, antes de "Planos futuros", mais o roadmap do `PROJETO_TECNICO.md`.
- `web/viewer/data/index.json` já estava modificado antes de eu começar; não commitei.

**Item 3, recalibração**
- Medição: 3.480 simulações em CPU double, 22 campeões, 29 tamanhos × 5 fases de contato. Média das taxas por corpo, IC 95% por bootstrap sobre os corpos.
- Curvas, em % que passam [IC 95%]:

| tipo | tamanho (cm) → % que passam [IC 95%] |
|---|---|
| degrau | 2: 98 · 5: 95 · 8: 79 [66–90] · 10: 74 · 15: 50 · 20: 24 · 30: 6 · 40: 2 |
| cerca | 5: 92 · 10: 62 · 15: 45 · 20: 25 · 30: 5 · 40: 1 · 60: 0 |
| buraco | 10: 99 · 20: 94 · 30: 78 · 40: 58 · 50: 35 · 60: 8 · 80: 2 |
| lombada | 2: 94 · 4: 89 · 6: 75 · 8: 69 · 12: 56 · 16: 35 · 24: 19 [9–31] |

- Cruzamentos, em cm:

| tipo | mínimo (80%) [IC 95%] | máximo (10%) [IC 95%] |
|---|---|---|
| degrau | 7,8 [6,3–11,1] | 27,9 [23,3–32,9] |
| cerca | 7,0 [5,9–8,6] | 27,7 [23,0–31,0] |
| buraco | 28,8 [24,0–34,7] | 59,3 [57,1–70,0] |
| lombada | 5,2 [4,0–7,1] | não cruza (19% em 24 cm) |

- **TrackSpec final:**
  - `startFlat` 1,5 m;
  - degrau 0,078–0,279;
  - cerca 0,070–0,277;
  - buraco 0,288–0,593;
  - lombada 0,052–0,240;
  - demais campos no padrão.
- **Decisão minha, fora da auditoria:** como a lombada não chega a 10%, usei o fim do intervalo medido (24 cm) como máximo. Extrapolar daria cerca de 28 cm.
- A pista ficou bem mais difícil que a calibração provisória de 23/11. Aquela media o detector antigo; esta mede habilidade.
- Checagens de desconfiança:
  - Médias monótonas, com dentes só por corpo.
  - 62% das células corpo × tamanho dão o mesmo resultado nas 5 fases (eram 90%), então o n efetivo é 22 corpos e os IC são largos.
  - 214 simulações (6,1%) terminam em "voxel invertido" ou NaN e contam como falha.
  - O quadrúpede feito à mão nunca anda na rotação escolhida; ele só aparece nos gráficos.
- A sensibilidade ao atrito de parede (`wallFrictionScale` 0,5) não foi feita.

**Teto de explosão**
- Fixei 100 m/s (era 60; afeta só a V2).
- Maior velocidade de ponto em simulação válida: 83,5 m/s na calibração e 93,7 m/s (nota 7,5 m) no E-0. Com 60, sete simulações boas da calibração seriam mortas, cinco delas que passaram o obstáculo.
- Explosões reais vão a 1e27 m/s ou NaN. Só a lombada muda entre 60 e 100, em até 3 pontos por tamanho.
- O limite físico de tunelamento é 120 m/s (5 cm de célula por sub-passo). A margem sobre 93,7 é de 7% com 100 e de 28% com 120. Os dados não distinguem os dois valores.

**Item 4, E-0** (10 corpos × 20 pistas, TrackSpec nova)
- σ²_corpo 18%, σ²_pista 3%, σ²_resíduo 78%.
- Razão σ²_pista/σ²_corpo = 0,17, IC 95% de 0,07 a 3,42. Cai entre 5% e 25% da regra da auditoria, então a normalização é recomendada.
- **Conclusão:** manter a normalização por percentil ligada, que já é o padrão. O IC largo vem de só 10 corpos, e não dá para excluir uma razão ≥ 25%.
- O resíduo domina: uma simulação isolada ordena mal os corpos (confiabilidade ≈ 0,19). K = 1 por geração só se sustenta com a reavaliação dos pais (nota acumulada). Isso é inferência do modelo aditivo.
- 14% das simulações do E-0 são inválidas.

**Banco grande float × double** (10 genomas da população final do piloto × 20 pistas = 200 simulações)
- Concordância de validade: 200/200 = 100%.
- Limitação: as 400 simulações foram todas válidas (0 inválidas em cada lado). O teste não confere os detectores perto do limiar.
- Notas: 9 dos 10 genomas concordam entre 1 e 3%. O id 623 dá CPU 0,00 × GPU 2,15 (explicado abaixo).

**Item 8, piloto TR_piloto_s12** (30 gerações, GPU, `--track-spec calibrated`, V2, teto 100)
- Velocidade: 1.504 simulações em 829,1 s = 1,81 por segundo (27,6 s por geração).
  - A conta da régua com 312 mil simulações dá cerca de 48 h de GPU, contra 54 h estimadas pela auditoria.
- Inválidas: 24/1.504 = 1,6%, dentro da meta de < 2%.
  - É 12% nas gerações 0–1 (população aleatória) e 0,6% da geração 10 em diante.
- Picos acima de 25 m/s: 83/1.504 = 5,5% (3,3% da geração 10 em diante).
- Recorde: 2,326 m (id 215, geração 8), média da GPU float nas 5 pistas de validação; 3 de 18 validações aceitas.
- Forma: a população final tem 19 corpos de 100 a 189 voxels e um de 1.000, com osso em 11 deles.
  - É uma rodada de 1 semente e 30 gerações; serve para medir custo e mecânica, não para ler a forma.
- `e34_verificacao.sh` nas gerações 0, 10, 20 e 29: GPU double = CPU double bit a bit em 16/16 criaturas.
- `confirmar_cpu.py --tracks`, top 5:
  - Nota de treino recalculada em CPU double bate com a gravada em 4 de 5.
  - Razão de generalização no banco de 20 pistas: 0,93; 0,96; 0,90; 1,07.
  - Validade float × double: 20/20 em cada um.
  - A exceção é o id 623, o de maior nota de seleção.

**Outras verificações**
- `genese-tests`: 4.336 verificações, 0 falhas. O total anterior era 4.346; a contagem varia com o número de obstáculos que as pistas novas geram nos laços do teste.
- `tests/determinism_wasm.sh` com o WASM recompilado (Emscripten 7.0.0): 10 de 10 casos idênticos bit a bit.
  - Hashes do `detcheck`: lagarta 8dcfd6a3bed8d1bb, quadrúpede f2170dadfc0597cf, bloco 03ca562dd208e13a, inalterados.
- Portão de identidade de 40 gerações refeito com o executável final (md5 4a6275f2…): todos os arquivos byte a byte iguais ao executável congelado, com os mesmos md5 do portão de 23/11.

**Decisões para você**
1. **Sentido da marcha na GPU float** (achado do piloto). O id 623, o de maior nota de seleção, tem 139 voxels (111 de músculo) e anda em −x na CPU double (dx = −2,90 m na rotação 0, +3,14 m na rotação 2). Na GPU float ele anda em +x, de forma consistente em 27 pistas de cada lado.
   - Como o fitness da pista só conta +x, o mesmo corpo vale 0 na CPU e cerca de 2 m na GPU.
   - A validação do recorde do piloto roda na GPU float e não pega isso. As `notas_cpu` do `audit.csv` são idênticas às da GPU, então o nome da coluna engana nesse modo.
   - A física é a mesma bit a bit: GPU double = CPU double. O sentido de um corpo que anda igualmente bem para os dois lados é decidido pelo arredondamento.
   - Antes da campanha, decidir se validar o recorde em CPU double, como o `--robust-record` faz na planície, e/ou checar o sentido na confirmação. Hoje a confirmação já pegou o caso, mas a seleção na GPU premia o +x do float.
2. **Teto de explosão: 100 ou 120 m/s?** A GPU e o `config.txt` do piloto usam 100; subir para 120 exigiria rebuild e refazer o piloto.
3. **Pendente:** a sensibilidade ao atrito de parede (§5 da auditoria), fora da lista da §7.1, e a régua do item 9, que depende da sua aprovação.

**Correção de bug**
- `genese-gpu-proto --config` ignorava o corpo da rodada (piso `minFill` etc.). Corpos de 10 a 25% da grade saíam vazios e o teste da geração 20 dava falha de segmentação. Agora usa o `BodySpec` do `config.txt`. Esse defeito não afeta evolução nem GPU.

**Caminhos úteis**
- Resultados em `runs/` (não versionados):
  - `runs/trackcal/v2b/e0_resultado.txt`
  - `runs/TR_piloto_s12/`
  - `runs/TR_piloto_s12.confirmacao.txt`
  - `runs/TR_piloto_s12.banco10.csv`
- Código principal: `/home/felipe/faculdade/periodo6/sistemasEvolutivosAplicadosARobotica/core/physics/terrain.hpp` e `/home/felipe/faculdade/periodo6/sistemasEvolutivosAplicadosARobotica/docs/DIARIO.md`, entrada de 24/11.
