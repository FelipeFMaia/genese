// =============================================================================
// corrida.js — Corrida de fantasmas: vários campeões na MESMA pista, simulados ao vivo no navegador
// -----------------------------------------------------------------------------
// Fluxo:
//   1. carrega os campeões (data/campeoes.json e, se existir, data/campeoes_terreno.json: os do experimento de
//      terreno entram sem nenhum código novo, só pelo arquivo de dados);
//   2. para cada bicho escolhido, cria um SimClient (Web Worker + WebAssembly) que simula os 20 s da prova;
//   3. quando todos já simularam o bastante para tocar sem engasgar ("largada segura"), faz a contagem e larga;
//   4. a cada quadro: posições interpoladas → pele de gelatina (CreatureView), placar, etiquetas, câmera.
//
// Raias: a física é infinita em z, então cada bicho roda na sua própria simulação e a tela só os coloca lado a
// lado (um deslocamento em z por raia). Eles NÃO colidem: por isso "fantasmas".
//
// Dois tipos de prova:
//   - Planície: a nota é a distância total (em qualquer direção). O chão é igual em todas as direções, então cada
//     bicho é GIRADO na tela para correr para a direita (o giro é rígido e constante: não muda o movimento).
//   - Pista com obstáculos ESPELHADA: obstáculos dos dois lados da largada (x = 0); a nota é |dx|; cada bicho escolhe
//     o seu lado (os que vão para a esquerda correm contra a corrente da câmera: é de propósito).
// A nota mostrada no fim é a do navegador; quando a prova é a mesma da evolução (planície, 20 s), ela é comparada
// com a nota gravada (n0, reavaliação na CPU): devem coincidir (determinismo bit a bit, decisão D7).
// =============================================================================
import * as THREE from 'three';
import { createStage } from '../shared/kit.js';
import { CreatureView } from '../shared/creature_view.js';
import { buildWideTrack, flatTerrain, disposeLanes, followLane, followMark } from '../shared/terrain_view.js';
import { empilharEtiquetas } from '../shared/etiquetas.js';
import { enquadrar, escolherGrupo, janelaLivre, alturaAteTopo } from '../shared/enquadro.js';
import { SimClient } from '../shared/sim_client.js';
import { mountNav } from '../shared/nav.js';

mountNav('corrida', '../');

const P = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const fmt = (x, d = 2) => x.toFixed(d).replace('.', ',');           // número em português
const LANE_COLORS = ['#7cf3e1', '#ffd166', '#ff5f6d', '#8aa4ff', '#c792ff', '#ff9a4d', '#6ee7a0', '#ff7ad9'];
const MAX_RACERS = 8;
const LANE_SPACING = 1.75, LANE_WIDTH = 1.5;   // raias estreitas: os bichos têm ~1 m e são fantasmas (podem invadir a vizinha)
const PHOTO = P.has('t');                                              // modo foto: espera tudo simular, vai ao instante t e para

// ----------------------------------------------------------------------------
// Palco
// ----------------------------------------------------------------------------
const stage = createStage($('stage'), { shadowHalf: 13, fogNear: 26, fogFar: 80, preserve: PHOTO });
stage.gridUniforms.uReach.value = 4.0;
stage.key.shadow.camera.far = 40;
stage.key.shadow.mapSize.set(4096, 4096);
stage.camera.position.set(-2.5, 9, 9.5);
stage.controls.target.set(0, 0.4, 0);
stage.guardOrbit(new THREE.Vector3(-2.5, 9, 9.5));   // órbita limitada e retorno à vista padrão (inspeção 03/12, I5)
const topMat = stage.groundMat;  // o chão usa a grade procedural
// Fundo escuro (fundo dos buracos da pista). Na PLANÍCIE o chão do palco é a grade contínua (groundMat), sem laje nem borda.
const darkMat = new THREE.MeshStandardMaterial({ color: '#04060c', roughness: 1.0, metalness: 0 });
const sideMat = new THREE.MeshStandardMaterial({ color: '#2a3350', roughness: 0.8, metalness: 0.05 });

// ----------------------------------------------------------------------------
// Dados
// ----------------------------------------------------------------------------
let champs = [];   // todos os campeões carregados (campeoes.json + campeoes_terreno.json)
let suggestedSeed = null;  // `pista_sugerida` do arquivo do terreno (escolha editorial; ver analysis/varrer_pistas.mjs)
async function loadData() {
  const out = [];
  for (const [file, required] of [['campeoes.json', true], ['campeoes_terreno.json', false]]) {
    try {
      const r = await fetch(`../data/${file}`);
      if (!r.ok) throw new Error(r.status);
      const d = await r.json();
      for (const c of d.campeoes) { c.arquivo = file; out.push(c); }
      if (d.pista_sugerida) suggestedSeed = d.pista_sugerida;
    } catch (e) {
      if (required) throw e;  // o arquivo do terreno é opcional (ainda não existe até as rodadas terminarem)
    }
  }
  try {   // nomes das cartas do Duelo (opcional): o público lê "Seu Degrau", não "limiar · s17"
    const r = await fetch('../data/cartas.json');
    if (r.ok) { const nomes = new Map((await r.json()).cartas.map((c) => [c.chave, c.nome])); for (const c of out) c.nome = nomes.get(c.chave); }
  } catch (e) { /* sem cartas: fica o código */ }
  return out;
}
/** Nota gravada (a que o navegador deve reproduzir), a de validação ou, nos bichos do terreno escolhidos pela régua, a média no banco de 20 pistas (CPU double), para ordenar e mostrar. */
const noteOf = (c) => c.nota_n0 ?? c.nota_validacao ?? c.nota_banco ?? 0;
const codeName = (c) => `${c.braco.replace('queda k = 8', 'queda')} · s${c.semente}`;
/** Nome para o público: o da carta do Duelo (cartas.json) quando existe ("Seu Degrau"); senão o código do experimento. */
const shortName = (c) => c.nome ?? codeName(c);
const longName = (c) => `${c.experimento} · ${c.braco} · semente ${c.semente}`;

