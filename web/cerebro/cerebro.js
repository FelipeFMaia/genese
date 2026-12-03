// =============================================================================
// cerebro.js — Página "Cérebro": um bicho com cérebro andando ao vivo, com a visão à mostra e botões de lesão
// -----------------------------------------------------------------------------
// O que a página mostra (tudo vem do núcleo C++ em WebAssembly, o mesmo da evolução):
//   - "o que ele vê": a faixa de visão do cérebro (61 amostras de 5 cm do relevo à frente e atrás do centro de massa; valor =
//     altura relativa ÷ 0,3 m, em [−1, 1]) desenhada no chão (pontos) e, ampliada, no painel (azul = mais baixo, laranja = mais alto);
//   - o músculo acendendo pela contração EFETIVA (seno + δ, a mesma conta do simulador) e em ciano quando o cérebro desvia o ritmo;
//   - a atividade do cérebro (|δ| médio) e a velocidade do bicho, com as fases "ligado / desligado / olhos tapados" marcadas;
//   - dois botões de LESÃO AO VIVO, as mesmas do experimento (wasm/live.cpp, setLesion): "desligar o cérebro" (δ = 0: o bicho vira o
//     seu irmão cego, que anda só pelo ritmo) e "tapar os olhos" (a visão recebe a faixa de uma pista plana).
//
// A simulação roda num worker COM FREIO (cerebro_worker.js): só avança até um pouco à frente do instante exibido, para a lesão
// aparecer na tela logo depois do clique. Se a máquina for lenta, a exibição entra em "câmera lenta" (espera a simulação).
// Modo gravação (?video=1): window.__cerebro.advance(dt) avança a simulação em passos fixos e desenha, para gravar vídeos
// quadro a quadro (docs/videos/gravar.mjs).
// =============================================================================
import * as THREE from 'three';
import { createStage } from '../shared/kit.js';
import { CreatureView } from '../shared/creature_view.js';
import { buildLanes, flatTerrain, disposeLanes, followLane } from '../shared/terrain_view.js';
import { mountNav } from '../shared/nav.js';

mountNav('cerebro', '../');

const P = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const fmt = (x, d = 2) => x.toFixed(d).replace('.', ',');
const VIDEO = P.has('video');
const DURATION = 40;                 // s simulados por "largada"; depois reinicia sozinho (mantendo as lesões)
const LEAD = VIDEO ? 0.25 : 0.6;     // folga entre o instante exibido e o simulado [s]
const BIT_EYES = 1, BIT_BRAIN = 8;   // máscaras de lesão (wasm/live.cpp)

// ----------------------------------------------------------------------------
// Palco
// ----------------------------------------------------------------------------
const stage = createStage($('stage'), { shadowHalf: 9, fogNear: 14, fogFar: 60, preserve: VIDEO });
stage.gridUniforms.uReach.value = 2.5;
stage.key.shadow.camera.far = 40;
stage.camera.position.set(-1.5, 2.3, 4.6);
stage.controls.target.set(0, 0.4, 0);
const topMat = stage.groundMat;
stage.ground.material = new THREE.MeshStandardMaterial({ color: '#04060c', roughness: 1.0, metalness: 0 });
const sideMat = new THREE.MeshStandardMaterial({ color: '#2a3350', roughness: 0.8, metalness: 0.05 });

// ----------------------------------------------------------------------------
// Estado
// ----------------------------------------------------------------------------
let bichos = [];                        // bichos com cérebro (campeoes_cerebro.json)
const S = {
  worker: null, header: null, view: null, group: null, lanes: null, vision: null,
  times: [], frames: [], brains: [], simTime: 0, done: false, result: null,
  t: 0, mask: Number(P.get('lesao') ?? 0), comStart: null, ended: 0, restarting: false,
  history: [],              // amostras para o gráfico de velocidade: {t, v, mask}
  maskEvents: [[0, Number(P.get('lesao') ?? 0)]],   // [instante simulado, máscara] a partir do qual a máscara vale
  rateSamples: [],
};

