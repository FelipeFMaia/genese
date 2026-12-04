// =============================================================================
// duelo.js — "Escolha seu competidor": cartas de bichos, corrida AO VIVO (WASM) de 2 a 4 deles e revanche
// -----------------------------------------------------------------------------
// Fluxo:
//   1. carrega data/cartas.json (texto das cartas, editorial) e, DELE, a lista de arquivos de campeões (campeoes.json,
//      campeoes_terreno.json, campeoes_cerebro.json, ...). Uma carta cujo arquivo ou chave não existe é ignorada em
//      silêncio: assim os bichos de rodadas futuras (CFB, natureza, ...) entram só acrescentando o arquivo de dados e
//      uma linha em cartas.json, sem código novo;
//   2. cada carta ganha um retrato feito no próprio navegador (uma simulação curta de 0,6 s para pôr o corpo em
//      repouso e um renderer fora da tela: shared/miniatura.js). A carta NÃO mostra nota nem distância;
//   3. o público escolhe 2 a 4 cartas e a pista; cada bicho é simulado AGORA por um Web Worker (shared/sim_client.js, o
//      mesmo núcleo C++ em WebAssembly da evolução) e a prova larga quando todos já simularam o bastante para correr
//      sem engasgar (como na corrida de fantasmas);
//   4. contagem regressiva, câmera seguindo o líder, placar ao vivo, resultado e revanche.
//
// Regras da prova (declaradas na tela):
//   - Planície: cada bicho usa a regra de velocidade da rodada que o gerou, então a nota é a mesma da evolução (20 s).
//     O chão é igual em todas as direções: cada bicho é girado na tela para correr para a direita.
//   - Obstáculos: a pista calibrada ESPELHADA (obstáculos dos dois lados da largada; nota = |dx|), com o detector de
//     velocidade V2 para TODOS (é a regra calibrada para a pista; os bichos da planície foram evoluídos com a antiga,
//     mas a V2 só é mais permissiva com picos de velocidade que não movem o corpo).
// =============================================================================
import * as THREE from 'three';
import { createStage } from '../shared/kit.js';
import { CreatureView } from '../shared/creature_view.js';
import { buildWideTrack, flatTerrain, disposeLanes, followLane, followMark } from '../shared/terrain_view.js';
import { empilharEtiquetas } from '../shared/etiquetas.js';
import { enquadrar, escolherGrupo, janelaLivre, alturaAteTopo } from '../shared/enquadro.js';
import { SimClient } from '../shared/sim_client.js';
import { Miniaturas } from '../shared/miniatura.js';
import { mountNav } from '../shared/nav.js';

mountNav('duelo', '../');

const P = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const fmt = (x, d = 2) => x.toFixed(d).replace('.', ',');
const LANE_COLORS = ['#7cf3e1', '#ffd166', '#ff5f6d', '#8aa4ff'];
const MAX_RACERS = 4;
const LANE_SPACING = 1.75, LANE_WIDTH = 1.5;
const VIDEO = P.has('video');           // modo gravação: nada anda sozinho (window.__duelo.seek(t))
const DEFAULT_TRACK_SEED = 5;           // a pista sugerida do terreno (escolha editorial, ver analysis/varrer_pistas.mjs)

// ----------------------------------------------------------------------------
// Palco
// ----------------------------------------------------------------------------
const stage = createStage($('stage'), { shadowHalf: 13, fogNear: 26, fogFar: 80, preserve: VIDEO });
stage.gridUniforms.uReach.value = 4.0;
stage.key.shadow.camera.far = 40;
stage.key.shadow.mapSize.set(2048, 2048);
stage.camera.position.set(-2.5, 7, 8);
stage.controls.target.set(0, 0.4, 0);
stage.guardOrbit(new THREE.Vector3(-2.5, 7, 8));   // órbita limitada e retorno à vista padrão (inspeção 03/12, I5)
const topMat = stage.groundMat;
// Fundo escuro (fundo dos buracos da pista). Na PLANÍCIE o chão do palco é a grade contínua (groundMat), sem laje nem borda.
const darkMat = new THREE.MeshStandardMaterial({ color: '#04060c', roughness: 1.0, metalness: 0 });
const sideMat = new THREE.MeshStandardMaterial({ color: '#2a3350', roughness: 0.8, metalness: 0.05 });

