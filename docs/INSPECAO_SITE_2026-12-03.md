# Inspeção do site — 03/12/2026 (O Inspetor)

Site local (`web/`, commit 5e62a1c, o mesmo que está publicado) servido por `python3 -m http.server`; navegador `chrome-headless-shell` 1243 com swiftshader, dirigido por **playwright-core** (Node), em 1280×720, 1920×1080 e 390×844 (celular, toque). As capturas estão em `runs/_inspetor/cap/` (não versionado). As duas capturas do Felipe são `runs/_inspetor/6.png` e `7.png`.

Gravidades: **bloqueia** = passa vergonha na apresentação; **feio** = defeito visível, mas a página funciona; **detalhe** = acabamento.

Resumo: 4 bloqueia, 9 feio, 7 detalhe.

---

## 1. Achados priorizados

### I1 — Bloqueia — Duelo e Corrida (planície): a raia "foge" do bicho; ele corre no vazio e a laje mostra a lateral roxa
- **Reproduzir:** `/duelo/?bichos=TR_s12_id6174,SH_f8_s13&auto=1` (Dona Viga × Bolota). Olhar a partir de t ≈ 3 s. Na Corrida, `/corrida/` com os 6 melhores.
- **O que se vê:** a raia da Dona Viga se afasta de lado enquanto ela corre. Em t = 5 s ela já está **no chão escuro entre as raias** (`cap/d1280_d_t5.png`). Em t = 12 s a raia dela está fora da tela e ela anda no vazio (`cap/d1280_e_t12.png`). Na Corrida, em t = 6 s as raias de dois bichos foram deslocadas 9 m (`cap/c_t15.png`: bichos fora das raias e etiquetas encavaladas). A faixa azul-arroxeada das capturas 6 e 7 do Felipe é a **lateral (`sideMat`) da laje deslocada**, que fica à mostra. A raia também deixa de ficar paralela à vizinha no enquadramento.
- **Medido** (posição z da raia e centro de massa local), no Duelo: Dona Viga com yaw = −2,72 rad, `com` local = (−8,95; −4,76) em t = 12 s → raia em z = −5,63, embora no mundo o bicho esteja em z ≈ −0,2. Na Corrida, `LG_lim_s17` (yaw −1,58) teve a raia em z = −13,3, e a raia original fica em −4,4.
- **Causa:** `web/duelo/duelo.js:359` e `web/corrida/corrida.js:406` chamam `followLane(race.lanes, i, r.laneZ + r.view.com.z)`. Só que `view.com` está em coordenadas **locais** do grupo do bicho, e o grupo é **girado** (`r.group.rotation.y = r.yaw`, `duelo.js:297` e `corrida.js:297`) para o bicho correr para +x. O z local é, em boa parte, o **avanço** do bicho, e não a deriva lateral. Isso vem do commit 5e62a1c. No Cérebro (`cerebro.js:279`) não há yaw, então lá a raia acompanha certo.
- **Correção sugerida:**
  1. Mínimo: usar o z do **mundo**: `const w = r.group.localToWorld(r.view.com.clone()); followLane(race.lanes, i, w.z);`. Isso também reaproveita o `worldX` que `updateTags` já calcula.
  2. Mesmo corrigido, as raias vão **se sobrepor**: a deriva real no mundo passa de 0,7 m em 12 s (Dona Viga), e as raias têm 1,5 m de largura com 1,75 m entre centros. Proposta melhor para a **planície**: **não mover lajes**. Desenhar um **chão largo e contínuo** em y = 0 (sem laterais, `bottom = 0`) e marcar as raias como **faixas pintadas** (linhas finas coloridas, ou uma faixa translúcida na cor do bicho) que acompanham a deriva do bicho em world z, com suavização. Assim não existe lateral para aparecer e o bicho nunca "flutua". Na **pista com obstáculos**, a laje precisa existir (degraus e buracos). Ali dá para manter o `followLane` em world z, limitado a ±(spacing − largura)/2, ou aumentar o `LANE_SPACING` para 2,4 m.
  3. A linha de largada é filha da raia, então anda junto com ela. Com o chão contínuo, desenhe a largada uma vez só, atravessando todas as raias.

### I2 — Bloqueia — Duelo e Corrida: na largada e na contagem um (ou os dois) bichos estão invisíveis
- **Reproduzir:** `/duelo/?bichos=TR_s12_id6174,SH_f8_s13&auto=1` e olhar a tela "Os bichos estão se aquecendo…" e a contagem 3-2-1.
- **O que se vê:** em `cap/d_prep1.png` e `cap/d1280_a_prep.png` as raias e as etiquetas aparecem, mas **nenhum bicho**. Lendo o estado no meio da contagem: `raw` = [0, 0, 0, …] e `com` = (0, 0, 0) para os dois, com 601 quadros já recebidos. Em outra execução os dois apareceram (`cap/d1280_b_count.png`). É uma condição de corrida: depende de quem chega primeiro, o que bate com o relato "só aparece UM dos bichos".
- **Causa:** em `onSimEvent('header')` (`duelo.js:224` e `corrida.js:221`) a página chama `r.client.positionsAt(0, r.view.raw)` quando **ainda não chegou nenhum quadro**. `SimClient.positionsAt` devolve `false` sem tocar em `out` (`shared/sim_client.js:81`), e a malha fica com todos os pontos na origem. O `race.dirty = true` do header só vale para o próximo `tick`. Se esse tick rodar antes da mensagem `frames`, as posições continuam zeradas, e nada mais põe `dirty` até a prova começar (`duelo.js:427`). Numa GPU real a 60 fps quase sempre há um quadro entre as duas mensagens.
- **Correção:** em `onSimEvent`, tratar também `ev === 'frames'`: se `r.view` existe e o bicho ainda não tem posição (por exemplo, `r.posed` falso), chamar `positionsAt(race.t, r.view.raw)` + `refresh` e pôr `race.dirty = true`. Outra saída: pôr `race.dirty = true` a cada lote de quadros enquanto `race.state` for `prep` ou `count`. Também vale esconder `r.group` (`visible = false`) até o primeiro `positionsAt` dar `true`.

### I3 — Bloqueia — Duelo: "Revanche" funciona antes da primeira largada e larga sem simular nem girar os bichos
- **Reproduzir:** no Duelo, durante "Os bichos estão se aquecendo…", clicar **Revanche** na barra de baixo.
- **Medido:** antes do clique, `state = prep` e `simTime = [0, 0]`. Logo depois, `state = count` com `simTime = [0, 0]`, e a prova corre com `yaw = [0, 0]`: os bichos **não são girados** para a direita, contrariando o texto da tela. Clicar em Revanche durante a contagem também dispara uma **segunda contagem** em paralelo (`beginCountdown(true)` agenda outro `tick`).
- **Causa:** `rematch()` (`duelo.js:488`) não confere `race.state`. Ela força `state = 'done'` e chama `beginCountdown(true)`, que pula o `decideYaws()`.
- **Correção:** em `rematch`, sair logo se `race.state` não for `done` nem `run`. Desabilitar `#b-rematch` em `prep` e `count`. Na corrida, revanche = repetir com os mesmos yaws (já calculados).

### I4 — Bloqueia — Duelo: a câmera segue só o líder e o outro competidor sai do quadro
- **Reproduzir:** Duelo Dona Viga × Bolota, a partir de t ≈ 5 s.
- **O que se vê:** em 1920×1080, t = 8 s, só a Dona Viga aparece; a Bolota está cortada no canto inferior esquerdo, sem etiqueta (`cap/d1920_t8.png`). No celular, em t = 6 s, a Bolota já sumiu (`cap/dm_trio.png`, painel do meio). No fim (`cap/d1280_g_done.png`), a vencedora fica no **canto superior esquerdo, embaixo do título**, porque o alvo da câmera tem z fixo (`_t.set(leader.worldX + 0.6, 0.4, laneDepth * 0.1)`, `duelo.js:388`) e o bicho derivou em z. Num duelo de 2 a 4 bichos, a plateia quer ver os dois.
- **Correção:** usar o modo "bando" da Corrida (`corrida.js:426–445`): centro entre o min e o max de `worldX`, com distância crescendo com o espalhamento até um teto, e só passar a seguir o líder quando o bando abrir mais que ~15 m. Pôr o z do alvo na média do world z dos bichos (ou do líder), em vez de `laneDepth * 0.1`. Subir um pouco o alvo para o bicho não cair embaixo do HUD.

### I5 — Feio — Duelo e Corrida: metade de cima da tela vazia, horizonte cortado em preto, laje que acaba no meio do nada
- **Visto** nas capturas 6 e 7 do Felipe (2560 px): as raias terminam numa linha dura a ~30% da altura, com preto puro acima e o terço superior vazio. Em 1280 e 1920 isso aparece menos, porque a câmera começa em diagonal (`duelo.js:49`). Mas o OrbitControls está ligado e **não há como voltar a câmera** depois de arrastar sem querer (toque ou trackpad). O enquadramento das capturas 6 e 7 é exatamente o de quem arrastou.
- **Causa:** as lajes da planície vão só de x = −48 a +48 m (`flatTerrain(96)`, `terrain_view.js:20`), e a névoa só fecha em 95 m (`fogFar: 95`, `duelo.js:45`). O fim da laje fica nítido. O chão (`stage.ground`) foi trocado para `#04060c`, quase igual ao fundo, então acima da laje "acaba o mundo".
- **Correção:** (a) laje bem mais longa (`flatTerrain(400)`) e/ou `fogFar` de ~45 a 60 m, para as raias se dissolverem na névoa antes de acabar; (b) limitar a órbita (`minPolarAngle`/`maxPolarAngle` e `minAzimuthAngle`/`maxAzimuthAngle` em torno da vista padrão) ou voltar a câmera à vista padrão 3 s depois do último arraste; (c) um botão discreto "⟲ câmera". Com o chão contínuo de I1, o horizonte também melhora.