// Pré-seleções: funções sobre a lista de campeões (o resultado respeita MAX_RACERS).
const PRESETS = {
  melhores: { rotulo: 'Os 6 melhores', fn: (cs) => [...cs].filter((c) => c.nota_n0).sort((a, b) => b.nota_n0 - a.nota_n0).slice(0, 6).map((c) => c.chave) },
  limiar: { rotulo: 'Seis sementes do limiar', fn: (cs) => cs.filter((c) => /^LG_lim_/.test(c.chave)).map((c) => c.chave) },
  bracos: {
    rotulo: 'As 4 versões do algoritmo (E2)',
    fn: (cs) => ['atual', 'puro', 'corrigido', 'limiar'].map((b) =>
      cs.filter((c) => c.experimento === 'E2' && c.braco === b).sort((x, y) => y.nota_n0 - x.nota_n0)[0]?.chave).filter(Boolean),
  },
  queda: { rotulo: 'Queda radial: com × sem', fn: (cs) => ['LG_lim_s12', 'SH_f8_s12', 'LG_lim_s15', 'SH_f8_s15', 'LG_lim_s16', 'SH_f8_s16'].filter((k) => cs.some((c) => c.chave === k)) },
  terreno: { rotulo: 'Terreno: treinados em obstáculos × em chão plano', fn: (cs) => cs.filter((c) => c.arquivo === 'campeoes_terreno.json').map((c) => c.chave) },
};

// ----------------------------------------------------------------------------
// Estado da prova
// ----------------------------------------------------------------------------
const race = {
  state: 'idle',        // idle | prep | count | run | done
  t: 0, speed: 1, playing: true, duration: 20, mode: 'plains', seed: 7,
  racers: [], lanes: null, terrain: null, stalled: false, dirty: true, prepStart: 0,
  cam: P.get('cam') ?? 'bando',
};

function selection() { return [...document.querySelectorAll('#picker input:checked')].map((i) => i.value); }

// ----------------------------------------------------------------------------
// Seletor de bichos
// ----------------------------------------------------------------------------
function buildPicker() {
  const el = $('picker');
  const groups = new Map();
  for (const c of champs) {
    const k = `${c.experimento} — ${c.braco}`;
    if (!groups.has(k)) groups.set(k, []);
    groups.get(k).push(c);
  }
  let html = '<h4>Pré-seleções</h4><div class="presets">' +
    Object.entries(PRESETS).filter(([k]) => k !== 'terreno' || champs.some((c) => c.arquivo === 'campeoes_terreno.json'))
      .map(([k, p]) => `<button class="btn" data-preset="${k}">${p.rotulo}</button>`).join('') + '</div>';
  html += '<h4>Todos os campeões</h4>';
  for (const [g, cs] of groups) {
    html += `<div class="grp">${g}</div>`;
    for (const c of cs.sort((a, b) => noteOf(b) - noteOf(a))) {
      html += `<label class="ch"><input type="checkbox" value="${c.chave}"><span>${c.nome ? c.nome + ' · ' : ''}semente ${c.semente}${c.destaque ? ' ★' : ''}</span>` +
        `<span class="n">${fmt(noteOf(c), 2)} m</span><span class="v">${c.voxels} vox</span></label>`;
    }
  }
  html += '<div class="foot"><span id="pk-count">0 escolhidos (máx. 8)</span><button class="btn primary" id="pk-go">Largar com estes</button></div>';
  el.innerHTML = html;
  el.querySelectorAll('input').forEach((i) => (i.onchange = () => { enforceMax(i); updatePickCount(); }));
  el.querySelectorAll('[data-preset]').forEach((b) => (b.onclick = () => applyPreset(b.dataset.preset)));
  $('pk-go').onclick = () => { $('picker').classList.add('hidden'); startRace(selection()); };
}
function enforceMax(changed) {
  if (selection().length > MAX_RACERS) changed.checked = false;
}
function updatePickCount() { $('pk-count').textContent = `${selection().length} escolhidos (máx. ${MAX_RACERS})`; }
function setSelection(keys) {
  document.querySelectorAll('#picker input').forEach((i) => (i.checked = keys.includes(i.value)));
  updatePickCount();
}
function applyPreset(name) {
  setSelection(PRESETS[name].fn(champs).slice(0, MAX_RACERS));
  if (name === 'terreno' && suggestedSeed) { $('course').value = 'track'; $('seed').value = suggestedSeed; $('seed').classList.remove('hidden'); }
}