// ----------------------------------------------------------------------------
// Dados: cartas (texto) + bichos (genomas)
// ----------------------------------------------------------------------------
let cartas = [];           // [{chave, nome, apelido, descricao, grupo, bicho}]
let trackSeed = Number(P.get('pista')) > 0 ? Number(P.get('pista')) : DEFAULT_TRACK_SEED;

async function loadData() {
  const doc = await (await fetch('../data/cartas.json')).json();
  const bichos = new Map();
  for (const f of doc.arquivos) {
    try {
      const r = await fetch(`../data/${f}`);
      if (!r.ok) continue;                       // arquivo de rodada futura ainda não existe: tudo bem
      for (const c of (await r.json()).campeoes) bichos.set(c.chave, c);
    } catch (e) { /* idem */ }
  }
  cartas = doc.cartas.filter((c) => bichos.has(c.chave)).map((c) => ({ ...c, bicho: bichos.get(c.chave) }));
}

/** Rótulos dos "chips" da carta: só o corpo e o treino, nunca o desempenho. */
function chipsOf(c) {
  const b = c.bicho, out = [];
  out.push(`${b.voxels} voxels`);
  if (b.musculos != null && b.voxels) out.push(`${Math.round((100 * b.musculos) / b.voxels)}% músculo`);
  if (b.osso) out.push(`${Math.round((100 * b.osso) / b.voxels)}% osso`);
  out.push(c.treino);
  if (b.avaliacao?.cerebro) out.push('tem cérebro');
  return out;
}

// ----------------------------------------------------------------------------
// Tela de escolha
// ----------------------------------------------------------------------------
const chosen = [];   // chaves, na ordem em que foram escolhidas (a ordem define a cor da raia)

function buildCards() {
  const box = $('cartas');
  box.innerHTML = '';
  for (const c of cartas) {
    const el = document.createElement('div');
    el.className = 'carta';
    el.dataset.chave = c.chave;
    el.innerHTML = `<div class="num"></div><div class="im"><div class="sp"></div></div>` +
      `<h3>${c.nome}</h3><div class="apelido">${c.apelido ?? ''}</div><p>${c.descricao}</p>` +
      `<div class="chips">${chipsOf(c).map((t) => `<span class="chip">${t}</span>`).join('')}</div>`;
    el.onclick = () => toggle(c.chave);
    box.appendChild(el);
  }
}

function toggle(chave) {
  const i = chosen.indexOf(chave);
  if (i >= 0) chosen.splice(i, 1);
  else if (chosen.length < MAX_RACERS) chosen.push(chave);
  else { chosen.shift(); chosen.push(chave); }   // já são 4: o mais antigo sai
  refreshSelection();
}

function refreshSelection() {
  document.querySelectorAll('.carta').forEach((el) => {
    const k = chosen.indexOf(el.dataset.chave);
    el.classList.toggle('on', k >= 0);
    if (k >= 0) { el.style.setProperty('--c', LANE_COLORS[k]); el.querySelector('.num').textContent = k + 1; }
  });
  const n = chosen.length;
  $('sel-txt').innerHTML = n === 0 ? 'nenhum bicho escolhido'
    : `<b>${n}</b> ${n === 1 ? 'escolhido' : 'escolhidos'}: ${chosen.map((k) => cartas.find((c) => c.chave === k).nome).join(' × ')}`;
  $('b-go').disabled = n < 2;
}

/** Retratos: uma simulação de 0,6 s por carta (no máximo 3 ao mesmo tempo) e um renderer pequeno fora da tela. */
async function makePortraits() {
  const mini = new Miniaturas(320);
  let next = 0;
  const worker = async () => {
    while (next < cartas.length) {
      const c = cartas[next++];
      await new Promise((resolve) => {
        const sim = new SimClient({ genome: c.bicho.genoma, resolution: c.bicho.avaliacao.grade, duration: 0.6, speedRule: c.bicho.avaliacao.regra_velocidade }, (ev, cc) => {
          if (ev === 'done' || ev === 'error') {
            if (ev === 'done') {
              const url = mini.retrato(cc.header, cc.frames[cc.frames.length - 1], 0.6);
              const el = document.querySelector(`.carta[data-chave="${c.chave}"] .im`);
              if (el) el.innerHTML = `<img src="${url}" alt="retrato de ${c.nome}">`;
            }
            cc.terminate();
            resolve();
          }
        });
      });
    }
  };
  await Promise.all([worker(), worker(), worker()]);
  mini.dispose();
}