### I6 — Feio — Duelo: a linha amarela atravessando a Bolota e as etiquetas encavaladas
- **Visto:** capturas 6 e 7 do Felipe; `cap/d1280_b_count.png`, `cap/dm_trio.png`.
- A "linha amarela" é a **linha de largada** da raia 2 (cor da raia, `terrain_view.js:84–88`). Como a Bolota quase não sai do lugar (~1 m em 20 s), a linha fica sempre embaixo dela e parece um defeito. Por causa de I1, ela ainda "anda" junto com a raia.
- As etiquetas se sobrepõem na largada (no celular, "2 Bolota" cobre a Dona Viga; na Corrida, "5 limiar · s15" encosta em "2 limiar · s6", `cap/c_t15.png`).
- **Correção:** largada mais discreta (branca, com opacidade de ~0,35) e única para todas as raias, ou que some 1 s depois do "VAI!". Etiquetas: desempilhar na vertical quando dois retângulos se cruzarem (ordenar por y da tela e empurrar para cima), ou mostrar a etiqueta só do líder e do bicho sob o cursor quando houver mais de 3 bichos.

### I7 — Feio — Replays e Galeria não têm o menu do site (sem caminho de volta)
- **Reproduzir:** abrir **Replays** ou **Galeria** pelo menu. A página nova não tem a barra Abertura/Corrida/Duelo/… (`cap/vg_desk.png`, `cap/vg_mob.png`).
- **Causa:** `mountNav` só é chamado em `inicio.js`, `corrida.js`, `duelo.js`, `cerebro.js` e `ciencia.js`. `viewer/main.js` e `gallery/gallery.js` não chamam.
- **Correção:** importar `../shared/nav.js` e chamar `mountNav('replays', '../')` e `mountNav('galeria', '../')`. Também descer o HUD dessas duas páginas ~46 px para não ficar embaixo da barra.

### I8 — Feio — Replays no celular: a barra de controles transborda e corta os controles
- `cap/vw_390.png`: em 390 px, a barra mostra só Pausar, o deslizador e "1×" cortado. O seletor de replay, "ao vivo (WASM)" e "pista" ficam fora da tela. O painel de números também cobre a cena.
- **Correção:** `@media (max-width: 760px)` no `viewer/index.html`: barra com `flex-wrap: wrap`, seletor em largura total numa segunda linha e painel de números menor (ou recolhido).

### I9 — Feio — Galeria: rótulos se sobrepõem uns aos outros, aos bichos e aos botões
- `cap/vg_desk.png`: os rótulos "#5 …", "#6 …" e "#3 …" cruzam os corpos vizinhos. "#11 …" e "#12 …" ficam **por cima** da barra de botões. No celular (`cap/vg_mob.png`), "#11 · 8 nós · 65 voxels" é escrito sobre os botões "Balanceada…" e vários rótulos saem cortados pela borda.
- **Causa:** o CSS2DRenderer (`gallery.js:31–34`) é uma camada fixa por cima de tudo. Os rótulos não têm `z-index` abaixo da barra, e a grade 4×3 não cabe na largura.
- **Correção:** pôr a camada de rótulos abaixo da barra (`z-index` da barra maior), encurtar o rótulo para "#5 · 77 vox" e mostrar o resto ao passar o mouse, e, no celular, usar uma grade 2×6 com câmera mais alta ou reduzir para 6 corpos.

### I10 — Feio — Ciência no celular: o texto dos gráficos fica ilegível (~5 px)
- `cap/cien_m_chart.png` e `cap/cien_m0.png`: os gráficos SVG têm `viewBox` de 720 de largura (`ciencia/charts.js:14`) e escalam para ~300 px. Os rótulos de 12 px viram ~5 px. O ponto roxo de "puro" também encosta no texto "mediana 2,30".
- **Correção:** em telas estreitas, gerar o SVG com `W = 420` (o layout já é paramétrico em W) ou envolver o gráfico num contêiner com `overflow-x: auto` e `min-width: 560px`. Afastar o texto "mediana …" da última coluna (margem direita).

### I11 — Feio — Cérebro no celular: o chip "distância …" fica escondido atrás do painel
- `cap/cbm_t8.png`: o chip `#dist` (anexado ao `.hud` em `cerebro.js:318–320`) fica em y ≈ 92 px, exatamente onde começa o `#painel` (`cerebro.css:41`, `top: 92px`). Só aparece "distância 5,6…" cortado.
- **Correção:** no celular, `#painel { top: 120px }` ou mover o chip para dentro do painel.

### I12 — Feio — Duelo no celular: o placar cobre o terço de cima e a cena fica espremida
- `cap/dm_trio.png`: com 3 bichos, o placar ocupa de y = 92 a 250 e a barra de baixo tem 2 linhas. A ação fica num retângulo estreito, e as etiquetas dos bichos caem por cima do placar.
- **Correção:** no celular, placar compacto (só posição, nome curto e distância, linhas de 26 px, sem barras), ou recolhido numa faixa horizontal de 1 linha. Barra de botões numa linha só (ícones ← ❚❚ ↻).

### I13 — Feio — Barra de navegação transparente: o conteúdo rolado aparece por trás do menu
- `cap/duelo_pick_sel_390.png` ("pista, ao vivo." aparecendo atrás do menu) e `cap/cien_m_chart.png` (gráfico atrás do menu).
- **Causa:** `.nav` tem fundo em degradê que chega a transparente (`shared/estilo.css:28`).
- **Correção:** fundo sólido `rgba(5,7,13,0.92)` com `backdrop-filter: blur(8px)` nas páginas que rolam (Ciência, Abertura, escolha do Duelo), ou só a partir de `scrollY > 0`. No celular, "Galeria" fica cortada sem dica de rolagem: dá para pôr um degradê de borda à direita.

### I14 — Detalhe — Corrida: a régua de posição quebra "40 m" em duas linhas
- `cap/c_t0.png` e `cap/c_done.png`: o rótulo do fim da escala aparece como "40" e, embaixo, "m".
- **Correção:** `white-space: nowrap` em `#strip .tick` (`corrida/corrida.css:33`).

### I15 — Detalhe — Duelo e Corrida: o botão "❚❚ Pausar" continua assim depois do fim da prova
- `cap/d1280_g_done.png`, `cap/c_done.png`. Com a prova terminada, deveria virar "▶︎ Tocar" ou ficar desabilitado. No Duelo, clicar nele no fim dispara uma revanche (`duelo.js` `b-play`), o que surpreende.
- **Correção:** em `finishRace`, `$('b-play').textContent = '▶︎ Rever'` (ou desabilitar).

### I16 — Detalhe — Corrida: nomes técnicos ("limiar · s17", "atual · s8", "puro · s6") no placar e nas etiquetas
- Para o público, são códigos internos. O Duelo já tem nomes próprios (cartas.json: "Seu Degrau" = LG_lim_s17 etc.).
- **Sugestão:** usar o `nome` de `cartas.json` quando houver ("Seu Degrau") e deixar o código só no resultado.

### I17 — Detalhe — Replays: números com ponto decimal e rótulos em inglês
- `cap/vg_desk.png`: "1.40 m em 10 s", "0.22 m/s", "mundo track", "fitness final". O resto do site usa vírgula (`fmt`) e português.
- **Causa:** `toFixed` direto em `viewer/main.js:419, 485, 487, 624–626`.
- **Correção:** `.replace('.', ',')` (como o `fmt` das outras páginas), "mundo: pista", "nota final". O replay aberto por padrão é "Geração 0" (um bloco de 1,40 m), o que é fraco como primeira impressão. Melhor abrir o recordista.

### I18 — Detalhe — Ciência: 404 vermelho no console
- Toda visita faz `GET data/ciencia_terreno.json` → 404 (`ciencia/ciencia.js:70`, busca opcional). Não quebra nada, mas aparece como erro se alguém abrir o DevTools na apresentação.
- **Correção:** apagar a busca (a seção do terreno já está em `ciencia.json`?) ou listar os arquivos opcionais num índice.

### I19 — Detalhe — Abertura: subtítulos dos cartões da trilha quebram de forma desigual
- `cap/ab_1280.png`: "g 188 · 368 / vox" quebra em duas linhas, enquanto "g 72 · 302 vox" cabe numa só.
- **Correção:** `white-space: nowrap` com `font-size` 1 px menor, ou "g 188 · 368 v".

### I20 — Detalhe — Duelo: "ESCOLHA SEU COMPETIDOR" (o kicker do HUD) aparece fantasma atrás da tela de escolha
- `cap/duelo_pick_sel_1280.png`, em y ≈ 58 px: o `.hud .kicker` fica visível por baixo do fundo semitransparente de `#escolha`, ao lado do título grande.
- **Correção:** esconder `.hud` enquanto `#escolha` estiver aberto (`body:not(.em-prova) .hud { display: none }`).

---

## 2. Melhorias de design que valem o esforço
1. **Chão contínuo com raias pintadas na planície** (ver I1.2). Resolve de uma vez a lateral roxa, as raias não paralelas, o bicho no vazio e boa parte do horizonte (I5).
2. **Câmera de duelo que enquadra todos** (I4). Com 2 bichos, uma vista lateral um pouco mais alta e fixa em z, que só translada em x, é mais legível do que perseguir o líder.
3. **Câmera presa a um cone de órbita**, com retorno automático à vista padrão (I5). Na apresentação alguém vai arrastar sem querer.
4. **Esconder o bicho até a primeira pose válida** e um "fade-in" de 0,3 s na largada (complementa I2).