async function loadBichos() {
  const d = await (await fetch('../data/campeoes_cerebro.json')).json();
  bichos = d.campeoes.filter((c) => c.avaliacao?.cerebro);
  const nomes = { CF_cerebro_s12_id10161: 'Pequeno Cérebro (224 voxels)', CF_cerebro_s13_id9827: 'Cabeçudo (499 voxels)', CF_cerebro_s14_id10144: 'Vizinho do Cabeçudo (500 voxels)' };
  $('who').innerHTML = bichos.map((b) => `<option value="${b.chave}">${nomes[b.chave] ?? b.chave}</option>`).join('');
  const k = P.get('bicho');
  if (k && bichos.some((b) => b.chave === k)) $('who').value = k;
  else $('who').value = bichos.find((b) => b.chave === 'CF_cerebro_s12_id10161')?.chave ?? bichos[0].chave;   // o de 224 voxels: roda mais leve
}

// ----------------------------------------------------------------------------
// Simulação (worker com freio)
// ----------------------------------------------------------------------------
function teardown() {
  if (S.worker) { S.worker.terminate(); S.worker = null; }
  if (S.group) { stage.scene.remove(S.group); S.view?.dispose(); S.group = null; S.view = null; }
  if (S.lanes) { stage.scene.remove(S.lanes.group); disposeLanes(S.lanes); S.lanes = null; }
  if (S.vision) { stage.scene.remove(S.vision); S.vision.geometry.dispose(); S.vision.material.dispose(); S.vision = null; }
}

function startRun(keepMask = true) {
  teardown();
  Object.assign(S, { times: [], frames: [], brains: [], simTime: 0, done: false, result: null, t: 0, comStart: null, ended: 0, restarting: false, header: null });
  S.history = [];
  if (!keepMask) S.mask = 0;
  S.maskEvents = [[0, S.mask]];
  syncButtons();
  const b = bichos.find((x) => x.chave === $('who').value);
  const seed = Number($('course').value);
  buildLaneSet(flatTerrain(), seed > 0);
  const w = new Worker(new URL('./cerebro_worker.js', import.meta.url), { type: 'module' });
  S.worker = w;
  w.onmessage = (e) => onWorker(e.data);
  w.onerror = (e) => showMsg('erro no worker: ' + (e.message || ''));
  w.postMessage({ type: 'init', source: JSON.stringify(b.genoma), resolution: b.avaliacao.grade, duration: DURATION, trackSeed: seed,
    trackSpec: 'calibrada-espelhada', speedRule: b.avaliacao.regra_velocidade, lesion: S.mask });
  showMsg('carregando o bicho…');
}

function buildLaneSet(terrain, track) {
  if (S.lanes) { stage.scene.remove(S.lanes.group); disposeLanes(S.lanes); }
  const bottom = track ? -1.0 : -0.3;
  S.lanes = buildLanes(terrain, 1, { laneWidth: 3.2, spacing: 3, topMat, sideMat, bottom });
  stage.scene.add(S.lanes.group);
  stage.ground.position.y = bottom;
}

function onWorker(m) {
  if (m.type === 'header') {
    S.header = m.header;
    if (m.header.terrain) buildLaneSet(m.header.terrain, true);
    S.view = new CreatureView(m.header, { levels: 2, jelly: true });
    S.group = new THREE.Group();
    S.group.add(S.view.mesh);
    stage.scene.add(S.group);
    buildVision();
    showMsg('');
  } else if (m.type === 'frames') {
    for (let i = 0; i < m.times.length; i++) { S.times.push(m.times[i]); S.frames.push(m.frames[i]); S.brains.push(m.brain[i]); }
    S.simTime = S.times[S.times.length - 1];
    const now = performance.now();
    S.rateSamples.push([now, S.simTime]);
    while (S.rateSamples.length > 2 && now - S.rateSamples[0][0] > 3000) S.rateSamples.shift();
  } else if (m.type === 'done') {
    S.done = true; S.result = m.result;
  } else if (m.type === 'error') {
    showMsg('erro: ' + m.message);
  }
}

function showMsg(t) { const el = $('msg'); el.textContent = t; el.classList.toggle('hidden', !t); }

