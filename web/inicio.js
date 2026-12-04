// =============================================================================
// inicio.js — Abertura: o recordista andando ao vivo + a trilha dos recordistas da evolução
// -----------------------------------------------------------------------------
// 1. Carrega data/trilha_LG_lim_s17.json (os recordistas da rodada LG_lim_s17, da geração 0 à 1.408, do
//    best.jsonl) e data/campeoes.json (para a nota confirmada do campeão final).
// 2. O palco grande simula AO VIVO o bicho escolhido (Web Worker + WebAssembly) e o repete em laço, com um rastro
//    luminoso do caminho e a câmera seguindo (e girando devagar).
// 3. Os "marcos" da trilha viram cartões com um retrato do corpo (miniatura feita no próprio navegador: uma
//    simulação curta de 0,6 s por marco, só para pôr o corpo em repouso). Clicar num cartão põe aquele recordista
//    para correr no palco; "Ver a evolução" percorre todos, do bloco aleatório ao campeão.
//
// Honestidade dos números: o número grande é o que o NAVEGADOR calcula agora (CPU em double, via WASM). No campeão
// final ele é comparado com a nota gravada (n0 da reavaliação S2-f). Nos demais recordistas a nota da evolução
// (GPU, float, uma só avaliação) pode diferir da do navegador (a dinâmica é caótica); o texto mostra as duas.
// =============================================================================
import * as THREE from 'three';
import { Line2 } from 'three/addons/lines/Line2.js';
import { LineMaterial } from 'three/addons/lines/LineMaterial.js';
import { LineGeometry } from 'three/addons/lines/LineGeometry.js';
import { createStage } from './shared/kit.js';
import { CreatureView } from './shared/creature_view.js';
import { SimClient } from './shared/sim_client.js';
import { Miniaturas } from './shared/miniatura.js';
import { mountNav } from './shared/nav.js';

mountNav('inicio', './');
const P = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const fmt = (x, d = 2) => x.toFixed(d).replace('.', ',');
const fmtInt = (n) => String(n).replace(/\B(?=(\d{3})+(?!\d))/g, '.');
const PHOTO = P.has('t');

// ----------------------------------------------------------------------------
// Palco
// ----------------------------------------------------------------------------
const stage = createStage($('stage'), { shadowHalf: 3, fogNear: 7, fogFar: 26, preserve: PHOTO });
stage.controls.autoRotate = true;           // a câmera gira devagar em torno do bicho
stage.controls.autoRotateSpeed = 0.7;
stage.controls.enablePan = false;
const SHIFT = 0.17;                          // fração da largura: desloca o bicho para a direita, abrindo espaço para o texto
function applyViewOffset() {
  const w = stage.width, h = stage.height;
  if (w > 900) stage.camera.setViewOffset(w, h, -w * SHIFT, -h * 0.03, w, h); else stage.camera.clearViewOffset();
}
stage.onResize.push((w, h) => { applyViewOffset(); if (trail) trail.mat.resolution.set(w, h); });
applyViewOffset();
stage.camera.position.set(2.4, 1.9, 3.2);
stage.controls.target.set(0, 0.35, 0);

// Rastro do centro de massa: linha grossa e luminosa logo acima do chão (como no visualizador).
let trail = null;
function makeTrail() {
  if (trail) { stage.scene.remove(trail.line); trail.line.geometry.dispose(); }
  const mat = new LineMaterial({ color: 0x7cf3e1, linewidth: 3, transparent: true, opacity: 0.85, worldUnits: false });
  mat.resolution.set(stage.width, stage.height);
  const line = new Line2(new LineGeometry(), mat);
  line.frustumCulled = false;
  stage.scene.add(line);
  trail = { line, mat, pts: [], lastK: -10 };
}
function refreshTrail() {
  const g = new LineGeometry();
  g.setPositions(trail.pts.length >= 2 ? trail.pts.flat() : [0, 0, 0, 0, 0, 0]);
  trail.line.geometry.dispose();
  trail.line.geometry = g;
}