## 3. Conferido e OK
- Console sem erros de JavaScript em todas as páginas (só o 404 opcional da Ciência, I18). Nenhum recurso 404 fora esse.
- Sem rolagem horizontal da página em 390 px (Abertura, Ciência, Duelo, Cérebro, Replays, Galeria: `scrollWidth = 390`).
- Duelo, tela de escolha: 22 cartas com retrato gerado no navegador; seleção com número e cor; "Largar!" só habilita com 2 ou mais; cartas legíveis em 390 px.
- Duelo, resultado: texto ("venceu por 14,31 m"), tabela e "Revanche" corretos; Dona Viga 15,36 m × Bolota 1,05 m, igual ao placar.
- Corrida: os 6 resultados do navegador iguais aos gravados (36,170 / 34,924 / 34,028 / 32,846 / 31,922 / 31,527 ✓).
- Abertura: recordista 36,17 m, trilha de 11 cartões, "Quanto custou" com a contagem animada (132 rodadas, 59.493 gerações, 2.158.275 simulações…) ao rolar até lá.
- Cérebro: desligar o cérebro muda o botão para "Ligar o cérebro" (vermelho), a atividade vai a 0,00 e o gráfico de velocidade troca de cor; a raia acompanha o bicho direito (sem yaw nesta página).
- Ciência, desktop: cartões de números, índice lateral e gráficos animados ao rolar.

## 4. Ferramentas (para a reinspeção)
- **Funcionou:** `playwright-core@1.57.0` instalado em `runs/_inspetor/node_modules` (sem baixar navegador), com o `chrome-headless-shell` de `~/.cache/ms-playwright/chromium_headless_shell-1243/chrome-headless-shell-linux64/` e os flags do swiftshader. Script: `runs/_inspetor/shot.mjs '<json>'` (passos `wait`, `click`, `eval`, `waitFor`, `shot`, com console e 404 registrados). Sequência do duelo: `runs/_inspetor/duelo_seq.sh <sufixo> <w> <h> <bichos>`.
- **Cuidados:** o swiftshader roda a ~2 quadros/s. O `page.screenshot` nunca termina com o laço de animação ligado, então o `shot.mjs` **congela o `requestAnimationFrame`** antes de capturar e o religa depois. Para ver um instante t da prova sem esperar: `race.playing = false; race.t = T; race.dirty = true` (via `window.__duelo.race` / `window.__corrida.race`) e esperar ~9 s para a câmera assentar. Cérebro: `window.__cerebro.advance(0.5)` em laço. Os `setTimeout` da contagem às vezes atrasam muito no headless (não é bug do site). `page.click` em botões da barra pode estourar o tempo: use `eval` com `document.getElementById(id).click()`.
- Observação: a árvore de trabalho tem `web/viewer/data/index.json` modificado (não é desta inspeção).

---

## 5. Correções (Coder), 03/12/2026

Commits: `29d6c1e` (menu), `1160035` (Duelo e Corrida), `6bbcbc9` (Replays e Galeria), `61a697d` (Ciência, Cérebro, Abertura). Verificado com capturas em 1280×720 e 390×844 (swiftshader, mesmas ferramentas da seção 4, em `runs/_inspetor/cap2/`) e console sem erro em todas as páginas. Nada de `core/`, WASM, física ou números dos relatórios foi tocado (`analysis/verificar_ciencia.py`: 267 conferências, 0 erros).

| Item | Status | O que foi feito |
|---|---|---|
| I1 | corrigido | Planície: o chão do palco passa a ser a grade contínua de 240 m (sem laje, sem lateral) e as raias são faixas pintadas (miolo translúcido e fio nas bordas) que seguem o **z do mundo** do bicho (`comWorld`, via `localToWorld`; o z local do grupo girado em yaw era a causa). Pista com obstáculos: UMA laje larga (±40 m) com o relevo H(x), como a física (infinita em z; um buraco é uma vala de lado a lado), e faixas pintadas coladas ao relevo. Nada de chão anda atrás do bicho. Código: `buildWideTrack` em `shared/terrain_view.js`; `followLane` ganhou o suavizador `k` e continua servindo ao Cérebro (sem yaw, não mudou). Medido (Duelo, Dona Viga, t = 12 s): a faixa está em z = −0,26, que é o z do mundo do bicho (a inspeção media a raia em −5,63 para um bicho em ≈ −0,2). |
| I2 | corrigido | O grupo do bicho fica invisível até a primeira pose válida (`posed`); o evento `frames` marca `dirty`; `applyTime`/`poseAt` ignoram `positionsAt` que devolve `false`. Medido: já no preparo `raw` tem posição real. |
| I3 | corrigido | `rematch()` (Duelo) e `replay()` (Corrida) só valem em `run`/`done`; Revanche, Pausar e Rever ficam desabilitados em `prep`/`count`. Medido: clique em Revanche no preparo deixa `state = prep`, botão `disabled = true`. |
| I4 | corrigido | Câmera "bando" no Duelo: centro entre o primeiro e o último, distância pela largura da tela (`dFit`), alvo z na média do z do mundo, alvo um pouco mais alto (0,75 m). Só fecha no líder quando o bando não cabe (acima de ~34 a 46 m de distância; no celular em pé, com ~10 m de abertura). No celular em pé o segundo colocado sai do quadro quando a abertura passa de ~10 m: é limite da tela estreita, o placar mostra todos. |
| I5 | corrigido | Chão contínuo e névoa fechando em 80 m (antes 95); órbita limitada (`guardOrbit` em `shared/kit.js`: polar 0,12π a 0,46π, azimute ±1,2 rad) e retorno suave à vista padrão 3,5 s depois de largar o mouse. Sem botão "⟲ câmera" (o retorno automático cobre o caso do arrasto sem querer). |
| I6 | corrigido | Largada única, branca e discreta (opacidade 0,3), atravessando todas as raias; etiquetas desempilhadas (`shared/etiquetas.js`). |
| I7 | corrigido | `mountNav` em Replays e Galeria; HUD descido para 58 px. O CSS da barra foi para `shared/nav.css` (o visualizador e a galeria têm CSS próprio). |
| I8 | corrigido | Replays no celular: barra em duas linhas (seletor de replay na largura inteira), cartão de números compacto, subtítulo escondido (não cabia ao lado do cartão). |
| I9 | corrigido | Rótulos da galeria curtos ("#5 · 77 vox"; detalhes na dica), camada de rótulos abaixo da barra de botões, câmera que enquadra a grade, 3 colunas no celular. Os rótulos ainda tocam os corpos vizinhos em alguns casos (a grade 4×3 é densa), mas não cobrem mais os botões. |
| I10 | corrigido | Gráficos em caixa rolável com largura mínima de 640 px no celular (texto de ~10 px em vez de ~5 px) e dica "deslize o gráfico para os lados". A página não rola na horizontal (`scrollWidth = 390`). Pontos empilhados descem primeiro, longe do rótulo da mediana. Não foi refeito o layout dos SVG (ficou o `viewBox` de 720). |
| I11 | corrigido | Painel do Cérebro no celular em `top: 122px`; o chip de distância fica livre. |
| I12 | corrigido | Placar compacto no celular (linhas de 28 px, sem barras, também na Corrida); barra de baixo do Duelo numa linha só (ícones). |
| I13 | corrigido | Fundo sólido (92%) com desfoque; no celular, degradê de borda direita como dica de rolagem. |
| I14 | corrigido | `white-space: nowrap` nos rótulos da régua. |
| I15 | corrigido | Depois do fim, o botão vira "↻ Rever" (Duelo) ou "▶︎ Tocar" (Corrida, que já tem o botão Rever) e reinicia a prova; antes o primeiro clique só alternava o rótulo (Corrida) ou disparava revanche sem aviso (Duelo). |
| I16 | corrigido em parte | A Corrida usa o nome da carta do Duelo (`cartas.json`) quando existe ("Seu Degrau"). Os campeões que não têm carta (a maioria dos 41) continuam com o código do experimento ("limiar · s6"); o código aparece no seletor ao lado do nome. |
| I17 | corrigido | Vírgula decimal em todo o visualizador (inclusive no subtítulo que vem pronto do arquivo do replay), "nota final", "mundo: Pista"; abre por padrão o último replay da primeira linhagem do índice (o recordista), não a geração 0. [NÃO TESTADO no site publicado: lá os replays grandes não existem; o índice é filtrado pelo `publicar_site.sh`.] |
| I18 | corrigido | Removida a busca opcional de `ciencia_terreno.json` (a campanha do terreno terminou e está em `ciencia.json`; o arquivo nunca existiria). |
| I19 | corrigido | Subtítulo dos cartões da trilha sempre em duas linhas ("g 188" / "368 vox"). |
| I20 | corrigido | `.hud` escondido enquanto a tela de escolha está aberta. |

**Observações para a reinspeção.**
- Na planície as faixas pintadas de bichos vizinhos podem se cruzar quando um deriva mais de ~0,9 m (a deriva real passa disso em 12 s): são "tinta" translúcida, nada físico acontece, e cada faixa fica sempre sob o seu bicho.
- Na pista com obstáculos, como o chão é uma laje só, um buraco é uma vala de lado a lado (fiel à física); antes cada raia tinha o seu buraco.
- Capturas de t = 20 s com `race.t = T` e a câmera ainda assentando mostram o enquadramento atrasado (o swiftshader roda a ~2 quadros/s); use `window.__duelo.seek(T, 1)` três a quatro vezes para convergir a câmera.
- Não testado: GPU real, celular real (só emulação), navegador diferente do Chromium headless.

---