/** Mensagem de lesão: vale a partir do próximo quadro simulado; o instante é guardado para colorir o gráfico. */
function setMask(mask) {
  S.mask = mask;
  S.maskEvents.push([S.simTime, mask]);
  S.worker?.postMessage({ type: 'lesion', mask });
  syncButtons();
}
const maskAt = (t) => { let m = S.maskEvents[0][1]; for (const [ts, mk] of S.maskEvents) if (ts <= t) m = mk; return m; };

function syncButtons() {
  const off = (S.mask & BIT_BRAIN) !== 0, blind = (S.mask & BIT_EYES) !== 0;
  $('b-brain').textContent = off ? 'Ligar o cérebro' : 'Desligar o cérebro';
  $('b-brain').classList.toggle('off', off);
  $('b-eyes').textContent = blind ? 'Abrir os olhos' : 'Tapar os olhos';
  $('b-eyes').classList.toggle('blind', blind);
  $('vis-state').textContent = blind ? 'olhos tapados' : 'olhos abertos';
}

// ----------------------------------------------------------------------------
// Quadros: interpolação e leitura do estado do cérebro
// ----------------------------------------------------------------------------
function frameIndex(t) { return Math.max(0, Math.min(S.times.length - 1, Math.round(t * 30))); }
function positionsAt(t, out) {
  const n = S.times.length;
  if (!n) return false;
  if (n === 1 || t <= 0) { out.set(S.frames[0]); return true; }
  const k = Math.max(0, Math.min(Math.floor(t * 30), n - 2));
  const a = S.frames[k], b = S.frames[k + 1];
  const u = Math.min(Math.max((t - S.times[k]) / (S.times[k + 1] - S.times[k]), 0), 1);
  for (let i = 0; i < out.length; i++) out[i] = a[i] + (b[i] - a[i]) * u;
  return true;
}