// ----------------------------------------------------------------------------
// Estado
// ----------------------------------------------------------------------------
let data = null;          // trilha
let champ = null;         // campeão confirmado (campeoes.json)
let sel = -1;             // índice do recordista no palco
let client = null, view = null;
let t = 0, holdUntil = 0, comStart = null;
let story = null;         // temporizador do "Ver a evolução"
const com = new THREE.Vector3();

// ----------------------------------------------------------------------------
// Recordista no palco
// ----------------------------------------------------------------------------
function load(i) {
  const r = data.recordistas[i];
  if (client) client.terminate();
  if (view) { stage.scene.remove(view.mesh); view.dispose(); }
  view = null; comStart = null; t = 0; holdUntil = 0;
  makeTrail();
  sel = i;
  const isFinal = i === data.recordistas.length - 1;
  client = new SimClient({ genome: r.genoma, resolution: 10, duration: 20, trackSeed: 0, trackSpec: 'padrao', speedRule: 'legacy' }, (ev, c) => {
    if (c !== client) return;
    if (ev === 'header') {
      view = new CreatureView(c.header, { levels: 2, jelly: true });
      stage.scene.add(view.mesh);
      c.positionsAt(0, view.raw); view.refresh(0);
    } else if (ev === 'done') {
      onDone(r, c.result, isFinal);
    } else if (ev === 'error') {
      $('live-txt').textContent = 'erro na simulação: ' + c.error;
    }
  });
  // Painel de fatos: o campeão mostra já a nota confirmada; os demais esperam a conta do navegador.
  $('f-gen').textContent = fmtInt(r.geracao);
  $('f-vox').textContent = r.voxels;
  $('f-dist').textContent = isFinal && champ ? `${fmt(champ.nota_n0)} m` : '…';
  const live = $('live');
  live.classList.remove('ok');
  $('live-txt').textContent = 'simulando agora, no seu navegador…';
  document.querySelectorAll('.card').forEach((el, k) => el.classList.toggle('on', Number(el.dataset.rec) === i));
  const on = document.querySelector('.card.on');
  if (on) on.scrollIntoView({ block: 'nearest', inline: 'center', behavior: 'smooth' });
  $('tl-caption').innerHTML = caption(i);
}

function onDone(r, res, isFinal) {
  const live = $('live');
  let nota;  // o que o navegador calculou, em relação ao que a evolução (ou a reavaliação) tinha
  if (!res.valid) {
    $('live-txt').textContent = nota = `no navegador este bicho é desclassificado (${res.reason})`;
  } else {
    $('f-dist').textContent = `${fmt(res.fitness)} m`;
    live.classList.add('ok');
    if (isFinal && champ && Math.abs(res.fitness - champ.nota_n0) < 1e-4) {
      $('live-txt').textContent = nota = `Calculado agora no seu navegador (WebAssembly): ✓ igual à nota gravada, ${fmt(champ.nota_n0, 3)} m.`;
    } else {
      $('live-txt').textContent = nota = `Calculado agora no seu navegador: ${fmt(res.fitness)} m. Na evolução (GPU, 1 avaliação) a nota foi ${fmt(r.nota_evolucao)} m; a dinâmica é caótica, e uma avaliação isolada pode diferir.`;
    }
  }
  if (sel >= 0) $('tl-caption').innerHTML = caption(sel) + ' <span class="muted">' + nota + '</span>';
  if (PHOTO && photoState === 'wait') photoState = 'go';
}