// ----------------------------------------------------------------------------
// Início da prova
// ----------------------------------------------------------------------------
function teardown() {
  for (const r of race.racers) {
    r.client.terminate();
    if (r.group) { stage.scene.remove(r.group); r.view?.dispose(); }
    r.tag?.remove();
  }
  if (race.lanes) { stage.scene.remove(race.lanes.group); disposeLanes(race.lanes); }
  race.racers = []; race.lanes = null; race.terrain = null;
  $('board').innerHTML = ''; $('overlay').innerHTML = '';
  $('tags').innerHTML = '';
}

function startRace(keys) {
  teardown();
  keys = keys.slice(0, MAX_RACERS);
  if (!keys.length) return;
  race.mode = $('course').value;
  race.seed = Math.max(1, parseInt($('seed').value, 10) || 7);
  race.duration = Number(P.get('dur') ?? 20);
  race.speed = Number($('speed').value);
  race.t = 0; race.playing = true; race.state = 'prep'; race.stalled = false; race.dirty = true;
  race.prepStart = performance.now();
  setPlayLabel();
  $('b-go').textContent = 'Nova largada';

  const sel = keys.map((k) => champs.find((c) => c.chave === k)).filter(Boolean);
  const many = sel.length > 3 || P.has('leve');  // muitos bichos (ou ?leve): pele de 1 nível e material sem transmissão
  sel.forEach((c, i) => {
    const color = LANE_COLORS[i % LANE_COLORS.length];
    const spec = {
      genome: c.genoma, resolution: c.avaliacao.grade, duration: race.duration,
      trackSeed: race.mode === 'track' ? race.seed : 0,
      trackSpec: 'calibrada-espelhada',
      speedRule: c.avaliacao.regra_velocidade,
    };
    const r = { c, i, color, view: null, group: null, comStart: null, yaw: 0, dist: 0, final: null, tag: null, row: null, dot: null,
                client: null, valid: true, dqAt: null };
    r.client = new SimClient(spec, (ev) => onSimEvent(r, ev, many));
    race.racers.push(r);
  });
  // A raia de cada bicho: criada já (com a pista da planície), e refeita quando o 1º cabeçalho trouxer o terreno real.
  buildLaneSet(flatTerrain());
  $('strip').classList.remove('hidden');
  buildBoard();
  buildStrip();
  renderPrep();
  $('title').textContent = race.mode === 'track' ? `Pista com obstáculos nº ${race.seed}` : 'Planície, 20 segundos';
  $('subtitle').innerHTML = race.mode === 'track'
    ? 'Obstáculos dos <b>dois lados</b> da largada (traço no meio). A nota é o deslocamento |dx|: cada bicho escolhe o seu lado. Os campeões das rodadas TR foram treinados com obstáculos; os demais (TR0, E2, campanha longa), em chão plano.'
    : 'A prova da evolução: quem chega mais longe em 20 s, em qualquer direção. Cada bicho foi girado na tela para correr para a direita.';
}

/**
 * Chão da prova. Planície: o chão do palco (grade contínua, 240 m) e só as raias PINTADAS; pista: uma laje larga e contínua
 * com o relevo H(x) (a física é infinita em z: um buraco é uma vala de lado a lado). Nos dois casos NENHUM pedaço de
 * chão anda atrás do bicho: só a faixa pintada de cada raia, que segue o z do MUNDO dele (inspeção 03/12, I1).
 */
function buildLaneSet(terrain) {
  if (race.lanes) { stage.scene.remove(race.lanes.group); disposeLanes(race.lanes); }
  race.terrain = terrain;
  const track = race.mode === 'track';
  race.lanes = buildWideTrack(terrain, race.racers.length, {
    stripeWidth: 0.75, spacing: LANE_SPACING, topMat, sideMat, bottom: -1.0, flat: !track, colors: race.racers.map((r) => r.color),
  });
  stage.scene.add(race.lanes.group);
  stage.ground.material = track ? darkMat : topMat;
  stage.ground.position.y = track ? -1.0 : 0;
  race.racers.forEach((r, i) => { r.laneZ = race.lanes.zs[i]; if (r.group) r.group.position.z = r.laneZ; });
  buildStrip();
}

function onSimEvent(r, ev, many) {
  if (ev === 'header') {
    if (race.mode === 'track' && r.client.header.terrain && race.terrain.seed !== r.client.header.terrain.seed) {
      buildLaneSet(r.client.header.terrain);  // a pista real (do WASM), a mesma para todos
    }
    r.view = new CreatureView(r.client.header, { levels: many ? 1 : 2, jelly: !many });
    r.group = new THREE.Group();
    r.group.position.set(0, 0, r.laneZ);
    r.group.add(r.view.mesh);
    r.group.visible = false;   // só aparece quando a primeira pose chegar (I2: antes, ficava com todos os pontos na origem)
    r.posed = false;
    stage.scene.add(r.group);
    makeTag(r);
    race.dirty = true;
  } else if (ev === 'frames') {
    race.dirty = true;         // chegou quadro novo: se este bicho ainda não tem pose, o próximo laço a põe (I2)
  } else if (ev === 'done') {
    r.valid = r.client.result.valid;
    if (!r.valid) r.dqAt = r.client.times[r.client.times.length - 1];
  } else if (ev === 'error') {
    r.valid = false;
    r.error = r.client.error;
  }
  if (race.state === 'prep') renderPrep();
}