// ----------------------------------------------------------------------------
// Estado da prova
// ----------------------------------------------------------------------------
const race = {
  state: 'pick',        // pick | prep | count | run | done
  t: 0, playing: true, duration: 20, mode: 'plains', seed: DEFAULT_TRACK_SEED,
  racers: [], lanes: null, terrain: null, stalled: false, dirty: true, prepStart: 0,
};

function teardown() {
  for (const r of race.racers) {
    r.client.terminate();
    if (r.group) { stage.scene.remove(r.group); r.view?.dispose(); }
    r.tag?.remove();
  }
  if (race.lanes) { stage.scene.remove(race.lanes.group); disposeLanes(race.lanes); }
  race.racers = []; race.lanes = null; race.terrain = null;
  $('board').innerHTML = ''; $('overlay').innerHTML = ''; $('tags').innerHTML = '';
}

function startRace(keys) {
  teardown();
  race.mode = $('course').value;
  race.seed = trackSeed;
  race.duration = Number(P.get('dur') ?? 20);
  race.t = 0; race.playing = true; race.state = 'prep'; race.stalled = false; race.dirty = true;
  race.prepStart = performance.now();
  document.body.classList.add('em-prova');
  $('escolha').classList.add('hidden');
  $('bar').classList.remove('hidden');
  setPlayLabel();

  keys.forEach((k, i) => {
    const c = cartas.find((x) => x.chave === k);
    const b = c.bicho;
    const spec = {
      genome: b.genoma, resolution: b.avaliacao.grade, duration: race.duration,
      trackSeed: race.mode === 'track' ? race.seed : 0,
      trackSpec: 'calibrada-espelhada',
      speedRule: race.mode === 'track' ? 'v2' : b.avaliacao.regra_velocidade,   // ver o cabeçalho do arquivo
    };
    const r = { c, i, color: LANE_COLORS[i], view: null, group: null, comStart: null, yaw: 0, dist: 0, tag: null, row: null,
                client: null, valid: true, dqAt: null, laneZ: 0, worldX: 0 };
    r.client = new SimClient(spec, (ev) => onSimEvent(r, ev));
    race.racers.push(r);
  });
  buildLaneSet(flatTerrain());
  buildBoard();
  renderPrep();
  $('title').textContent = race.mode === 'track' ? `Obstáculos · pista nº ${race.seed}` : 'Planície · 20 segundos';
  $('subtitle').textContent = race.mode === 'track'
    ? 'Obstáculos dos dois lados da largada: cada bicho escolhe o seu lado. Vale |dx|, a distância em linha reta.'
    : 'Quem chegar mais longe em 20 s, em qualquer direção. Cada bicho foi girado na tela para correr para a direita.';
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
}