// ----------------------------------------------------------------------------
// A faixa de visão no chão (pontos) e no painel
// ----------------------------------------------------------------------------
function buildVision() {
  const n = 61;
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
  g.setAttribute('color', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
  S.vision = new THREE.Points(g, new THREE.PointsMaterial({ size: 0.05, vertexColors: true, sizeAttenuation: true, depthWrite: false }));
  S.vision.frustumCulled = false;
  stage.scene.add(S.vision);
}
/** Cor de uma amostra: cinza = plano; laranja = mais alto (cerca, degrau); azul = mais baixo (buraco). */
function visColor(v) {
  const a = Math.min(1, Math.abs(v));
  return v > 0 ? [0.55 + 0.45 * a, 0.55 - 0.1 * a, 0.6 - 0.5 * a] : [0.55 - 0.4 * a, 0.55 + 0.1 * a, 0.6 + 0.4 * a];
}
function updateVision3D(b) {
  if (!S.vision || !b) return;
  const [fx, fz, cmx, , cmz, ground, step, nS] = b;
  const pos = S.vision.geometry.attributes.position.array, col = S.vision.geometry.attributes.color.array;
  for (let j = 0; j < nS; j++) {
    const v = b[8 + j], o = (j - (nS - 1) / 2) * step;
    pos[j * 3] = cmx + fx * o; pos[j * 3 + 1] = Math.max(0, ground + v * 0.3) + 0.012; pos[j * 3 + 2] = cmz + fz * o;
    const c = visColor(v);
    col[j * 3] = c[0]; col[j * 3 + 1] = c[1]; col[j * 3 + 2] = c[2];
  }
  S.vision.geometry.attributes.position.needsUpdate = true;
  S.vision.geometry.attributes.color.needsUpdate = true;
}

const visCv = $('vis'), visCtx = visCv.getContext('2d');
function drawVision(b) {
  const W = visCv.width, H = visCv.height, g = visCtx;
  g.clearRect(0, 0, W, H);
  const mid = H / 2;
  g.strokeStyle = 'rgba(255,255,255,0.14)'; g.setLineDash([4, 4]); g.beginPath(); g.moveTo(0, mid); g.lineTo(W, mid); g.stroke(); g.setLineDash([]);
  if (!b) return;
  const nS = b[7], dx = W / nS, blind = (S.mask & BIT_EYES) !== 0;
  for (let j = 0; j < nS; j++) {
    const v = b[8 + j], c = visColor(v);
    g.fillStyle = `rgb(${Math.round(c[0] * 255)},${Math.round(c[1] * 255)},${Math.round(c[2] * 255)})`;
    const h = v * (H * 0.42);
    g.fillRect(j * dx, h >= 0 ? mid - h : mid, Math.ceil(dx) - 1, Math.max(Math.abs(h), 2));
  }
  // o bicho: um marcador no centro, apontando para a frente (direita)
  g.fillStyle = '#7cf3e1'; g.beginPath(); g.moveTo(W / 2, 6); g.lineTo(W / 2 + 7, 14); g.lineTo(W / 2 - 7, 14); g.closePath(); g.fill();
  g.strokeStyle = 'rgba(124,243,225,0.5)'; g.beginPath(); g.moveTo(W / 2, 14); g.lineTo(W / 2, H); g.stroke();
  g.fillStyle = 'rgba(255,255,255,0.55)'; g.font = '600 11px Inter, sans-serif'; g.textAlign = 'center';
  g.fillText(blind ? 'vê só pista plana (olhos tapados)' : '1,5 m de cada lado', W / 2, H - 6);
}

const spdCv = $('spd'), spdCtx = spdCv.getContext('2d');
function drawSpeed() {
  const W = spdCv.width, H = spdCv.height, g = spdCtx;
  g.clearRect(0, 0, W, H);
  const hist = S.history;
  if (hist.length < 2) return;
  const tEnd = hist[hist.length - 1].t, tStart = Math.max(0, tEnd - 30);
  const vmax = Math.max(0.6, ...hist.map((h) => h.v)) * 1.1;
  const px = (t) => ((t - tStart) / 30) * W, py = (v) => H - 4 - (v / vmax) * (H - 10);
  const color = (m) => ((m & BIT_BRAIN) ? '#ff5f6d' : (m & BIT_EYES) ? '#ffd166' : '#7cf3e1');
  for (let i = 1; i < hist.length; i++) {
    const a = hist[i - 1], b = hist[i];
    if (b.t < tStart) continue;
    g.strokeStyle = color(b.mask); g.lineWidth = 2.2;
    g.beginPath(); g.moveTo(px(a.t), py(a.v)); g.lineTo(px(b.t), py(b.v)); g.stroke();
  }
  g.fillStyle = 'rgba(255,255,255,0.45)'; g.font = '500 10px "JetBrains Mono", monospace'; g.textAlign = 'left';
  g.fillText(`${fmt(vmax / 1.1, 1)} m/s`, 4, 11);
}

// ----------------------------------------------------------------------------
// Quadro a quadro
// ----------------------------------------------------------------------------
const _com = new THREE.Vector3();
let lastHist = -1;
/** Desenha o instante S.t (posições, pele, faixa de visão, painéis, câmera). */
function render(dt) {
  const v = S.view;
  if (!v || !S.times.length) { stage.render(); return; }
  positionsAt(S.t, v.raw);
  const b = S.brains[frameIndex(S.t)];
  v.refresh(S.t, b);
  const com = v.com;
  S.group.position.set(0, 0, 0);
  if (!S.comStart && S.t >= S.header.settleTime) S.comStart = com.clone();

  updateVision3D(b);
  drawVision(b);

  // atividade do cérebro: |δ| médio nos voxels de músculo (δ = 0 nos demais)
  let sum = 0, cnt = 0;
  const off = 8 + b[7];
  S.header.voxels.forEach((vx, i) => { if (vx[8] === 3) { sum += Math.abs(b[off + i]); cnt++; } });
  const act = cnt ? sum / cnt : 0;
  $('act').style.width = Math.min(100, act * 100) + '%';
  $('act-txt').textContent = fmt(act, 2);

  // velocidade: deslocamento do centro de massa em janelas de 1 s (uma amostra por ~0,25 s de simulação)
  if (S.t - lastHist >= 0.25 || S.t < lastHist) {
    lastHist = S.t;
    const t0 = Math.max(0, S.t - 1);
    const pa = new Float32Array(v.raw.length);
    positionsAt(t0, pa);
    const a = v.computeCom(pa, new THREE.Vector3());
    const sp = Math.hypot(com.x - a.x, com.z - a.z) / Math.max(S.t - t0, 1e-6);
    if (S.t > S.header.settleTime + 0.5) S.history.push({ t: S.t, v: sp, mask: maskAt(S.t) });
  }
  drawSpeed();
  const recent = S.history.filter((h) => h.t > S.t - 5);
  $('spd-txt').textContent = recent.length ? `${fmt(recent.reduce((s, h) => s + h.v, 0) / recent.length, 2)} m/s (5 s)` : '–';
  $('dist').textContent = S.comStart ? `distância ${fmt(Math.hypot(com.x - S.comStart.x, com.z - S.comStart.z), 2)} m · ${fmt(S.t, 1)} s` : 'assentando…';

  // câmera: segue o bicho (suave) e leva a grade do chão junto
  const k = dt >= 1 ? 1 : 1 - Math.exp(-dt * 3);
  followLane(S.lanes, 0, com.z);  // a raia acompanha a deriva lateral do bicho (o chão da física é infinito em z)
  _com.set(com.x, 0.45, com.z);
  const delta = _com.sub(stage.controls.target).multiplyScalar(k);
  stage.controls.target.add(delta);
  stage.camera.position.add(delta);
  stage.focus(stage.controls.target.x, stage.controls.target.z);
  stage.render();
}

const clock = new THREE.Clock();
function tick() {
  requestAnimationFrame(tick);
  const dt = Math.min(clock.getDelta(), 0.05);
  if (VIDEO) return;
  if (S.worker && S.header) {
    // a exibição anda em tempo real, mas nunca passa do que já foi simulado (câmera lenta se a máquina não der conta)
    const stall = S.t + dt > S.simTime && !S.done;
    if (!stall) S.t = Math.min(S.t + dt, S.simTime);
    S.worker.postMessage({ type: 'target', t: S.t + LEAD });
    $('msg').classList.toggle('hidden', !stall || S.t < 0.3);
    if (stall && S.t >= 0.3) $('msg').textContent = 'simulando em câmera lenta (a máquina não acompanha o tempo real)…';
    const end = S.done && S.t >= S.simTime - 1e-6;
    if (end && !S.restarting) {
      S.restarting = true;
      showMsg(S.result && !S.result.valid ? 'o bicho foi desclassificado (' + S.result.reason + '): reiniciando…' : 'fim da largada: reiniciando…');
      setTimeout(() => startRun(true), 2500);
    }
  }
  render(dt);
}

// ----------------------------------------------------------------------------
// Controles e modo gravação
// ----------------------------------------------------------------------------
$('b-brain').onclick = () => setMask(S.mask ^ BIT_BRAIN);
$('b-eyes').onclick = () => setMask(S.mask ^ BIT_EYES);
$('b-restart').onclick = () => startRun(false);
$('who').onchange = () => startRun(true);
$('course').onchange = () => startRun(true);

const chip = document.createElement('div');
chip.className = 'chip'; chip.id = 'dist'; chip.style.marginTop = '8px'; chip.textContent = 'assentando…';
document.querySelector('.hud').appendChild(chip);

window.__cerebro = {
  S, stage,
  ready: () => !!S.header && S.times.length >= 1,
  setMask,
  /** Modo gravação: avança `dt` s de simulação (esperando o worker), desenha e devolve. */
  async advance(dt = 1 / 30) {
    S.t += dt;
    S.worker.postMessage({ type: 'target', t: S.t + LEAD });
    while (S.simTime < S.t && !S.done) await new Promise((r) => setTimeout(r, 15));
    S.t = Math.min(S.t, S.simTime);
    render(1);
    return S.t;
  },
};

(async function init() {
  await loadBichos();
  const seed = P.get('pista');
  if (seed !== null && [...$('course').options].some((o) => o.value === seed)) $('course').value = seed;
  syncButtons();
  startRun(true);
  requestAnimationFrame(tick);
})();