// ----------------------------------------------------------------------------
// Preparo: espera simular o bastante para tocar sem engasgar
// ----------------------------------------------------------------------------
/** O racer já tem o bastante? Precisa de 5 s simulados (para a direção na planície) e de fôlego para o resto da prova. */
function racerReady(r) {
  const c = r.client;
  if (c.error) return true;
  if (c.done) return true;
  if (!c.header || c.simTime < Math.min(5, race.duration)) return false;
  // Largando agora a velocidade v: consome v s de simulação por segundo; a simulação produz `rate` s por segundo.
  return c.simTime + c.rate() * 0.9 * (race.duration / race.speed) >= race.duration;
}
const allReady = () => race.racers.every(racerReady);

function renderPrep() {
  const ov = $('overlay');
  if (race.state !== 'prep') return;
  const rows = race.racers.map((r) => {
    const c = r.client;
    const pct = c.done ? 100 : Math.min(99, (c.simTime / race.duration) * 100);
    const txt = c.error ? 'erro' : c.done ? 'pronto' : `${pct.toFixed(0)}%`;
    return `<div class="sim" style="--c:${r.color}"><i></i><div><div style="font-size:12px;margin-bottom:3px">${shortName(r.c)} <span class="muted">${r.c.voxels} voxels</span></div><div class="pb"><b style="width:${pct}%"></b></div></div><span>${txt}</span></div>`;
  }).join('');
  ov.innerHTML = `<div class="box glass prep"><h3>Preparando a largada</h3>
    <p>Cada bicho está sendo simulado agora, no seu navegador, pelo mesmo código C++ da evolução (WebAssembly). A prova larga quando todos já tiverem simulado o bastante para correr sem engasgar.</p>
    ${rows}<div class="actions"><button class="btn" id="go-now">Largar já</button></div></div>`;
  $('go-now').onclick = beginCountdown;
}

function beginCountdown() {
  if (race.state !== 'prep') return;
  race.state = 'count';
  decideYaws();
  if (PHOTO) { race.state = 'run'; $('overlay').innerHTML = ''; return; }  // modo foto: sem contagem
  let n = 3;
  const tick = () => {
    if (race.state !== 'count') return;
    if (n === 0) {
      race.state = 'run';
      $('overlay').innerHTML = '<div class="count" style="font-size:90px">VAI!</div>';
      setTimeout(() => { if (race.state === 'run') $('overlay').innerHTML = ''; }, 700);
      return;
    }
    $('overlay').innerHTML = `<div class="count">${n}</div>`;
    n--;
    setTimeout(tick, 900);
  };
  tick();
}

/** Planície: gira cada bicho (em torno do eixo vertical) para a direção do deslocamento nos primeiros ~5 s apontar para +x. */
function decideYaws() {
  for (const r of race.racers) {
    r.yaw = 0;
    const c = r.client;
    if (!c.header || race.mode !== 'plains' || c.frames.length < 3) continue;
    const view = r.view;
    const k0 = Math.round(c.header.settleTime * c.header.fps);
    const kN = Math.min(c.frames.length - 1, Math.round(5 * c.header.fps));
    const a = view.computeCom(c.frames[k0], new THREE.Vector3()), b = view.computeCom(c.frames[kN], new THREE.Vector3());
    const dx = b.x - a.x, dz = b.z - a.z;
    if (Math.hypot(dx, dz) > 0.3) r.yaw = Math.atan2(dz, dx);
    r.group.rotation.y = r.yaw;
  }
}

// ----------------------------------------------------------------------------
// Placar, faixa de posição e etiquetas
// ----------------------------------------------------------------------------
const rowH = () => (window.innerWidth < 760 ? 28 : 40);   // placar compacto no celular (casa com o CSS)
function buildBoard() {
  const n = race.racers.length;
  $('board').innerHTML = `<div class="head"><span>Placar ao vivo</span><span>${race.mode === 'track' ? '|dx|' : 'distância'}</span></div><div class="rows" style="height:${n * rowH()}px"></div>`;
  const rows = $('board').querySelector('.rows');
  for (const r of race.racers) {
    const row = document.createElement('div');
    row.className = 'row';
    row.style.setProperty('--c', r.color);
    row.innerHTML = `<div class="pos">–</div><div class="nm">${shortName(r.c)}<small>${r.c.voxels} vox</small></div><div class="d">0,00 m</div><div class="bar"><i></i></div>`;
    rows.appendChild(row);
    r.row = row;
    row.style.transform = `translateY(${r.i * rowH()}px)`;
  }
}