function onSimEvent(r, ev) {
  if (ev === 'header') {
    if (race.mode === 'track' && r.client.header.terrain && race.terrain.seed !== r.client.header.terrain.seed) buildLaneSet(r.client.header.terrain);
    r.view = new CreatureView(r.client.header, { levels: 2, jelly: race.racers.length <= 2 });
    r.group = new THREE.Group();
    r.group.position.set(0, 0, r.laneZ);
    r.group.add(r.view.mesh);
    r.group.visible = false;   // só aparece quando a primeira pose chegar (I2: antes, ficava com todos os pontos na origem)
    r.posed = false;
    stage.scene.add(r.group);
    makeTag(r);
    race.dirty = true;
  } else if (ev === 'frames') {
    race.dirty = true;         // chegou quadro novo: se este bicho ainda não tem pose, o próximo applyTime a põe (I2)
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
// Preparo e contagem
// ----------------------------------------------------------------------------
/** O bicho já simulou o bastante para tocar sem engasgar? (5 s para a direção na planície e fôlego para o resto) */
function racerReady(r) {
  const c = r.client;
  if (c.error || c.done) return true;
  if (!c.header || c.simTime < Math.min(5, race.duration)) return false;
  return c.simTime + c.rate() * 0.9 * race.duration >= race.duration;
}
const allReady = () => race.racers.every(racerReady);

function renderPrep() {
  if (race.state !== 'prep') return;
  const rows = race.racers.map((r) => {
    const c = r.client;
    const pct = c.done ? 100 : Math.min(99, (c.simTime / race.duration) * 100);
    const txt = c.error ? 'erro' : c.done ? 'pronto' : `${pct.toFixed(0)}%`;
    return `<div class="sim" style="--c:${r.color}"><i></i><div><div style="font-size:12px;margin-bottom:3px">${r.c.nome}</div><div class="pb"><b style="width:${pct}%"></b></div></div><span>${txt}</span></div>`;
  }).join('');
  $('overlay').innerHTML = `<div class="box glass prep"><h3>Os bichos estão se aquecendo…</h3>
    <p>Cada um está sendo simulado agora, no seu navegador, pelo mesmo código C++ da evolução (WebAssembly). A prova larga quando todos tiverem simulado o bastante para correr sem engasgar.</p>
    ${rows}<div class="actions"><button class="btn" id="go-now">Largar já</button></div></div>`;
  $('go-now').onclick = beginCountdown;
}

function beginCountdown(redo = false) {
  if (race.state !== 'prep' && !(redo === true && race.state === 'done')) return;
  race.state = 'count';
  if (redo !== true) decideYaws();
  if (VIDEO) { race.state = 'run'; race.playing = false; $('overlay').innerHTML = ''; return; }
  let n = 3;
  const tick = () => {
    if (race.state !== 'count') return;
    if (n === 0) {
      race.state = 'run';
      race.t = 0;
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

/** Planície: gira cada bicho (eixo vertical) para a direção do deslocamento nos primeiros ~5 s apontar para +x. */
function decideYaws() {
  for (const r of race.racers) {
    r.yaw = 0;
    const c = r.client;
    if (!c.header || race.mode !== 'plains' || c.frames.length < 3) continue;
    const k0 = Math.round(c.header.settleTime * c.header.fps);
    const kN = Math.min(c.frames.length - 1, Math.round(5 * c.header.fps));
    const a = r.view.computeCom(c.frames[k0], new THREE.Vector3()), b = r.view.computeCom(c.frames[kN], new THREE.Vector3());
    const dx = b.x - a.x, dz = b.z - a.z;
    if (Math.hypot(dx, dz) > 0.3) r.yaw = Math.atan2(dz, dx);
    r.group.rotation.y = r.yaw;
  }
}

// ----------------------------------------------------------------------------
// Placar e etiquetas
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
    row.innerHTML = `<div class="pos">–</div><div class="nm">${r.c.nome}</div><div class="d">0,00 m</div><div class="bar"><i></i></div>`;
    rows.appendChild(row);
    r.row = row;
    row.style.transform = `translateY(${r.i * rowH()}px)`;
  }
}
function makeTag(r) {
  const t = document.createElement('div');
  t.className = 'tag'; t.style.setProperty('--c', r.color);
  t.innerHTML = `<b></b>${r.c.nome}`;
  $('tags').appendChild(t);
  r.tag = t;
}

const _v = new THREE.Vector3();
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
const isDq = (r) => r.dqAt !== null && race.t >= r.dqAt - 1e-6;
const rankKey = (r) => (isDq(r) ? -1 : r.dist);

function updateHud() {
  const ranked = [...race.racers].sort((a, b) => rankKey(b) - rankKey(a));
  ranked.forEach((r, rank) => {
    if (!r.row) return;
    const dq = isDq(r);
    r.row.style.transform = `translateY(${rank * rowH()}px)`;
    r.row.classList.toggle('first', rank === 0 && r.dist > 0.05);
    r.row.classList.toggle('dq', dq);
    r.row.querySelector('.pos').textContent = rank + 1;
    r.row.querySelector('.d').textContent = dq ? 'fora' : `${fmt(r.dist, 2)} m`;
    r.row.querySelector('.bar i').style.width = Math.min(100, (r.dist / 40) * 100) + '%';
    r.tag?.classList.toggle('dq', dq);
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
const etiquetasEvitar = [document.querySelector('.hud'), document.getElementById('board'), document.getElementById('bar')];   // as etiquetas se apagam sob o título, o placar e os controles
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
      r.tag.innerHTML = `<b></b>${r.c.nome} ${isDq(r) ? '· fora' : `· ${fmt(r.dist, 1)} m`}`;
      itens.push({ el: r.tag, x: ((_v.x + 1) / 2) * stage.width, y: ((1 - _v.y) / 2) * stage.height });
    }
  }
  empilharEtiquetas(itens, { largura: stage.width, evitar: etiquetasEvitar });
}

// ----------------------------------------------------------------------------
// Câmera "bando": enquadra TODOS os competidores (ainda na prova) em x E z, com a projeção em perspectiva e descontando
// o que cobre o palco (título e placar no alto, barra embaixo): `shared/enquadro.js`. Só passa a levar menos bichos
// (os N primeiros, até só o líder) quando o bando não cabe mais a uma distância razoável (inspeção 03/12, I4 e N1:
// antes só a abertura em x entrava na conta, e um bicho que derivava de lado saía do quadro).
// ----------------------------------------------------------------------------
const _t = new THREE.Vector3(), _d = new THREE.Vector3();
const MAX_DIST = 46;                         // teto da distância da câmera (m) no computador; no celular, 26
const grupoCam = { n: Infinity };           // quantos bichos a câmera está enquadrando (histerese)
let janelaCache = { t: -1e9, v: null };     // janela livre da tela, remedida a cada ~0,35 s (o layout muda pouco)
function janelaDaTela() {
  const agora = performance.now();
  if (!janelaCache.v || agora - janelaCache.t > 350) {
    const painel = document.querySelector('#overlay .result');
    // com o painel do resultado na tela, a faixa livre é a de cima, entre o título e o painel; no computador o placar fica no canto e não
    // entra na conta (ele só ocupa as pontas da tela, e contá-lo esmagava a janela e mandava a câmera para trás do painel; M1)
    janelaCache = { t: agora, v: janelaLivre(painel && stage.width >= 700 ? [document.querySelector('.hud')] : [document.querySelector('.hud'), $('board')], [$('bar'), painel], stage.height) };
  }
  return janelaCache.v;
}
stage.onResize.push(() => { janelaCache.v = null; posicionarResultado(); });
/** O painel "Resultado" fica encostado acima da barra (e conta como "de baixo" na janela livre): a câmera enquadra os bichos
 *  na faixa entre o placar e o painel, e o vencedor não fica escondido atrás dele (inspeção 04/12, M1). */
function posicionarResultado() {
  $('overlay').style.setProperty('--res-b', alturaAteTopo([$('bar')]) + 'px');
  janelaCache.v = null;
}
function updateCamera(snap = false, dt = 1 / 60) {
  if (!race.racers.length) return;
  const live = race.racers.filter((r) => r.view && r.posed);
  if (!live.length) return;
  // desclassificados não puxam a câmera (ficam parados onde caíram); se todos caíram, enquadra todos
  const vivos = live.filter((r) => !isDq(r));
  const ranque = (vivos.length ? vivos : live).sort((a, b) => rankKey(b) - rankKey(a)).map((r) => ({ x: r.worldX, z: r.worldZ ?? 0 }));
  const narrow = stage.width < 700;
  const janela = janelaDaTela();
  const op = { piso: narrow ? 8 : 6.5, folgaX: narrow ? 0.9 : 0.8, seguroX: narrow ? 0.9 : 0.86 };
  const alvoCam = stage.controls.target;
  const fr = escolherGrupo(ranque, (g) => enquadrar(stage.camera, alvoCam, g, janela, op), narrow ? 26 : MAX_DIST, grupoCam);
  const wantDist = fr.dist;
  _t.set(fr.x, 0.6, fr.z);
  const k = snap ? 1 : 1 - Math.exp(-dt * 3.5);
  const delta = _t.sub(stage.controls.target).multiplyScalar(k);
  stage.controls.target.add(delta);
  stage.camera.position.add(delta);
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
let lastPrepRender = 0;
function applyTime() {
  for (const r of race.racers) {
    if (!r.view) continue;
    if (!r.client.positionsAt(race.t, r.view.raw)) continue;   // ainda sem quadros: não desenha com os pontos zerados
    r.view.refresh(race.t);
    if (!r.posed) { r.posed = true; r.group.visible = true; }
    r.dist = racerDist(r);
  }
  updateHud();
}
function tick() {
  requestAnimationFrame(tick);
  const dt = Math.min(clock.getDelta(), 0.05);
  if (race.state === 'prep' && race.racers.length) {
    if (allReady() && !VIDEO) beginCountdown();
    if (VIDEO && race.racers.every((r) => r.client.done || r.client.error)) beginCountdown();
    if (performance.now() - lastPrepRender > 250) { lastPrepRender = performance.now(); renderPrep(); }
  }
  if (race.state === 'run' && race.playing && !VIDEO) {
    const avail = Math.min(...race.racers.map((r) => (r.client.done || r.client.error ? Infinity : r.client.simTime)));
    const want = race.t + dt;
    race.stalled = want > avail;
    race.t = Math.min(want, avail, race.duration);
    race.dirty = true;
    if (race.t >= race.duration - 1e-9) finishRace();
  }
  if (race.dirty && !VIDEO) { applyTime(); race.dirty = false; updateStall(); }
  syncBar();
  updateTags();
  if (!VIDEO && (race.state === 'run' || race.state === 'done' || race.state === 'count')) updateCamera(false, dt);
  else if (!VIDEO && race.racers.length) stage.focus(stage.controls.target.x, 0);
  if (!VIDEO && race.state !== 'pick') stage.render();   // na tela de escolha o palco está coberto: não gasta a GPU
}
function updateStall() {
  let el = document.querySelector('.stall');
  if (race.stalled && race.state === 'run') {
    if (!el) { el = document.createElement('div'); el.className = 'stall'; document.body.appendChild(el); }
    el.textContent = 'aguardando a simulação do mais lento…';
  } else if (el) el.remove();
}

// ----------------------------------------------------------------------------
// Resultado
// ----------------------------------------------------------------------------
/** Motivo da desclassificação em português (os textos vêm do avaliador C++). */
function motivo(reason = '') {
  if (/invert/i.test(reason)) return 'virou do avesso (voxel invertido)';
  if (/nan|inf/i.test(reason)) return 'a física do bicho explodiu (NaN)';
  if (/explos|veloc|spike/i.test(reason)) return 'ultrapassou o limite de velocidade';
  return reason || 'desclassificado';
}
const PIADAS_ULTIMO = ['chegou em último, mas com dignidade.', 'está treinando a revanche.', 'diz que o chão estava torto.', 'alega problemas de aderência.'];

/** Diferença entre dois resultados em português: centímetros se for menos de 1 m, senão metros. */
const gap = (d) => (d < 1 ? `${fmt(d * 100, 0)} cm` : `${fmt(d, 2)} m`);

function finishRace() {
  if (race.state === 'done') return;
  race.state = 'done';
  setPlayLabel();
  const res = race.racers.map((r) => {
    const rs = r.client.result;
    return { r, nota: rs?.valid ? rs.fitness : null, reason: rs?.reason };
  }).sort((a, b) => (b.nota ?? -1) - (a.nota ?? -1));
  const win = res[0];
  const second = res.find((x, i) => i > 0 && x.nota != null);
  let podio;
  if (win.nota == null) podio = 'Ninguém terminou: todos foram desclassificados. A física venceu.';
  else if (second) podio = `<b>${win.r.c.nome}</b> venceu por <b>${gap(win.nota - second.nota)}</b> sobre ${second.r.c.nome}.`;
  else podio = `<b>${win.r.c.nome}</b> venceu (os outros foram desclassificados).`;
  const rows = res.map((x, i) => {
    const dq = x.nota == null;
    const piada = dq ? `${motivo(x.reason)}` : (i === res.length - 1 && res.length > 2 ? PIADAS_ULTIMO[(x.r.c.nome.length) % PIADAS_ULTIMO.length] : '');
    return `<tr><td>${dq ? '–' : (i + 1) + 'º'}</td><td><span class="dot" style="--c:${x.r.color}"></span><span class="nome-ok">${x.r.c.nome}</span></td>` +
      `<td class="n">${dq ? '<span class="bad">fora</span>' : fmt(x.nota, 2) + ' m'}</td><td class="piada">${piada}</td></tr>`;
  }).join('');
  $('overlay').innerHTML = `<div class="box glass result"><h3>Resultado</h3><div class="podio">${podio}</div>
    <table><tr><th></th><th>bicho</th><th style="text-align:right">${race.mode === 'track' ? '|dx|' : 'distância'}</th><th></th></tr>${rows}</table>
    <div class="legenda">${race.mode === 'track' ? `Pista ${race.seed}.` : 'Planície, 20 s.'} Tudo simulado agora, no seu navegador. O resultado é sempre o mesmo para os mesmos bichos e a mesma pista: o simulador é determinístico, então a revanche mostra a mesma corrida${race.mode === 'track' ? ' (a não ser que você troque a pista)' : ''}.</div>
    <div class="actions"><button class="btn" id="r-close">Fechar</button>${race.mode === 'track' ? '<button class="btn" id="r-other">Revanche em outra pista</button>' : ''}<button class="btn primary" id="r-again">Revanche</button></div></div>`;
  posicionarResultado();
  $('r-close').onclick = () => ($('overlay').innerHTML = '');
  $('r-again').onclick = rematch;
  if ($('r-other')) $('r-other').onclick = () => { trackSeed = race.seed % 20 + 1; startRace(race.racers.map((r) => r.c.chave)); };
}

/** Revanche: os quadros já simulados são tocados de novo (sem simular outra vez), com nova contagem. */
function rematch() {
  // Só vale depois de largar: em 'prep' os bichos ainda nem foram girados nem simulados, e em 'count' já há uma contagem
  // em curso (uma segunda contagem em paralelo bagunçava a largada; inspeção 03/12, I3).
  if (!race.racers.length || (race.state !== 'done' && race.state !== 'run')) return;
  $('overlay').innerHTML = '';
  race.t = 0; race.dirty = true; race.playing = true;
  for (const r of race.racers) r.dist = 0;
  race.state = 'done';
  beginCountdown(true);
  setPlayLabel();
}

/** Rótulo do botão de pausa: "Pausar" correndo, "Tocar" parado, "Rever" depois do fim. (No celular só o ícone.) */
function setPlayLabel() {
  const [ico, txt] = race.state === 'done' ? ['↻', ' Rever'] : race.playing ? ['❚❚', ' Pausar'] : ['▶︎', ' Tocar'];
  $('b-play').innerHTML = `${ico}<span class="txt">${txt}</span>`;
}
/** Revanche e pausa só valem com a prova de pé (largada feita); durante o preparo e a contagem ficam desligados. */
function syncBar() {
  const live = race.state === 'run' || race.state === 'done';
  $('b-rematch').disabled = !live;
  $('b-play').disabled = !live;
  $('b-play').classList.toggle('hidden', race.state === 'done');   // no fim, "Revanche" já repete a prova (e "Rever" era o mesmo botão; N8)
}

function backToPick() {
  teardown();
  race.state = 'pick';
  document.body.classList.remove('em-prova');
  $('escolha').classList.remove('hidden');
  $('bar').classList.add('hidden');
  $('title').textContent = ''; $('subtitle').textContent = '';
}

$('b-go').onclick = () => { if (chosen.length >= 2) startRace(chosen.slice()); };
$('b-sort').onclick = () => {
  const keys = cartas.map((c) => c.chave).sort(() => Math.random() - 0.5);
  chosen.length = 0; chosen.push(keys[0], keys[1]); refreshSelection();
};
$('b-back').onclick = backToPick;
$('b-rematch').onclick = rematch;
$('b-play').onclick = () => {
  if (race.state === 'done') { rematch(); return; }
  race.playing = !race.playing;
  setPlayLabel();
};
$('course').onchange = () => {};
$('course').value = P.get('pista') !== null && Number(P.get('pista')) > 0 ? 'track' : 'plains';

// Para depuração e para o gravador de vídeo (analysis/../docs/videos): mostra o instante t, sem relógio.
window.__duelo = {
  race, stage,
  /** Pronto para filmar? (todos simulados) */
  ready: () => race.racers.length > 0 && race.racers.every((r) => (r.client.done || r.client.error) && r.view),
  /** Mostra o instante t (câmera suavizada em passos de `dt`, para o vídeo ficar igual a uma corrida de verdade). */
  seek(t, dt = 1 / 30) {
    race.t = Math.min(t, race.duration);
    applyTime(); updateTags();
    updateCamera(t <= 0, dt);
    updateTags();
    stage.render();
  },
};

(async function init() {
  await loadData();
  buildCards();
  refreshSelection();
  stage.render();
  makePortraits();
  const want = (P.get('bichos') ?? '').split(',').filter((k) => cartas.some((c) => c.chave === k));
  if (want.length) { chosen.push(...want.slice(0, MAX_RACERS)); refreshSelection(); }
  if (P.get('auto') === '1' && chosen.length >= (P.has('solo') ? 1 : 2)) startRace(chosen.slice());   // ?solo=1: um bicho só (vídeo do recordista)
  requestAnimationFrame(tick);
})();