## 6. Reinspeção (O Inspetor), 03/12/2026, commit 61a697d

Site local (`web/` do commit 61a697d, `python3 -m http.server` na porta 8790), mesmas ferramentas da seção 4, em 1280×720 e 390×844 (toque). Capturas em `runs/_inspetor/cap3/` (não versionado). Para os instantes tardios do Duelo foi usado `window.__duelo.seek(T, 1)` 8 vezes, o que faz a câmera convergir; na Corrida, `race.t = T` e 12 s de espera. As posições citadas (`wx`, `wz` = centro de massa no mundo; `faixa` = z da faixa pintada) foram lidas do estado da página no mesmo instante da captura (`cap3/*.log`). Provas usadas: Duelo planície Dona Viga × Bolota (o par da demonstração); Duelo pista 5 Degrau Sabido × Degrau Teimoso × Dona Viga; Corrida planície e pista 5 com os 6 bichos padrão; Corrida planície no celular.

Resumo: dos 20 itens, **16 corrigidos** e **4 corrigidos em parte** (I4, I9, I16, I17). A mudança da câmera para o z médio causou **1 regressão** (a câmera da Corrida na pista, N2). Há **12 achados novos**: 3 bloqueiam, 4 feios e 5 detalhes. O console ficou limpo em todas as páginas e execuções (nenhum erro, aviso ou 404).

### 6.1 Status de I1 a I20

| Item | Status | Evidência |
|---|---|---|
| I1 raia foge do bicho | **corrigido** | A faixa pintada acompanha o z do mundo em todos os instantes medidos (Duelo, t = 12 s: Dona Viga em wz −0,23, faixa em −0,24; t = 20 s: −5,65 e −5,64). Não há mais laje que anda, lateral roxa nem bicho no vazio (`cap3/dp1280_e_t12.png`, `dp1280_f_t20.png`). Efeito colateral: as faixas se cruzam (N7). |
| I2 bicho invisível na largada | **corrigido** | Em todas as contagens e em t = 0 (Duelo 2 e 3 bichos, Corrida 6, desktop e celular), todos os bichos aparecem e `posed = true` (`dp1280_b_count.png`, `dt1280_b_count.png`, `cp1280_c_t0.png`, `dpm_c_t0.png`). Na tela "se aquecendo…" do Duelo os bichos ficam atrás do painel: é esperado. |
| I3 Revanche antes da largada | **corrigido** | Clique em Revanche no preparo: `state` continua `prep`, botão `disabled`. Revanche e Pausar só são liberados em `run`. Depois do fim, "Rever" volta para a contagem (`count`, t = 0). |
| I4 câmera do Duelo | **corrigido em parte** | Com os dois perto em z, a câmera enquadra os dois (t = 6 s e 12 s, `dp1280_d_t6.png`, `dp1280_e_t12.png`). Quando um bicho deriva de lado, ela erra o quadro, inclusive no **fim do duelo da demonstração** (ver N1). |
| I5 horizonte e órbita | **corrigido** | O chão contínuo se dissolve na névoa e não há mais "fim do mundo" em nenhuma captura. A órbita limitada e o retorno à vista padrão foram conferidos no código (`kit.js` `guardOrbit`), sem teste de arraste. |
| I6 largada e etiquetas | **corrigido** | Uma largada só, branca e fina; etiquetas desempilhadas na largada (`cp1280_c_t0.png`: 6 etiquetas sem sobreposição). Etiquetas por cima do placar e cortadas na borda: N6. |
| I7 menu em Replays e Galeria | **corrigido** | `vw_1280.png`, `gal_1280.png`. |
| I8 Replays no celular | **corrigido** | Os controles cabem em duas linhas e o cartão de números está compacto (`vw_390.png`). |
| I9 rótulos da Galeria | **corrigido em parte** | Os rótulos estão curtos e não cobrem mais os botões. Em 1280×720, porém, o **corpo nº 12 e o rótulo dele ficam escondidos atrás da barra de botões** (N4). |
| I10 gráficos da Ciência no celular | **corrigido** (com ressalva) | O texto ficou legível e a página não rola na horizontal (`scrollWidth = 390`). Ressalva em N12. |
| I11 chip do Cérebro | **corrigido** | O chip termina em y = 104 e o painel começa em 122 (`cb_m_t8.png`). |
| I12 placar do Duelo no celular | **corrigido** | Placar compacto e barra de ícones numa linha (`dpm_d_t6.png`). Na Corrida do celular sobra outro problema: N5. |
| I13 menu transparente | **corrigido** | O fundo do menu é sólido. O item ativo, porém, fica fora da tela no celular: N11. |
| I14 régua "40 / m" | **corrigido** | `cp1280_c_t0.png`. |
| I15 botão Pausar no fim | **corrigido** | No fim aparece "↻ Rever". Ficou redundante com a Revanche: N8. |
| I16 nomes técnicos na Corrida | **corrigido em parte** (aceito) | Aparecem "Seu Degrau", "Fatia de Menta" e "Tenda Vermelha"; os demais continuam com o código ("limiar · s6"). |
| I17 Replays em inglês e com ponto | **corrigido em parte** | A vírgula, "nota final" e "Pista" estão certos. Mas o replay aberto por padrão ainda é fraco localmente e, no site publicado, a página fica vazia: N3. |
| I18 404 na Ciência | **corrigido** | Console limpo. |
| I19 cartões da trilha | **corrigido** | `ab_1280.png`: todos os cartões com duas linhas iguais. |
| I20 kicker fantasma | **corrigido** | `fn_pick_back.png`. Durante a prova, o kicker continua dizendo "ESCOLHA SEU COMPETIDOR": N9. |

### 6.2 Achados novos

#### N1 — Bloqueia — Duelo: a câmera só mede a abertura em x; com deriva lateral, o vencedor vai para baixo do placar e o outro sai do quadro
- **Reproduzir:** `/duelo/?bichos=TR_s12_id6174,SH_f8_s13&auto=1` (o par da demonstração) e esperar o fim. Na pista: `/duelo/?bichos=CFB_cerebro_E210_id6671,CFB_cego_E210_id7029,TR_s12_id6174&pista=5&auto=1`.
- **O que se vê:**
  - Planície, de t ≈ 15 s até o fim e **atrás do painel de resultado**: Dona Viga (wx 14,6; wz −5,65) fica no canto superior direito, **embaixo do placar**, e a etiqueta dela é desenhada **por cima da linha "Bolota" do placar**. A Bolota (wx 1,06; wz 0,95) aparece cortada no canto inferior esquerdo (`cap3/dp1280_f_t20.png`, `dp1280_g_done.png`).
  - No celular, no fim, a Bolota não aparece e a Dona Viga fica na borda esquerda com a etiqueta cortada (`dpm_f_t20.png`, `dpm_g_done.png`).
  - Pista, t = 20 s: a Dona Viga derivou até wz = +9,17 e **não aparece**. Os dois Degraus ficam no alto à esquerda, sob o título e o subtítulo do HUD, e o centro da tela fica vazio (`dt1280_f_t20.png`, `dt1280_g_done.png`).
- **Causa:** `web/duelo/duelo.js:415` calcula `dFit` só com `span` em x; `:422` mira o alvo na **média** dos z. A câmera olha em diagonal (`(-2.5, 7, 8)`), então a diferença em z vira altura (e um pouco de largura) na tela, e nada disso entra na distância. No modo líder (`w > 0`, comum no celular), o alvo continua no z médio, e não no do líder. A área livre do quadro também não desconta o placar (alto à direita, ~180 px) nem a barra (embaixo, ~70 px).
- **Correção sugerida:** enquadrar a **caixa dos bichos no espaço da câmera**, e não só a abertura em x:
  ```js
  // base da vista padrão (fixa): direita e "cima" da tela
  const fwd = HOME_DIR.clone().negate().normalize();            // HOME_DIR = (-2.5, 7, 8)
  const right = new THREE.Vector3().crossVectors(fwd, UP).normalize();
  const up = new THREE.Vector3().crossVectors(right, fwd);
  // para cada bicho vivo (não desclassificado): p = (worldX, 0.5, worldZ)
  //   a = p·right, b = p·up  -> aMin/aMax, bMin/bMax; centro = média dos p extremos
  const tanV = Math.tan(fov/2), tanH = tanV * aspect;
  const SAFE_W = 0.80, SAFE_H = narrow ? 0.45 : 0.60;          // fração útil da tela (placar no alto, barra embaixo)
  const dFit = Math.max((aMax - aMin + 2.5) / (2 * tanH * SAFE_W), (bMax - bMin + 1.5) / (2 * tanV * SAFE_H));
  ```
  Ponha o alvo no centro da caixa, um pouco abaixo do centro da tela (o espaço de cima é do HUD). No modo líder, use `leader.worldZ` no alvo. Se `dFit` passar do teto, priorize o líder **e** o segundo (o placar mostra o resto).

#### N2 — Bloqueia (regressão) — Corrida na pista: a câmera mira o z médio e mostra um campo vazio
- **Reproduzir:** `/corrida/?pista=5` (os 6 bichos padrão, pista Obstáculos nº 5), ou trocar a pista para "Obstáculos" na barra.
- **O que se vê:** em t = 12 s e t = 20 s a tela mostra só a grade vazia e um bicho **desclassificado** (Fatia de Menta). O líder (limiar · s15, wx −10,3; wz 2,45) **não aparece** (`cap3/ct1280_e_t12.png`, `ct1280_f_t20.png`).
- **Causa:** `web/corrida/corrida.js:462–464` usa a média do z do mundo de todos. Seu Degrau e limiar · s6 (campeões da planície, sem yaw na pista) andam de lado até z = −34 e −27 m, e a média (≈ −6 m) cai entre os dois grupos. Antes, o z do alvo era fixo nas raias, e a maioria ficava no quadro. Os desclassificados também contam no enquadramento.
- **Correção:** ao enquadrar, (a) ignorar os desclassificados; (b) **limitar o z de cada bicho à faixa das raias** (`clamp(z, zs[0] − 2.5, zs[n−1] + 2.5)`), para que um bicho que sai andando de lado não puxe a câmera (a nota na pista é |dx|; andar em z não conta); (c) no modo líder, usar o z do líder (também limitado). O mesmo enquadramento em caixa de N1 resolve o resto. Para o bicho que saiu do quadro, a etiqueta pode ficar presa à borda com uma seta.