/** Faixa: eixo de posição. Planície: distância 0–40 m; pista: x de −45 a +45 m (com os obstáculos marcados). */
const AXIS = { plains: [0, 40], track: [-45, 45] };
function buildStrip() {
  const ax = $('axis');
  ax.innerHTML = '';
  const [lo, hi] = AXIS[race.mode];
  const pos = (x) => ((x - lo) / (hi - lo)) * 100;
  const step = race.mode === 'track' ? 15 : 10;
  for (let x = lo; x <= hi + 1e-6; x += step) {
    const tk = document.createElement('div');
    tk.className = 'tick'; tk.style.left = pos(x) + '%'; tk.textContent = `${x} m`;
    ax.appendChild(tk);
  }
  if (race.mode === 'track' && race.terrain?.obstacles) {
    for (const o of race.terrain.obstacles) {
      const e = document.createElement('div');
      e.className = 'obs'; e.style.left = pos((o.x0 + o.x1) / 2) + '%';
      ax.appendChild(e);
    }
  }
  const lb = document.createElement('div');
  lb.className = 'lbl'; lb.style.left = '0'; lb.textContent = race.mode === 'track' ? '← esquerda' : 'LARGADA';
  ax.appendChild(lb);
  const lb2 = document.createElement('div');
  lb2.className = 'lbl'; lb2.style.right = '0'; lb2.textContent = race.mode === 'track' ? 'direita →' : 'META';
  ax.appendChild(lb2);
  for (const r of race.racers) {
    const d = document.createElement('div');
    d.className = 'dot'; d.style.setProperty('--c', r.color);
    d.style.left = pos(race.mode === 'track' ? 0 : 0) + '%';
    ax.appendChild(d);
    r.dot = d;
  }
}
function makeTag(r) {
  const t = document.createElement('div');
  t.className = 'tag'; t.style.setProperty('--c', r.color);
  t.innerHTML = `<b></b>${shortName(r.c)}`;
  $('tags').appendChild(t);
  r.tag = t;
}

const _v = new THREE.Vector3();
/** Distância do bicho no instante atual (planície: total; pista: |dx|), a partir do centro de massa de `view.raw`. */
function racerDist(r) {
  if (!r.view) return 0;
  const c = r.client;
  if (!r.comStart && c.frames.length) {
    const k = Math.round(c.header.settleTime * c.header.fps);
    if (c.frames.length > k) r.comStart = r.view.computeCom(c.frames[k], new THREE.Vector3());
  }
  if (!r.comStart || race.t < c.header.settleTime) return 0;
  const com = r.view.com;
  return race.mode === 'track' ? Math.abs(com.x - r.comStart.x) : Math.hypot(com.x - r.comStart.x, com.z - r.comStart.z);
}

/** O bicho já foi desclassificado (anti-trapaça) neste instante da prova? */
const isDq = (r) => r.dqAt !== null && race.t >= r.dqAt - 1e-6;
/** Chave de classificação: o desclassificado vai para o fim do placar, com a distância que tinha. */
const rankKey = (r) => (isDq(r) ? -1 : r.dist);

function updateHud() {
  const ranked = [...race.racers].sort((a, b) => rankKey(b) - rankKey(a));
  const [lo, hi] = AXIS[race.mode];
  const pos = (x) => Math.min(100, Math.max(0, ((x - lo) / (hi - lo)) * 100));
  const maxBar = race.mode === 'plains' ? 40 : 40;
  ranked.forEach((r, rank) => {
    if (!r.row) return;
    const dq = isDq(r);
    r.row.style.transform = `translateY(${rank * rowH()}px)`;
    r.row.classList.toggle('first', rank === 0 && r.dist > 0.05);
    r.row.classList.toggle('dq', dq);
    r.row.querySelector('.pos').textContent = rank + 1;
    r.row.querySelector('.d').textContent = dq ? 'desclassificado' : `${fmt(r.dist, 2)} m`;
    r.row.querySelector('.bar i').style.width = Math.min(100, (r.dist / maxBar) * 100) + '%';
    if (r.dot) {
      const x = race.mode === 'track' ? r.worldX ?? 0 : r.dist;
      r.dot.style.left = pos(x) + '%';
      r.dot.classList.toggle('dq', dq);
    }
    if (r.tag) r.tag.classList.toggle('dq', dq);
  });
}