/** Texto da linha do tempo para o recordista i: o que mudou em relação ao marco anterior. */
function caption(i) {
  const rs = data.recordistas, r = rs[i];
  const marcos = data.marcos, k = marcos.indexOf(i);
  const prev = k > 0 ? rs[marcos[k - 1]] : null;
  const origem = { 'mutação (corpo)': 'uma mutação mudou o corpo', 'mutação (ritmo)': 'uma mutação mudou só o ritmo dos músculos', 'aleatório': 'sorteado ao acaso', 'síntese': 'nasceu da predação por síntese', 'imigrante': 'veio de um imigrante aleatório' }[r.origem] ?? r.origem;
  let txt = `<b>Geração ${fmtInt(r.geracao)}</b> · ${r.voxels} voxels · ${fmt(r.nota_evolucao)} m na evolução. `;
  if (!prev) txt += 'Um bloco sorteado ao acaso: o ponto de partida da rodada.';
  else {
    const dv = r.voxels - prev.voxels;
    txt += `${dv === 0 ? 'Mesmo número de voxels' : dv < 0 ? `O corpo encolheu ${-dv} voxels` : `O corpo cresceu ${dv} voxels`} desde o marco anterior; ${origem}.`;
  }
  if (i === rs.length - 1) txt += ' <b>É o campeão da rodada.</b>';
  return txt;
}

// ----------------------------------------------------------------------------
// Cartões e miniaturas
// ----------------------------------------------------------------------------
function buildCards() {
  const box = $('tl-cards');
  box.innerHTML = '';
  data.marcos.forEach((i, k) => {
    const r = data.recordistas[i];
    const el = document.createElement('div');
    const fin = i === data.recordistas.length - 1;
    el.className = 'card' + (fin ? ' final' : '');
    el.dataset.rec = i;
    el.innerHTML = `<div class="im"><div class="sp"></div></div><div class="tx"><b>${fmt(r.nota_evolucao, 1)} m${fin ? ' ★' : ''}</b><span>g ${fmtInt(r.geracao)}<br>${r.voxels} vox</span></div>`;
    el.onclick = () => { stopStory(); load(i); };
    box.appendChild(el);
  });
}

/** Uma simulação curta (0,6 s) por marco só para obter o corpo em repouso; o retrato é feito fora da tela. */
async function makeThumbs() {
  const mini = new Miniaturas(256);
  const jobs = data.marcos.map((i) => new Promise((resolve) => {
    const r = data.recordistas[i];
    const c = new SimClient({ genome: r.genoma, resolution: 10, duration: 0.6, trackSeed: 0, trackSpec: 'padrao' }, (ev, cc) => {
      if (ev === 'done' || ev === 'error') {
        if (ev === 'done') {
          const url = mini.retrato(cc.header, cc.frames[cc.frames.length - 1], 0.6);
          const el = document.querySelector(`.card[data-rec="${i}"] .im`);
          if (el) el.innerHTML = `<img src="${url}" alt="corpo do recordista da geração ${r.geracao}">`;
        }
        cc.terminate();
        resolve();
      }
    });
  }));
  await Promise.all(jobs);
  mini.dispose();
  thumbsDone = true;
}
let thumbsDone = false;

// ----------------------------------------------------------------------------
// "Ver a evolução": percorre os marcos
// ----------------------------------------------------------------------------
function startStory() {
  if (story) { stopStory(); return; }
  let k = 0;
  const step = () => {
    load(data.marcos[k]);
    k++;
    if (k >= data.marcos.length) { story = setTimeout(stopStory, 9000); return; }
    story = setTimeout(step, 6500);
  };
  $('tl-play').textContent = '❚❚ Parar';
  step();
}
function stopStory() {
  if (story) clearTimeout(story);
  story = null;
  $('tl-play').textContent = '▶︎ Ver a evolução';
}
$('tl-play').onclick = startStory;