#### N3 — Bloqueia — Replays no site publicado: a página não tem nenhum replay
- **Reproduzir:** https://genese-8eb.pages.dev/viewer/ (ou o botão "Replays" da Abertura).
- **O que se vê:** tela preta, "carregando…", seletor vazio e "replay indisponível: os replays de rodadas não são publicados…" (`cap3/pub_viewer_1280.png`). O `index.json` publicado é `[]`: `publicar_site.sh` filtra a lista para os arquivos versionados, e nenhum replay é versionado (`git ls-files web/viewer/data` só tem o `index.json`). A versão nova (com o menu) vai continuar vazia.
- **Localmente**, o padrão novo abre "o último da primeira linhagem do índice", que hoje é `C2_s12_g299` (0,10 m em 10 s; `vw_1280.png`). O recordista não abre por padrão, porque a ordem do índice é a do disco.
- **Correção (escolher uma):**
  - (a) Versionar um conjunto pequeno: `lagarta_plains.json` e `quadrupede_plains.json` (~0,7 a 0,9 MB cada) e 4 ou 5 gerações da linhagem do recordista (`LG_lim_s17_g000`, `g200`, `g500`, `g1000`, `g1499`, ~2 a 3 MB cada, ~13 MB no total). Depois, abrir por padrão um nome fixo (`const PADRAO = 'LG_lim_s17_g1499.json'` se estiver na lista).
  - (b) Tirar "Replays" do menu e o botão da Abertura no site publicado.
  
  Do jeito que está, é um item do menu que leva a uma página quebrada.

#### N4 — Feio — Galeria (1280×720): a última linha fica atrás da barra de botões
- **O que se vê:** o corpo nº 12 e o rótulo "#12 · 92 vox" (y = 629 px) ficam sob a barra (y de 600 a 697). O nº 8 também é cortado por ela (`cap3/gal_1280.png`). No celular, os rótulos "#10" e "#3" saem cortados nas bordas (`gal_390.png`).
- **Causa:** `web/gallery/gallery.js` `frameGrid()` ajusta só a largura (`COLS·SPACING`) e desloca o alvo em z por um valor fixo (0,9 / 1,8). A altura da barra (2 linhas de botões, ~100 px) não entra na conta.
- **Correção:** depois de posicionar a câmera, projetar os 4 cantos da grade e afastar a câmera (×1,05 por passo, até 10 passos) enquanto algum canto cair abaixo de `tabs.getBoundingClientRect().top − 20` ou fora de [16, W − 16] px. Outra saída: subir o alvo pela altura da barra.

#### N5 — Feio — Corrida no celular: a régua de posição fica atrás da barra de controles
- **O que se vê:** a barra de controles (3 linhas) vai de y = 652 a 826, e a régua fica em y ≈ 630 a 676. O eixo, os pontos dos bichos e os números da régua ficam escondidos; sobram "LARGADA" e "META" (`cap3/cpm_c_t0.png`, `cpm_f_t20.png`).
- **Causa:** `web/corrida/corrida.css:104` (`#strip { bottom: 168px }`, no `@media (max-width: 760px)`). A barra tem ~174 px + 18 px de margem.
- **Correção:** `#strip { bottom: 200px }` no celular ou, melhor, calcular por JS: `strip.style.bottom = (bar.offsetHeight + 26) + 'px'` no `resize` e ao montar a barra.

#### N6 — Feio — Duelo e Corrida: etiquetas por cima do placar e do título, e cortadas na borda da tela
- **O que se vê:**
  - "1 Dona Viga · 15,4 m" escrita sobre a linha da Bolota no placar (`cap3/dp1280_g_done.png`).
  - No celular, "1 Seu Degrau · 36,0 m" sobre o placar da Corrida (`cpm_f_t20.png`).
  - Etiquetas cortadas na borda esquerda ("limiar · s15", "a Vermelha", `cpm_f_t20.png`; ". Dona Viga", `dpm_g_done.png`).
  - Na largada da Corrida, as etiquetas 1 e 2 ficam sobre o subtítulo do HUD (`cp1280_c_t0.png`).
- **Causa:** a camada `#tags` tem `z-index: 5` (`web/corrida/corrida.css:48`; o Duelo usa a mesma classe) e fica acima do `#board` e do `.hud`. `empilharEtiquetas` (`web/shared/etiquetas.js`) não limita x às bordas.
- **Correção:** em `empilharEtiquetas`, limitar `x` a `[w/2 + 6, W − w/2 − 6]` e `y` a `≥ 56 + H` (abaixo do menu). Também esconder (ou deixar com opacidade 0,25) a etiqueta cuja caixa cruzar o retângulo do `#board` ou do `.hud`. Os retângulos podem ser passados uma vez por `resize`.

#### N7 — Feio — Planície: as faixas pintadas se cruzam e as cores se misturam
- **O que se vê:**
  - Corrida, t = 12 s: a faixa amarela (limiar · s6, wz 0,86) está exatamente sobre a lilás (atual · s8, 0,88) e vira uma faixa **cinza-esbranquiçada** que não é de ninguém (`cap3/cp1280_e_t12.png`).
  - No fim, a faixa do líder (Seu Degrau, wz −1,69) está sobre a vermelha (Fatia de Menta, −1,82) e a raia de cima fica **cinza** (`cp1280_f_t20.png`). A amarela atravessa 4 raias até z = 6,1.
  - Duelo, t = 12 s: a verde invade metade da amarela (`dp1280_e_t12.png`).
  
  Não é grave (o bicho nunca sai da própria faixa), mas a cor da raia, que é o que liga o bicho à etiqueta e ao placar, deixa de identificar o dono.
- **Causa:** `buildWideTrack` (`web/shared/terrain_view.js`): faixa de 1,3 m (`LANE_WIDTH − 0.2`) para 1,75 m de espaçamento, ou seja, 0,45 m de folga. `followLane` move a faixa sem limite.
- **Correção sugerida:** faixa mais estreita (0,7 a 0,8 m, que ainda passa sob o bicho), com os fios de borda, e **um disco/anel na cor do bicho no chão, sob o centro de massa** (`RingGeometry` de 0,45 a 0,55 m, opacidade 0,5, `depthWrite: false`). O anel identifica o bicho sempre; a faixa pode até ficar parada nas raias (opcionalmente limitada a ±0,4 m de deriva), sem se cruzar. Com o anel, a faixa deixa de precisar seguir o bicho.

#### N8 — Detalhe — Duelo e Corrida: dois botões com a mesma ação no fim
- **Duelo**, depois do fim: "↻ Rever" e "↻ Revanche", lado a lado e com o mesmo ícone, fazem a mesma coisa (`rematch()`). No celular aparecem como dois "↻" iguais (`cap3/dpm_g_done.png`).
- **Corrida:** "▶︎ Tocar" e "↻ Rever" também repetem a prova (`cp1280_g_done.png`).
- **Correção:** no fim, esconder ou desabilitar `#b-play` (`syncBar`: `$('b-play').hidden = race.state === 'done'`). A Revanche (Duelo) ou o Rever (Corrida) já cobrem a ação.

#### N9 — Detalhe — Duelo: durante a prova o kicker do HUD diz "ESCOLHA SEU COMPETIDOR"
- Com a prova correndo não há o que escolher (`dp1280_*.png`). Na Corrida o kicker é "CORRIDA DE FANTASMAS"; no Cérebro, "CÉREBRO".
- **Correção:** em `web/duelo/index.html:40`, `DUELO` (ou `DUELO · AO VIVO`).

#### N10 — Detalhe — Duelo e Corrida: o número da etiqueta é o da raia, não a posição
- Na pista, a etiqueta "1 Degrau Sabido" aparece enquanto o placar mostra o Degrau Sabido em 2º (`dt1280_f_t20.png`). Quem lê "1" entende "primeiro lugar".
- **Correção:** trocar o número por uma bolinha na cor da raia (`<i style="background:var(--c)">`), ou mostrar a posição atual.

#### N11 — Detalhe — Menu no celular: o item ativo pode ficar fora da tela
- Na Galeria, o item ativo "Galeria" aparece cortado na borda direita ("Ga", `cap3/gal_390.png`); na Ciência e nos Replays ele fica no limite.
- **Correção:** no fim de `mountNav` (`web/shared/nav.js`), `nav.querySelector('.item.on')?.scrollIntoView({ inline: 'center', block: 'nearest' })` ou `nav.scrollLeft = on.offsetLeft − 60`.

#### N12 — Detalhe — Ciência no celular: os gráficos abrem rolados para a esquerda e o dado principal fica fora da vista
- Em "Melhor bicho da semente", a linha "semente 17 (o recordista)" e os valores de 25 a 27 ficam fora da caixa à direita. Em "Replicação com 6 sementes novas", os pontos do "limiar" ficam colados na borda (`cap3/ci_m1.png`, `ci_m2.png`). A dica "deslize →" existe, mas o leitor vê primeiro a coluna de rótulos.
- **Correção:** ao montar, rolar cada caixa até o meio da área de dados (`box.scrollLeft = (box.scrollWidth − box.clientWidth) / 2`), ou deixar a coluna de rótulos fixa (`position: sticky; left: 0`, com fundo).