const _w = new THREE.Vector3();
/** Centro de massa do bicho em coordenadas do MUNDO (o grupo pode estar girado em yaw: o z local NÃO é o z do mundo). */
function comWorld(r, out) {
  r.group.updateMatrixWorld();
  return r.group.localToWorld(out.copy(r.view.com));
}
const _top = new THREE.Vector3();
/** Altura no MUNDO do ponto mais alto do corpo: a etiqueta se ancora logo acima dele, e não numa altura fixa (M2). */
function topoWorldY(r, com) {
  if (!Number.isFinite(r.view.topY)) return com.y + 0.7;
  return r.group.localToWorld(_top.set(r.view.com.x, r.view.topY, r.view.com.z)).y;
}
const etiquetasEvitar = [document.querySelector('.hud'), document.getElementById('board'), document.getElementById('strip'), document.getElementById('bar')];   // as etiquetas se apagam sob o título, o placar e os controles
function updateTags() {
  const itens = [];
  for (const [i, r] of race.racers.entries()) {
    if (!r.view || !r.posed) continue;
    comWorld(r, _w);
    r.worldX = _w.x; r.worldZ = _w.z;
    if (race.lanes) { followLane(race.lanes, i, _w.z, 0.12); followMark(race.lanes, i, _w.x, _w.z); }   // faixa (até 0,45 m de deriva) e anel sob o bicho
    if (!r.tag) continue;
    _v.copy(_w); _v.y = topoWorldY(r, _w) + 0.25;   // etiqueta logo acima do topo do corpo (M2)
    _v.project(stage.camera);
    const vis = _v.z < 1 && Math.abs(_v.x) < 1.15 && Math.abs(_v.y) < 1.15;
    r.tag.style.display = vis ? '' : 'none';
    if (vis) {
      const dq = r.dqAt !== null && race.t >= r.dqAt - 1e-6;
      r.tag.innerHTML = `<b></b>${shortName(r.c)} ${dq ? '· fora' : `· ${fmt(r.dist, 1)} m`}`;
      itens.push({ el: r.tag, x: ((_v.x + 1) / 2) * stage.width, y: ((1 - _v.y) / 2) * stage.height });
    }
  }
  empilharEtiquetas(itens, { largura: stage.width, evitar: etiquetasEvitar });
}

// ----------------------------------------------------------------------------
// Câmera: "bando" enquadra todos (ou só os N primeiros, até o líder, se o bando abrir demais); "líder" segue só o
// primeiro; "livre" não mexe. O enquadramento (shared/enquadro.js) mede a caixa dos bichos em x E z no espaço da
// câmera e desconta o título, o placar, a régua e a barra de controles. Inspeção 03/12, N2: (a) desclassificados não
// contam; (b) o z de cada bicho é LIMITADO à faixa das raias (± 2,5 m) para o alvo da câmera: na pista a nota é |dx|, e
// um campeão da planície que sai andando de lado (z = −34 m) puxava o z médio para um campo vazio, com o líder fora do quadro.
// ----------------------------------------------------------------------------
const _t = new THREE.Vector3(), _d = new THREE.Vector3();
const grupoCam = { n: Infinity };           // quantos bichos a câmera está enquadrando (histerese)
let janelaCache = { t: -1e9, v: null };     // janela livre da tela, remedida a cada ~0,35 s
function janelaDaTela() {
  const agora = performance.now();
  if (!janelaCache.v || agora - janelaCache.t > 350) {
    const painel = document.querySelector('#overlay .result');
    // com o painel do resultado na tela, a faixa livre é a de cima, entre o título e o painel; no computador o placar fica no canto e não
    // entra na conta (ele só ocupa as pontas da tela, e contá-lo esmagava a janela e mandava a câmera para trás do painel; M1)
    janelaCache = { t: agora, v: janelaLivre(painel && stage.width >= 700 ? [document.querySelector('.hud')] : [document.querySelector('.hud'), $('board')], [$('strip'), $('bar'), painel], stage.height) };
  }
  return janelaCache.v;
}
stage.onResize.push(() => { janelaCache.v = null; posicionarResultado(); });
/** O painel do resultado fica encostado acima da régua e da barra (e conta como "de baixo" na janela livre): a câmera
 *  enquadra os bichos entre o placar e o painel, e o líder não fica escondido atrás dele (inspeção 04/12, M1). */
function posicionarResultado() {
  $('overlay').style.setProperty('--res-b', alturaAteTopo([$('strip'), $('bar')]) + 'px');
  janelaCache.v = null;
}
function updateCamera(snap = false, dt = 1 / 60) {
  if (race.cam === 'livre' || !race.racers.length) return;
  const posed = race.racers.filter((r) => r.view && r.posed);
  if (!posed.length) return;
  const vivos = posed.filter((r) => !(r.dqAt !== null && race.t >= r.dqAt - 1e-6));
  const grupo = (vivos.length ? vivos : posed).sort((a, b) => rankKey(b) - rankKey(a));
  const zs = race.lanes?.zs ?? [0];
  const zMin = Math.min(...zs) - 2.5, zMax = Math.max(...zs) + 2.5;
  const ranque = grupo.map((r) => ({ x: r.worldX ?? 0, z: Math.max(zMin, Math.min(zMax, r.worldZ ?? 0)) }));
  const narrow = stage.width < 700;
  const janela = janelaDaTela();
  const op = { piso: narrow ? 8 : 6.5, folgaX: narrow ? 0.9 : 0.8, seguroX: narrow ? 0.9 : 0.86 };
  const alvoCam = stage.controls.target;
  const calc = (g) => enquadrar(stage.camera, alvoCam, g, janela, op);
  // modo "líder": só o primeiro; "bando": o maior grupo que cabe (todos, os 2 primeiros ou o líder)
  const fr = race.cam === 'lider' ? { ...calc(ranque.slice(0, 1)), n: 1 } : escolherGrupo(ranque, calc, narrow ? 26 : 40, grupoCam);
  const wantDist = fr.dist;
  _t.set(fr.x, 0.4, fr.z);
  const k = snap ? 1 : 1 - Math.exp(-dt * 3.5);   // suavização exponencial: o mesmo ritmo em qualquer taxa de quadros
  const delta = _t.sub(stage.controls.target).multiplyScalar(k);
  stage.controls.target.add(delta);
  stage.camera.position.add(delta);
  // Distância: aproxima-se da desejada ao longo da direção atual da câmera (o usuário ainda pode orbitar).
  _d.copy(stage.camera.position).sub(stage.controls.target);
  const cur = _d.length();
  _d.setLength(cur + (wantDist - cur) * (snap ? 1 : 1 - Math.exp(-dt * 2.5)));
  stage.camera.position.copy(stage.controls.target).add(_d);
  if (!snap) stage.easeBack(dt);
  stage.focus(stage.controls.target.x, stage.controls.target.z);
}