// ----------------------------------------------------------------------------
// Laço de animação
// ----------------------------------------------------------------------------
const clock = new THREE.Clock();
let photoState = PHOTO ? 'wait' : 'off', photoFrames = 8;
const VIDEO = P.has('video');   // modo gravação (docs/videos/gravar.mjs): nada anda sozinho; window.__inicio.advance(dt) avança um passo fixo
function tick() {
  requestAnimationFrame(tick);
  if (VIDEO) return;
  const dt = Math.min(clock.getDelta(), 0.05);
  step(dt);
  if (PHOTO) {
    if (photoState === 'shot') { if (photoFrames-- <= 0 && thumbsDone) window.__photoReady = true; stage.render(); }
  } else stage.render();
}
/** Avança a cena `dt` segundos (tempo da simulação, rastro, câmera). Separado de tick() para o modo gravação usar o mesmo código. */
function step(dt) {
  if (client && view) {
    const tEnd = client.done ? client.times.at(-1) : 20;
    if (PHOTO) {
      if (photoState === 'go') { t = Math.min(Number(P.get('t')), tEnd); photoState = 'shot'; stage.controls.autoRotate = false; }
    } else if (performance.now() >= holdUntil) {
      t += dt;
      if (!client.done && t > client.simTime) t = client.simTime;          // a reprodução espera a simulação
      if (client.done && t > tEnd) { holdUntil = performance.now() + 1500; t = 0; comStart = null; makeTrail(); }  // recomeça (do que já foi simulado)
    }
    client.positionsAt(t, view.raw);
    view.refresh(t);
    com.copy(view.com);
    if (!comStart) {  // centro de massa no fim do assentamento (0,5 s): a origem da distância, como na avaliação
      const k0 = Math.round(client.header.settleTime * client.header.fps);
      if (client.frames.length > k0) comStart = view.computeCom(client.frames[k0], new THREE.Vector3());
    }
    const dist = comStart && t >= client.header.settleTime ? Math.hypot(com.x - comStart.x, com.z - comStart.z) : 0;
    $('c-time').textContent = `${fmt(t, 1)} s`;
    $('c-dist').textContent = `${fmt(dist)} m`;
    // Rastro: 1 ponto a cada ~2 quadros (15 por segundo).
    const k = Math.floor(t * 30);
    if (comStart && t >= client.header.settleTime && k >= trail.lastK + 2) { trail.pts.push([com.x, 0.004, com.z]); trail.lastK = k; refreshTrail(); }
    if (k < trail.lastK) { trail.pts = []; trail.lastK = -10; }
    // Câmera: segue o centro de massa (mantendo a órbita automática).
    const desired = new THREE.Vector3(com.x, com.y * 0.8, com.z);
    const delta = desired.sub(stage.controls.target).multiplyScalar(PHOTO ? 1 : 1 - Math.exp(-dt * 4));
    stage.controls.target.add(delta);
    stage.camera.position.add(delta);
    stage.focus(com.x, com.z);
  }
}
const autoRotateBase = stage.controls.autoRotateSpeed;
window.__inicio = {
  ready: () => !!client && client.done && thumbsDone,
  /** Modo gravação: um passo de `dt` s e um desenho. A órbita automática do OrbitControls supõe 60 quadros/s; escalamos a velocidade. */
  advance(dt) {
    stage.controls.autoRotateSpeed = autoRotateBase * (1 / 60) / dt;
    step(dt);
    stage.render();
  },
};

// ----------------------------------------------------------------------------
// Início
// ----------------------------------------------------------------------------
(async function init() {
  const [trilha, camp] = await Promise.all([
    fetch('./data/trilha_LG_lim_s17.json').then((r) => r.json()),
    fetch('./data/campeoes.json').then((r) => r.json()),
  ]);
  data = trilha;
  champ = camp.campeoes.find((c) => c.chave === 'LG_lim_s17');
  // Conferência de consistência: o último recordista da trilha É o campeão confirmado (mesmo id).
  if (champ && champ.id !== data.recordistas.at(-1).id) console.warn('o último recordista da trilha não é o campeão de campeoes.json');
  $('tl-sub').textContent = `rodada ${data.rodada}: ${data.recordistas.length} recordistas em ${fmtInt(data.geracoes_total)} gerações · notas dos cartões: as da evolução (GPU)`;
  buildCards();
  const start = P.has('marco') ? data.marcos[Math.min(Number(P.get('marco')), data.marcos.length - 1)] : data.recordistas.length - 1;
  load(start);
  requestAnimationFrame(tick);
  makeThumbs();
})();