### 6.3 Conferido e OK nesta reinspeção
- Console limpo (nenhum erro, aviso ou 404) em Abertura, Corrida (planície e pista), Duelo (planície e pista, desktop e celular), Cérebro, Ciência, Replays e Galeria.
- Corrida, planície: as 6 notas do navegador iguais às gravadas (36,170 / 34,924 / 34,028 / 32,846 / 31,922 / 31,527 ✓, `cap3/cp1280_g_done.png`).
- Duelo: resultado "Dona Viga venceu por 14,31 m" (15,36 × 1,05). Revanche bloqueada em `prep` e `count`. "Rever" reinicia em `count`. "← Escolher outros" volta à escolha sem deixar objetos na cena (filhos da cena: 5 → 8 na prova → 5). Redimensionar no meio (1280×720 → 900×900) ajusta o canvas e o enquadramento (`fn_resize_900.png`).
- Pista com laje larga: as valas "de lado a lado" leem bem como canais escuros com paredes azuladas. A laje (±40 m) não mostra borda em nenhuma captura. As faixas seguem o relevo e somem nos buracos. Não ficou estranho (`dt1280_d_t6.png`, `ct1280_c_t0.png`).
- Planície com grade contínua: o horizonte se dissolve na névoa. A largada é uma linha branca fina, única, e não incomoda.
- Sem rolagem horizontal em 390 px (Abertura, Duelo/escolha, Ciência: `scrollWidth = 390`).
- Abertura (1280 e 390), escolha do Duelo (1280 e 390), Cérebro no celular, Replays (1280 e 390, localmente) e Galeria no celular: layout correto, exceto o que está listado acima.
- Não testado: arrastar a câmera (só o código de `guardOrbit` foi lido), GPU e celular reais, outro navegador.

---

## 7. Correções (Coder 2), 03 a 04/12/2026

Commits: `b104a70` (Duelo e Corrida: N1, N2, N5 a N10), `6c814a5` (Replays curados: N3), `03211fd` (Galeria, menu, Ciência: N4, N11, N12). Verificado com capturas em 1280×720 e 390×844 (swiftshader; `runs/_inspetor/cap4/`, não versionado), console limpo em todas. Nada de `core/`, física, WASM nem números dos relatórios foi tocado (`analysis/verificar_ciencia.py`: 267 conferências, 0 erros).

| Item | Status | O que foi feito |
|---|---|---|
| N1 câmera do Duelo | **corrigido** (com a ressalva abaixo) | Novo `web/shared/enquadro.js`: enquadra a caixa dos bichos no espaço da câmera, com a projeção em perspectiva, em x e em z (cada bicho vira o pé, 0,6 m à frente e atrás, e a altura da etiqueta), dentro da janela livre medida nos elementos da página (título e placar no alto, barra embaixo). Desclassificados não contam. Se o bando não cabe a uma distância razoável (46 m no computador, 26 m no celular), o grupo encolhe do último colocado para o líder, com histerese. Dona Viga × Bolota: em t = 20 s e no fim, os dois aparecem no computador (`dpF1280_f_t20.png`: Dona Viga no alto, abaixo do placar; Bolota embaixo, acima da barra). Pista com 3 bichos (a Dona Viga derivou a z = +9,1): os três no quadro (`dt1280_f_t20.png`). **Ressalva:** no celular, com 14 m de distância entre os dois (fim do par da demonstração), o quadro leva só o líder (o outro, a 14 m, só caberia a 55 m de distância; o placar mostra o resto). No fim do duelo, o painel "Resultado" (centralizado) cobre o vencedor; "Fechar" o libera. |
| N2 câmera da Corrida na pista | **corrigido** | Mesmo enquadramento; desclassificados fora; o z de cada bicho é limitado à faixa das raias ± 2,5 m para o alvo (Seu Degrau a z = −34 m e limiar · s6 a −27 m não puxam mais a câmera); o líder (limiar · s15) fica no quadro em t = 12 e t = 20 s (`ctF1280_e_t12.png`, `ct1280_f_t20.png`). |
| N3 Replays vazio | **corrigido** | Versionados (13 MB, maior arquivo 3,3 MB): `LG_lim_s17_g000, g300, g500, g1000, g1499` (as gerações da linhagem do recordista que existem como replay; a g1499 é o de 36,17 m), `lagarta_plains` e `quadrupede_plains`. Lista própria `viewer/data/curados.json` (o `index.json` continua sendo o do disco de quem rodou, sem ser tocado); o menu mostra os curados primeiro e a página abre `LG_lim_s17_g1499` por padrão. `.gitignore` com as exceções. `publicar_site.sh` (testado em `dist_coder2`, depois removido): 7 replays na dist, 15 MB no total, "dist/ confere com git ls-files web", e a página servida da dist abre o recordista com 7 opções no seletor. |
| N4 Galeria, última fileira | **corrigido** | `frameGrid` afasta a câmera (×1,05, até 24 passos) até os cantos da grade, com os rótulos, caberem entre o menu e a barra de botões; no celular os rótulos só mostram o número (com 3 colunas se sobrepunham). |
| N5 régua no celular | **corrigido** | `posicionarRegua()` põe a régua logo acima da barra, qualquer que seja a altura dela (`ResizeObserver`); `cpm390_f_t20.png`. |
| N6 etiquetas | **corrigido** | `empilharEtiquetas` mantém a etiqueta dentro da tela (x e y) e a deixa a 15% de opacidade quando cruza o título, o placar, a régua ou a barra. |
| N7 faixas | **corrigido** | Faixa de 0,75 m (era 1,3), que só acompanha o bicho até 0,45 m do centro da raia (nunca mais se cruzam), mais um **anel com disco translúcido na cor do bicho no chão, sob o centro de massa** (na altura do relevo; some sobre um buraco). A cor liga o bicho à etiqueta e ao placar também quando ele sai da faixa. |
| N8 botão repetido | **corrigido** | No fim, "Pausar/Tocar/Rever" some (Duelo: sobra Revanche; Corrida: sobra Rever). |
| N9 kicker do Duelo | **corrigido** | "DUELO". |
| N10 número da etiqueta | **corrigido** | Bolinha na cor da raia no lugar do número. |
| N11 menu no celular | **corrigido** | O item ativo é levado ao meio da barra; folga de 24 px no fim, para o último item não ficar sob o degradê (`gal390.png`: "Galeria" inteiro). |
| N12 gráficos da Ciência no celular | **corrigido (com concessão)** | Rótulos de linha presos à borda esquerda da caixa enquanto ela rola (o leitor vê dado e dono) e abertura no meio; no "halteres" o rótulo passou para cima da linha (o gráfico também ficou mais largo no computador). Gráficos de barras (rótulo ao lado da barra) abrem na esquerda. Concessão: em "halteres" a legenda "geração ~480 / 1.499" do canto superior direito fica parcialmente fora da vista até rolar. |

Fora do escopo e não alterado: o rótulo "está treinando a revanche." na linha de desclassificados do painel de resultado do Duelo; o `index.json` local (`web/viewer/data/index.json`, versão do disco, ainda modificado na árvore e não commitado, como antes). **Não testado:** arrastar a câmera (órbita) com o novo enquadramento, GPU e celular reais, outros navegadores, Duelo com 4 bichos no celular.

---

## 8. Reinspeção 2 (O Inspetor), 04/12/2026, site publicado