// ----------------------------------------------------------------------------
// Laço de animação
// ----------------------------------------------------------------------------
const clock = new THREE.Clock();
/** Põe o bicho na pose do instante atual; false (e nada desenhado) se ainda não chegou nenhum quadro da simulação. */
function poseAt(r) {
  if (!r.client.positionsAt(race.t, r.view.raw)) return false;
  r.view.refresh(race.t);
  if (!r.posed) { r.posed = true; r.group.visible = true; }
  return true;
}
let photoFrames = Infinity;
function tick() {
  requestAnimationFrame(tick);
  const dt = Math.min(clock.getDelta(), 0.05);

  if (race.state === 'prep') {
    if (race.racers.length && allReady() && !PHOTO) beginCountdown();
    if (PHOTO && race.racers.length && race.racers.every((r) => r.client.done || r.client.error)) beginCountdown();
    if (performance.now() - race.prepStart > 400) renderPrepThrottled();
  }
  if (race.state === 'run' && race.playing) {
    // Quanto da simulação existe? Se o mais lento ainda não chegou ao instante desejado, a prova espera (e avisa).
    const avail = Math.min(...race.racers.map((r) => (r.client.done || r.client.error ? Infinity : r.client.simTime)));
    const want = race.t + dt * race.speed;
    race.stalled = want > avail;
    race.t = Math.min(want, avail, race.duration);
    race.dirty = true;
    if (race.t >= race.duration - 1e-9) finishRace();
  }
  if (PHOTO && race.state === 'run' && !race._photoSet) {
    race._photoSet = true; race.t = Math.min(Number(P.get('t')), race.duration); race.playing = false; race.dirty = true;
    $('overlay').innerHTML = ''; photoFrames = 6;
    for (const r of race.racers) { if (poseAt(r)) r.dist = racerDist(r); }
    updateTags(); updateCamera(true); updateTags();
    setPlayLabel();
  }

  if (race.dirty) {
    for (const r of race.racers) {
      if (!r.view) continue;
      if (poseAt(r)) r.dist = racerDist(r);
    }
    race.dirty = false;
    updateHud();
    updateStall();
  }
  syncBar();
  updateTags();
  if (race.state === 'run' || race.state === 'done' || race.state === 'count') updateCamera(false, dt);
  else if (race.racers.length) stage.focus(stage.controls.target.x, 0);
  if (photoFrames > 0 || !PHOTO) { stage.render(); photoFrames--; }
  if (PHOTO && photoFrames === 0) window.__photoReady = true;
}
let _lastPrep = 0;
function renderPrepThrottled() {
  const n = performance.now();
  if (n - _lastPrep > 250) { _lastPrep = n; renderPrep(); }
}
function updateStall() {
  let el = document.querySelector('.stall');
  if (race.stalled && race.state === 'run') {
    if (!el) { el = document.createElement('div'); el.className = 'stall'; document.body.appendChild(el); }
    el.textContent = 'aguardando a simulação do mais lento…';
  } else if (el) el.remove();
}

// ----------------------------------------------------------------------------
// Fim da prova: placar final, comparado com a nota gravada
// ----------------------------------------------------------------------------
function finishRace() {
  if (race.state === 'done') return;
  race.state = 'done';
  setPlayLabel();
  const res = race.racers.map((r) => {
    const rs = r.client.result;
    const ok = rs?.valid;
    const nota = ok ? rs.fitness : null;
    return { r, nota, reason: rs?.reason };
  }).sort((a, b) => (b.nota ?? -1) - (a.nota ?? -1));
  const sameRace = race.mode === 'plains' && Math.abs(race.duration - 20) < 1e-9;
  const rows = res.map((x, i) => {
    const gravada = x.r.c.nota_n0;
    let cmp = '<td class="n muted">—</td>';
    if (sameRace && gravada != null && x.nota != null) {
      cmp = Math.abs(x.nota - gravada) < 1e-4 ? `<td class="n ok">${fmt(gravada, 3)} ✓</td>` : `<td class="n bad">${fmt(gravada, 3)} ≠</td>`;
    }
    const nota = x.nota != null ? `${fmt(x.nota, 3)} m` : `<span class="bad">desclassificado</span>`;
    return `<tr><td>${i + 1}º</td><td><span class="dot" style="--c:${x.r.color}"></span>${shortName(x.r.c)}</td><td class="n">${nota}</td>${cmp}</tr>`;
  }).join('');
  $('overlay').innerHTML = `<div class="box glass result"><h3>${res[0]?.nota != null ? shortName(res[0].r.c) + ' venceu' : 'Fim da prova'}</h3>
    <div class="sub">${race.mode === 'track' ? `Pista ${race.seed}, nota = |dx|.` : 'Planície, 20 s, nota = distância total.'}
    ${sameRace ? 'A coluna "gravada" é a nota da reavaliação na CPU (S2-f, n0): o navegador (WebAssembly) deve reproduzi-la exatamente.' : 'Esta prova NÃO é a da evolução, então não há nota gravada para comparar.'}</div>
    <table><tr><th></th><th>bicho</th><th style="text-align:right">nota (navegador)</th><th style="text-align:right">gravada</th></tr>${rows}</table>
    <div class="actions"><button class="btn" id="r-again">↻ Rever</button><button class="btn" id="r-close">Fechar</button><button class="btn primary" id="r-new">Nova prova</button></div></div>`;
  posicionarResultado();
  $('r-again').onclick = replay;
  $('r-close').onclick = () => ($('overlay').innerHTML = '');
  $('r-new').onclick = () => { $('overlay').innerHTML = ''; $('picker').classList.remove('hidden'); };
}