Testado **no site publicado** (https://genese-8eb.pages.dev, conferido idêntico a `web/` do commit 3a32f0d: md5 de `enquadro.js`, `duelo.js`, `corrida.js`, `etiquetas.js` e `curados.json`), em 1280×720, 1920×1080 e 390×844 (toque, dpr 2). Capturas em `runs/_inspetor/cap5/` (não versionado); scripts `runs/_inspetor/seq5.sh` (= `seq3.sh` apontando para o site publicado) e `shot5.mjs` (= `shot.mjs` + passos `drag`, `wheel`, `fps`, `rawshot`). Provas: Duelo Dona Viga × Bolota (computador, 1920 e celular); Duelo com 4 bichos no celular (Dona Viga, Bolota, Nigiri, Bacon Saltitante); Duelo pista 5 com 3 e com 4 bichos; Corrida planície (1920 e celular) e pista 5 (1280); arraste e roda do mouse no Duelo; Abertura, Cérebro, Ciência, Replays e Galeria. **Console limpo em todas** (nenhum erro, aviso ou 404); os 7 replays curados respondem 200 no site publicado.

Resumo: **N1 a N11 corrigidos**, N12 corrigido em parte; dos parciais antigos, I4, I9 e I17 estão corrigidos e I16 continua aceito. Nenhuma regressão. Há **6 achados novos**: nenhum bloqueia; 3 são feios (o pior: o painel "Resultado" cobre o vencedor, M1) e 3 são detalhes.

### 8.1 Status

| Item | Status | Evidência |
|---|---|---|
| N1 câmera do Duelo | **corrigido** | Computador, t = 20 s: os dois no quadro, Dona Viga abaixo do placar e Bolota acima da barra (`cap5/dp1280_f_t20.png`, `dp1920_f_t20.png`). Pista com 3 bichos: os três aparecem até o fim (`dt1280_e_t12.png`, `dt1280_g_done.png`). No celular, no fim, só o líder (ressalva aceita; o placar mostra o resto: `dpm_f_t20.png`, `d4m_f_t20.png`). |
| N2 Corrida na pista | **corrigido** | O líder (limiar · s15) fica no quadro em t = 12 e t = 20 s (`ct1280_e_t12.png`, `ct1280_f_t20.png`). |
| N3 Replays vazio | **corrigido** | O site publicado abre o recordista (`vw1280.png`, `vw390.png`). Restam textos: M4. |
| N4 Galeria | **corrigido** | Os 12 corpos e os rótulos ficam acima da barra (`gal1280.png`). No celular a grade ficou pequena, mas inteira (`gal390.png`). |
| N5 régua no celular | **corrigido** | `cpm_c_t0.png`, `cpm_e_t12.png`. |
| N6 etiquetas | **corrigido** | As etiquetas sob o placar ficam a 15% (`ct1280_f_t20.png`: "Fatia de Menta · fora" quase apagada sobre o cabeçalho do placar) e dentro da tela. |
| N7 faixas | **corrigido** | As faixas não se cruzam mais e os anéis identificam o dono (`cp1920_f_t20.png`, `dp1280_d_t6.png`). |
| N8 botão repetido | **corrigido** | No fim, o Duelo mostra só "Escolher outros" e "Revanche", e a Corrida mostra "Rever" e "Nova largada" (`dp1280_g_done.png`, `ct1280_g_done.png`). |
| N9 kicker | **corrigido** | "DUELO". |
| N10 número da etiqueta | **corrigido** | Bolinha colorida. |
| N11 menu no celular | **corrigido** | O item ativo aparece inteiro em todas as páginas (`gal390.png`, `ci390_melhor.png`). |
| N12 Ciência no celular | **corrigido em parte** | O rótulo de cada linha fica visível. Mas números da ponta ainda saem cortados: em "Melhor bicho da semente", a legenda "geração ~48", o "…,93" da semente 16 e o ponto final da semente 17 (o recordista); em "diversidade fina", **o valor da barra "limiar" (r = 10) não aparece** (`ci390_melhor.png`, `ci390_repl.png`). Ver M6. |
| I4 câmera do Duelo | **corrigido** | Ver N1. |
| I9 rótulos da Galeria | **corrigido** | Ver N4. |
| I16 nomes técnicos na Corrida | **continua em parte (aceito)** | "limiar · s6", "atual · s8" e "limiar · s15" ao lado de "Seu Degrau" e "Fatia de Menta". |
| I17 Replays | **corrigido** | Em português, com vírgula, e o recordista abre por padrão. As incoerências que sobraram são de texto: M4. |

**Ressalvas do Coder 2, avaliadas:**
- **O painel "Resultado" cobre o vencedor:** confirmado no Duelo (computador e celular) e também na Corrida. Feio, no momento mais visto da demonstração: M1.
- **"está treinando a revanche." nos desclassificados:** isso não acontece. Pelo código (`duelo.js:519`), a piada só vai para o **último colocado válido** e só quando há 3 ou mais bichos; quem foi desclassificado recebe o motivo. No celular a coluna fica oculta. No teste com 4 bichos na pista 5 saiu "Bolota … diz que o chão estava torto." Está OK.
- **Arrastar a câmera (testado de fato, 6,7 fps no swiftshader):** não quebra nada. Um arraste horizontal de 260 px leva a câmera ao limite do cone (azimute 1,2 rad, inclinação no máximo), olhando os bichos de frente, com o céu preto no terço de cima. Os dois bichos continuam no quadro, porque o enquadramento usa a direção atual (`cap5/drag_a_logo.png`). Uns 4 a 6 s depois de soltar, a câmera volta sozinha à vista padrão (direção (−0,19; 0,64; 0,74) contra (−0,23; 0,62; 0,75) de antes; `drag_d_9s.png`). Arrastar para cima leva ao limite rente ao chão, ainda aceitável (`drag_e_cima.png`). A **roda do mouse** aproxima, mas o enquadramento desfaz o zoom em cerca de 3 s (`drag_f_zoom.png`, 9,5 m → 11,6 m). É esperado num modo automático e não é defeito.
- **Duelo com 4 bichos no celular:** funciona, com placar de 4 linhas, régua e barra sem sobreposição. Em t = 12 s o quadro leva os 2 primeiros (`d4m_e_t12.png`) e no fim só o líder. Na largada, cada etiqueta parece rotular o bicho de trás: M2.
- **Replays abrindo o recordista:** confirmado no site publicado (1280 e 390). O cartão, porém, diz "nota final 16,76 m" ao lado de "36,17 m em 20 s": M4.

### 8.2 Achados novos

#### M1 — Feio — Fim do Duelo e da Corrida: o painel "Resultado" fica bem em cima do vencedor
- **Reproduzir:** `/duelo/?bichos=TR_s12_id6174,SH_f8_s13&auto=1` e esperar o fim. Ou `/corrida/?pista=5` até o fim.
- **O que se vê:** no computador, o painel centralizado (y de 218 a 502 px) esconde a Dona Viga. Só a Bolota, a perdedora, aparece, embaixo à esquerda, e da Dona Viga sobra só a ponta da etiqueta na borda do painel (`cap5/dp1280_g_done.png`). No celular o painel ocupa de y = 280 a 570 (CSS) e a Dona Viga aparece só como um pedaço do anel embaixo dele (`dpm_g_done.png`). Com 4 bichos, o Bacon Saltitante (o vencedor) fica atrás do painel (`d4m_g_done.png`). Na Corrida (pista 5), o líder fica atrás do painel e a câmera mostra um desclassificado de perto, à direita (`ct1280_g_done.png`).
- **Causa:** `#overlay` é `display:flex; align-items:center; justify-content:center` (`web/corrida/corrida.css:56`, também usado pelo Duelo). A câmera continua mirando o centro da tela, porque `janelaLivre` (`web/duelo/duelo.js:411`, `web/corrida/corrida.js:463`) não conhece o painel.
- **Correção sugerida (mínima):** no estado `done`, encostar o painel embaixo, acima da barra, e incluí-lo nos elementos "de baixo" da janela livre. Assim a câmera enquadra os bichos na faixa entre o placar e o painel:
  ```css
  body.fim #overlay { align-items: flex-end; padding-bottom: calc(var(--bar-h, 72px) + 16px); }
  @media (max-width: 760px) { body.fim .result .legenda { display: none; } }   /* painel mais baixo no celular */
  ```
  ```js
  // duelo.js janelaDaTela() e corrida.js janelaDaTela(): acrescentar o painel à lista "baixo"
  janelaLivre([hud, $('board')], [$('bar'), document.querySelector('#overlay .result')], stage.height)
  // finishRace(): document.body.classList.add('fim'); janelaCache.v = null;   rematch()/Fechar: remove('fim')
  ```
  Se a janela livre ficar menor que 25% da altura, `janelaLivre` já usa a janela mínima. A outra saída é mostrar o painel 2 s depois do fim, para a câmera mostrar a chegada primeiro. A primeira é melhor.

#### M2 — Feio (detalhe no computador) — Largada: cada etiqueta parece rotular o bicho de trás
- **Reproduzir:** qualquer prova na planície, no instante da largada (Corrida com 6 bichos em 1920, Duelo com 4 no celular, e até o Duelo com 2 em 1280).
- **O que se vê:** a etiqueta "limiar · s6" fica logo acima do corpo e do anel do Seu Degrau, "Fatia de Menta" fica sobre o anel do limiar · s6, e assim por diante (`cap5/cp1920_c_t0.png`). No celular com 4 bichos, "Bolota" fica sobre a base da Dona Viga, "Nigiri" sobre a Bolota e "Bacon Saltitante" sobre o Nigiri (`d4m_c_t0.png`). No Duelo com 2, "Bolota" fica encostada na base da Dona Viga (`dp1280_c_t0.png`). Com a bolinha colorida dá para conferir, mas a primeira leitura é a errada.
- **Causa:** a âncora é o centro de massa + 0,95 m (`web/duelo/duelo.js:386` e `web/corrida/corrida.js:437`, `_v.y += 0.95`), qualquer que seja a altura do bicho. Com a câmera de cima e as raias a 1,75 m, 0,95 m acima de um bicho baixo (Bolota, Seu Degrau) cai sobre a raia de trás na tela. Depois o empilhamento ainda empurra para cima.
- **Correção:** ancorar no **topo do corpo** (maior y dos pontos + 0,2 m; o `view` já tem os pontos em `raw`, e basta guardar o y máximo em `refresh`). Opcional: em `empilharEtiquetas`, se uma etiqueta for empurrada mais de ~30 px acima da âncora, desenhar um fio de 1 px até a âncora.

#### M3 — Detalhe — Replays: o campo "pista" sai da barra e está sem estilo
- **O que se vê:** em 1280×720, o rótulo "pista" e a caixa "auto" ficam **fora** da barra de controles, à direita (x de 1004 a 1102, e a barra termina em 1020). A caixa é cinza-clara, o estilo padrão do navegador, destoando do tema escuro. No celular ela cabe, mas continua cinza (`cap5/vw1280.png`, `vw390.png`).
- **Causa:** `web/viewer/index.html:47` `.bar { width: min(760px, …) }` sem `flex-wrap` no computador, e nenhuma regra para `input[type=number]`.
- **Correção:** `width: min(900px, calc(100% - 32px))` e
  `.bar input[type=number] { background: rgba(255,255,255,.06); color: var(--text); border: 1px solid var(--line); border-radius: 8px; padding: 5px 8px; color-scheme: dark; }`.

#### M4 — Detalhe — Replays: números do recordista que não batem com o resto do site
- **O que se vê:** (a) o cartão diz "nota final **16,76 m**", e a linha de cima diz "36,17 m em 20 s na evolução". O replay tem só 10 s (301 quadros a 30 fps; `fitness: 16.76` no JSON), mas nada na tela avisa. Quem acabou de ver 36,17 m na Abertura e na Corrida vai perguntar. (b) O título é "Geração 1499", e a Abertura apresenta o mesmo bicho como "geração 1.408" (quando nasceu). Além disso, "1499" está sem o ponto de milhar. (c) O grupo do seletor se chama "Linhagem LG_lim_s17 (AG)", um código interno.
- **Correção:** (a) em `web/viewer/main.js:424`, rótulo "distância no replay (10 s)" ou `${br(r.fitness)} m em ${fmt(tEnd)} s`. (b) Para os curados, título "Seu Degrau · geração 1.499 (nasceu na 1.408)" e `toLocaleString('pt-BR')` nos números de geração. (c) `main.js:524`, mapear `LG_lim_s17` → "Linhagem do recordista (Seu Degrau)".

#### M5 — Detalhe — Corrida no celular: as contagens de voxels saem cortadas no placar
- "Fatia de Menta 490 v…" e "Tenda Vermelha 27…" (`cap5/cpm_c_t0.png`, `cpm_f_t20.png`). No celular a contagem não acrescenta nada: esconder `.vox` no placar em `@media (max-width: 760px)` (`web/corrida/corrida.css`).

#### M6 — Detalhe — Ciência no celular: números da ponta ainda cortados (resto do N12)
- "Melhor bicho da semente": a legenda sai como "geração ~48", o valor de partida da semente 16 como "93", e o ponto final da semente 17 (o recordista) fica fora da caixa à direita. "Mas é diversidade fina": o número da barra "limiar" (r = 10) **não aparece**, porque a barra vai até a borda (`cap5/ci390_melhor.png`, `ci390_repl.png`).
- **Correção:** no celular, ajustar o domínio x aos dados (no "halteres", de ~23 a ~37, sem largura mínima forçada, para caber em 340 px sem rolar) e, nas barras, reservar ~44 px à direita da maior barra para o rótulo (`web/ciencia/charts.js`, a escala `x` da barra: `range([x0, W − 44])`).

### 8.3 Conferido e OK nesta reinspeção
- Console limpo, sem 404, no site publicado: Abertura, Corrida (planície e pista; 1280, 1920 e celular), Duelo (2, 3 e 4 bichos; planície e pista; 1280, 1920 e celular), Cérebro (1920), Ciência (1920 e celular), Replays (1280 e celular) e Galeria (1280, 1920 e celular).
- Duelo: o resultado com 4 bichos na pista ("Degrau Sabido venceu por 5,12 m sobre Dona Viga") bate com o placar. "Revanche" no fim volta à contagem (`count`) e reproduz a prova (`dq_revanche.png`). Durante a contagem, Pausar e Revanche ficam desligados.
- Abertura 1920: hero, trilha e cartões alinhados; "✓ igual à nota gravada, 36,170 m". No celular, os contadores de "Quanto custou" animam ao rolar (132 rodadas, 59.493 gerações, 2.158.275 simulações; `ab390_custo.png`).
- Escolha do Duelo em 1920: grade de 5 colunas centrada e barra de escolha fixa. As miniaturas carregam aos poucos (spinner), o que é esperado.
- Corrida na planície em 1920, t = 20 s: os 6 bichos no quadro, faixas separadas, etiquetas sem sobreposição, régua com os 6 pontos (`cp1920_f_t20.png`).
- Não testado: GPU e celular reais, Safari e Firefox, e Replays em 1920 (a captura estourou o tempo no swiftshader; a página carregou sem erro).

---

## 9. Correções (Coder 3), 04/12/2026

Nada de `core/`, física, WASM nem números dos relatórios foi tocado (`analysis/verificar_ciencia.py`: 267 conferências, 0 erros). Verificado em 1280×720 e 390×844 com swiftshader (`runs/_inspetor/cap6/`, não versionado), console limpo em todas as capturas.

| Item | Status | O que foi feito |
|---|---|---|
| M1 painel "Resultado" cobre o vencedor | **corrigido** (com ressalva) | O painel agora fica **encostado acima da régua e da barra** (`#overlay > .result { align-self: flex-end; margin-bottom: var(--res-b) }`; `posicionarResultado()` mede a barra e põe `--res-b`) e entra como elemento "de baixo" na janela livre do enquadramento (`duelo.js`, `corrida.js`). No computador, com o painel na tela, o placar (no canto) sai da conta do alto, senão a janela esmagada mandava a câmera para trás do painel. `janelaLivre` (`shared/enquadro.js`) mudou: quando sobra menos de 25% da altura, a janela mínima **cresce para cima**, mantendo o pé (antes crescia para os dois lados e entrava atrás do painel). O painel ficou menor: em telas baixas (≤ 800 px de altura) perde a explicação em texto; no celular ele é compacto (linhas de ~26 px, sem explicações, nomes sem quebra). Duelo 1280×720 (`dp1280_g_done.png`): Dona Viga inteira e com etiqueta acima do painel; Duelo no celular (`dqm.png`, prova de 6 s): vencedor e perdedor acima do painel compacto. Corrida, pista 5 com 6 bichos em 1280×720 (`cq5.png`): o líder e as etiquetas aparecem acima do painel, mas o pé de alguns bichos fica rente à borda dele (6 linhas de tabela são muito para 720 px). Para testar o quadro final sem esperar a câmera suave no swiftshader, a Corrida ganhou o gancho de depuração `window.__corrida.snapCamera()`. |
| M2 etiqueta ancorada no topo do corpo | **corrigido** | `CreatureView.computeTopY()` guarda o ponto mais alto do corpo (`topY`, atualizado em `refresh`); a etiqueta fica 0,25 m acima dele (`topoWorldY` em `duelo.js` e `corrida.js`), em vez de 0,95 m acima do centro de massa. Largada na pista 5 (`cp5_c_t0.png`): cada etiqueta fica logo sobre o seu bicho. |
| M3 campo "pista" nos Replays | **corrigido** | Barra de 840 px (era 760), seletor de replays limitado a 215 px (no celular segue ocupando a linha inteira) e a caixa numérica no tema escuro (`input[type=number]`, `color-scheme: dark`). A legenda de canto não é mais coberta (`vw1280.png`, `vw390.png`). |
| M4 números do recordista em Replays | **corrigido** | Ver a investigação abaixo. Cartão: "distância em 10 s: 16,76 m" (rótulo calculado da duração do replay); título "Linhagem do recordista · geração 1.499"; subtítulo "… 36,17 m em 20 s na evolução (este replay: 16,76 m em 10 s)" mais "Mesmo corpo do campeão de 36,17 m, que nasceu na geração 1.408 e estava na população final."; seletor agrupado em "Recordista (linhagem da semente 17)" com "geração 1.499 (a final)"; ponto de milhar nas gerações (`milhar`). |
| M5 contagem de voxels no placar do celular | **corrigido** | `#board .row .nm small { display: none }` no celular. |
| M6 Ciência no celular | **corrigido** | `charts.js`: "halteres" e "barras" são desenhados num viewBox estreito (360) quando a tela tem até 640 px (função `layout`), de modo que cabem na caixa **sem rolar** e sem número cortado (legenda "geração ~480 / 1.499", valor final da semente 17, valor da barra "limiar" r = 10: `ci390_melhor.png`, `ci390_repl.png`); a dica "deslize para os lados" só aparece nos gráficos de pontos (que continuam largos e rolam). Escolha feita na hora de desenhar; se a tela girar depois, o CSS limita o gráfico estreito a 440 px. |

**M4, a verdade nos arquivos (nada inventado):**
- O replay `LG_lim_s17_g1499.json` tem 301 quadros a 30 fps (**10 s**), `fitness` = 16,759982. A nota de 36,17 m (36,167288 na GPU da evolução; 36,169892 na CPU em double, S2-f) é de uma prova de **20 s**. Não há contradição: são duas durações. O subtítulo do arquivo ("36.17 m em 20 s na evolução") é a nota da evolução, e o `fitness` do arquivo é a do replay de 10 s.
- **1.408 × 1.499:** o campeão de 36,17 m é o id **38418**, que nasceu na geração **1.408** (`lineage.csv`: `1408,38418,38332,mutação (ritmo)`; o relatório da campanha longa o chama de "g1.410" por ser o instantâneo da população em que foi medido). O replay da geração 1.499 é o melhor dessa geração no `best.jsonl`: id **40784**, filho (mutação de corpo) de 40609. Na geração 1.499 os dois, 38418 e 40784, estão na população com **a mesma nota da evolução (36,167288) e os mesmos hashes de silhueta (`eb1200e01eae3548`) e de corpo (`7531cc6e30938967`)**. Ou seja, o corpo do replay é o do campeão; o genoma (ids) é de um descendente. O genoma do replay é de fato diferente do da trilha (comparado). **Não rodei a simulação de 20 s do id 40784**; a igualdade de nota vem da evolução (GPU, float), não de uma confirmação na CPU.
- A Abertura continua dizendo "geração 1.408" (quando nasceu), coerente com o texto novo.
- O replay de 10 s não foi regerado e nenhum JSON de replay foi alterado: o texto é composto em `viewer/main.js` (`LINHAGENS`, `NOTAS_REPLAY`), só para os replays `LG_*_g*`. O modo "ao vivo (WASM)" usa a mesma duração do replay (10 s) e compara com 16,76 ("✓ igual ao gravado").

**Não testado / ressalvas:** Duelo com 4 bichos no celular e GPU e celular reais (só swiftshader); a câmera foi levada ao quadro final por `seek(…, 1)` / `snapCamera()`, porque no swiftshader (1 a 2 quadros por segundo) a suavização normal não converge a tempo; na Corrida com 6 bichos em tela de 720 px de altura o painel ainda encosta no pé de alguns bichos.