function replay() {
  // Só depois da largada (em 'prep' os bichos ainda não foram girados nem simulados; em 'count' já há contagem em curso).
  if (!race.racers.length || (race.state !== 'run' && race.state !== 'done')) return;
  $('overlay').innerHTML = '';
  race.t = 0; race.state = 'run'; race.playing = true; race.dirty = true;
  for (const r of race.racers) r.dist = 0;
  setPlayLabel();
}
/** Pausa e "Rever" só valem com a prova de pé (largada feita); durante o preparo e a contagem ficam desligados. */
function syncBar() {
  const live = race.state === 'run' || race.state === 'done';
  $('b-play').disabled = !live;
  $('b-replay').disabled = !live;
  $('b-play').classList.toggle('hidden', race.state === 'done');   // no fim, "Rever" já repete a prova: dois botões iguais confundiam (N8)
}
/** A régua de posição fica logo acima da barra de controles, qualquer que seja a altura dela (no celular a barra tem 3 linhas e cobria a régua; N5). */
function posicionarRegua() { $('strip').style.bottom = `${$('bar').offsetHeight + 18 + 10}px`; }
new ResizeObserver(posicionarRegua).observe($('bar'));
posicionarRegua();
/** Rótulo do botão de pausa: "Pausar" correndo, "Tocar" parado, "Rever" depois do fim. */
function setPlayLabel() {
  $('b-play').textContent = race.state === 'done' ? '▶︎ Tocar' : race.playing ? '❚❚ Pausar' : '▶︎ Tocar';
}

// ----------------------------------------------------------------------------
// Controles
// ----------------------------------------------------------------------------
$('b-pick').onclick = () => $('picker').classList.toggle('hidden');
$('b-go').onclick = () => { $('picker').classList.add('hidden'); startRace(selection().length ? selection() : PRESETS.melhores.fn(champs)); };
$('b-play').onclick = () => {
  if (race.state === 'done') { replay(); return; }
  if (race.state !== 'run') return;
  race.playing = !race.playing;
  setPlayLabel();
};
$('b-replay').onclick = replay;
$('speed').onchange = () => (race.speed = Number($('speed').value));
if (P.get('vel')) $('speed').value = P.get('vel');   // ?vel=0.5|1|2|4
$('cam').value = race.cam;
$('cam').onchange = () => (race.cam = $('cam').value);
$('course').onchange = () => { $('seed').classList.toggle('hidden', $('course').value !== 'track'); };
$('course').value = Number(P.get('pista') ?? 0) > 0 ? 'track' : 'plains';
if (Number(P.get('pista') ?? 0) > 0) $('seed').value = P.get('pista');
$('seed').classList.toggle('hidden', $('course').value !== 'track');

window.__corrida = { race, stage, snapCamera: () => { for (let k = 0; k < 4; k++) { updateTags(); updateCamera(true); } } };  // para depuração no console (e para os testes de captura: a câmera vai direto ao quadro final)

// ----------------------------------------------------------------------------
// Início
// ----------------------------------------------------------------------------
(async function init() {
  $('strip').classList.add('hidden');  // a faixa de posição só aparece com uma prova em curso
  champs = await loadData();
  buildPicker();
  let keys;
  if (P.get('bichos')) keys = P.get('bichos').split(',');
  else if (P.get('preset') && PRESETS[P.get('preset')]) keys = PRESETS[P.get('preset')].fn(champs);
  else keys = PRESETS.melhores.fn(champs);
  setSelection(keys);
  if (P.get('preset') === 'terreno' && !P.has('pista') && suggestedSeed) { $('course').value = 'track'; $('seed').value = suggestedSeed; $('seed').classList.remove('hidden'); }
  $('title').textContent = `${champs.length} campeões prontos`;
  $('subtitle').textContent = 'Escolha os bichos ou largue com os 6 melhores.';
  requestAnimationFrame(tick);
  if (P.get('auto') !== '0') startRace(keys);
  else $('picker').classList.remove('hidden');
})();
