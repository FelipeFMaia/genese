// =============================================================================
// main.js — Visualizador de replays do Gênese (Three.js)
// -----------------------------------------------------------------------------
// Pipeline de cada quadro:
//   1. tempo de reprodução → interpola as posições entre dois quadros gravados;
//   2. atualiza a "pele": faces externas dos voxels refinadas por 2 níveis de
//      Catmull-Clark (subdivision.js), o que dá uma superfície lisa e orgânica;
//   3. recalcula a ativação de cada músculo com a MESMA fórmula do simulador
//      (core/control/open_loop.hpp) e faz o músculo brilhar ao contrair;
//   4. câmera segue o centro de massa; rastro do caminho percorrido no chão.
// =============================================================================
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { ShaderPass } from 'three/addons/postprocessing/ShaderPass.js';
import { VignetteShader } from 'three/addons/shaders/VignetteShader.js';
import { Line2 } from 'three/addons/lines/Line2.js';
import { LineMaterial } from 'three/addons/lines/LineMaterial.js';
import { LineGeometry } from 'three/addons/lines/LineGeometry.js';
import { buildSubdivision, applyStencils } from './subdivision.js';
import { mountNav } from '../shared/nav.js';

mountNav('viewer', '../');   // barra do site (sem ela a página era um beco sem saída; inspeção 03/12, I7)
/** Número em português (vírgula decimal), como no resto do site. */
const br = (x, d = 2) => x.toFixed(d).replace('.', ',');

// ----------------------------------------------------------------------------
// Constantes visuais
// ----------------------------------------------------------------------------
const MATERIAL_COLOR = {           // índices = enum Material do C++
  1: new THREE.Color('#5fe3d0'),   // mole: ciano-água
  2: new THREE.Color('#c9c3e6'),   // rígido: branco perolado (abaixo de 1: não dispara o bloom)
  3: new THREE.Color('#f0263f'),   // músculo: vermelho-coral saturado
};
const GLOW_COLOR = new THREE.Color('#ff9a6b').multiplyScalar(3.2); // HDR: o bloom "pega" só o brilho
/** Número com ponto de milhar, no padrão brasileiro (1499 → "1.499"). */
const milhar = (n) => String(n).replace(/\B(?=(\d{3})+(?!\d))/g, '.');
/** Nomes amigáveis das linhagens da evolução (a rodada é `LG_<braço>_s<semente>`); as demais caem em "Linhagem <rodada>". */
const LINHAGENS = { LG_lim_s17: { grupo: 'Recordista (linhagem da semente 17)', titulo: 'Linhagem do recordista' } };
/** Fato verificado em runs/LG_lim_s17/lineage.csv: na geração 1.499 o melhor é o id 40784 e o campeão de 36,17 m é o id 38418
 *  (nasceu na geração 1.408); os dois têm o MESMO corpo (mesmos hashes de silhueta e de corpo) e a mesma nota da evolução. */
const NOTAS_REPLAY = {
  LG_lim_s17_g1499: 'Mesmo corpo do campeão de 36,17 m, que nasceu na geração 1.408 e estava na população final.',
};
const NAMES = { lagarta: 'Lagarta', quadrupede: 'Quadrúpede', bloco: 'Bloco (controle)' };
const WORLDS = { plains: 'Planície', ice: 'Gelo', moon: 'Lua', track: 'Pista' };

// As 6 faces de um voxel, com cantos numerados por bits (bit0 = +x, bit1 = +y,
// bit2 = +z) e ordem anti-horária vista de FORA (normal para fora).
const FACES = [
  { dir: [-1, 0, 0], c: [0, 4, 6, 2] },
  { dir: [1, 0, 0], c: [5, 1, 3, 7] },
  { dir: [0, -1, 0], c: [0, 1, 5, 4] },
  { dir: [0, 1, 0], c: [2, 6, 7, 3] },
  { dir: [0, 0, -1], c: [0, 2, 3, 1] },
  { dir: [0, 0, 1], c: [4, 5, 7, 6] },
];

const params = new URLSearchParams(location.search);

// ----------------------------------------------------------------------------
// Cena, câmera, luzes e pós-processamento
// ----------------------------------------------------------------------------
const stage = document.getElementById('stage');
const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: params.has('t') });
renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
renderer.setSize(window.innerWidth, window.innerHeight);
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.05;
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;
stage.appendChild(renderer.domElement);

const scene = new THREE.Scene();
scene.background = new THREE.Color('#05070d');
scene.fog = new THREE.Fog('#05070d', 6, 22);

const pmrem = new THREE.PMREMGenerator(renderer);
scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;
scene.environmentIntensity = 0.45;

const camera = new THREE.PerspectiveCamera(38, window.innerWidth / window.innerHeight, 0.02, 80);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.dampingFactor = 0.08;
controls.maxPolarAngle = Math.PI * 0.48;  // não deixa a câmera ir para baixo do chão

scene.add(new THREE.HemisphereLight('#9fb7ff', '#05060a', 0.35));
const key = new THREE.DirectionalLight('#fff4e8', 2.4);
key.position.set(3, 6, 4);
key.castShadow = true;
key.shadow.mapSize.set(2048, 2048);
key.shadow.camera.left = -3; key.shadow.camera.right = 3;
key.shadow.camera.top = 3; key.shadow.camera.bottom = -3;
key.shadow.camera.near = 0.5; key.shadow.camera.far = 20;
key.shadow.radius = 4;
key.shadow.bias = -0.0004;
scene.add(key, key.target);
const rim = new THREE.DirectionalLight('#5fe3d0', 1.4);  // luz de recorte ciano, por trás
rim.position.set(-4, 2.5, -3);
scene.add(rim);

// Chão escuro com GRADE PROCEDURAL no shader: linhas finas a cada voxel (10 cm)
// e mais fortes a cada metro, antisserrilhadas (fwidth) e esmaecendo com a
// distância. Como é um MeshStandardMaterial "remendado" (onBeforeCompile), o
// chão continua recebendo luz e sombras normalmente.
const groundMat = new THREE.MeshStandardMaterial({ color: '#0b0f1c', roughness: 0.95, metalness: 0.0, envMapIntensity: 0.2 });
const gridUniforms = { uFocus: { value: new THREE.Vector2(0, 0) } };
groundMat.onBeforeCompile = (shader) => {
  shader.uniforms.uFocus = gridUniforms.uFocus;
  shader.vertexShader = shader.vertexShader
    .replace('#include <common>', '#include <common>\nvarying vec2 vGridPos;')
    .replace('#include <worldpos_vertex>', '#include <worldpos_vertex>\nvGridPos = (modelMatrix * vec4(transformed, 1.0)).xz;');
  shader.fragmentShader = shader.fragmentShader
    .replace('#include <common>', '#include <common>\nvarying vec2 vGridPos;\nuniform vec2 uFocus;\n' +
      'float gridLine(vec2 p, float cell) { vec2 g = abs(fract(p / cell - 0.5) - 0.5) / fwidth(p / cell); return 1.0 - min(min(g.x, g.y), 1.0); }')
    .replace('#include <color_fragment>', `#include <color_fragment>
      float r = length(vGridPos - uFocus);
      float minor = gridLine(vGridPos, 0.1) * 0.035 * exp(-pow(r / 1.8, 2.0));
      float major = gridLine(vGridPos, 1.0) * 0.16 * exp(-pow(r / 6.0, 2.0));
      diffuseColor.rgb += vec3(0.36, 0.48, 0.95) * max(minor, major);`);
};
const ground = new THREE.Mesh(new THREE.PlaneGeometry(80, 80), groundMat);
ground.rotation.x = -Math.PI / 2;
ground.receiveShadow = true;
scene.add(ground);

// ----------------------------------------------------------------------------
// Pista com obstáculos (fase 3): o replay traz o perfil de altura H(x) da física
// (core/physics/terrain.hpp). Cada trecho de células com a mesma altura vira um
// bloco que atravessa a pista; o topo usa o chão com grade e as laterais, um
// material de "pedra" mais claro, para os degraus, cercas e buracos se destacarem.
// O plano do chão desce para o fundo dos buracos (−1 m), para eles aparecerem.
// ----------------------------------------------------------------------------
const TRACK_HALF_WIDTH = 3.0;  // metade da largura desenhada da pista [m] (a física é infinita em z)
const sideMat = new THREE.MeshStandardMaterial({ color: '#2a3350', roughness: 0.8, metalness: 0.05 });
let terrainGroup = null;
function buildTerrain(r) {
  if (terrainGroup) {
    scene.remove(terrainGroup);
    terrainGroup.traverse((o) => o.geometry && o.geometry.dispose());
    terrainGroup = null;
  }
  const t = r.terrain;
  ground.position.y = t ? -1.0 : 0.0;
  if (!t) return;
  terrainGroup = new THREE.Group();
  const mats = [sideMat, sideMat, groundMat, sideMat, sideMat, sideMat];  // +x −x +y −y +z −z
  const bottom = -1.0;
  const h = t.height;
  for (let i = 0; i < h.length; ) {
    let j = i + 1;
    while (j < h.length && h[j] === h[i]) j++;
    const top = h[i];
    if (top > bottom + 1e-6) {
      const w = (j - i) * t.cell;
      const box = new THREE.Mesh(new THREE.BoxGeometry(w, top - bottom, 2 * TRACK_HALF_WIDTH), mats);
      box.position.set(t.x0 + i * t.cell + w / 2, (top + bottom) / 2, 0);
      box.receiveShadow = true;
      box.castShadow = top > 0.005;
      terrainGroup.add(box);
    }
    i = j;
  }
  scene.add(terrainGroup);
}

const composer = new EffectComposer(renderer);
composer.addPass(new RenderPass(scene, camera));
// Limiar 1,6: só o brilho HDR dos músculos contraindo "vaza"; reflexos do verniz não.
const bloom = new UnrealBloomPass(new THREE.Vector2(window.innerWidth, window.innerHeight), 0.8, 0.55, 1.6);
composer.addPass(bloom);
composer.addPass(new OutputPass());
const vignette = new ShaderPass(VignetteShader);
vignette.uniforms.offset.value = 1.05;
vignette.uniforms.darkness.value = 1.25;
composer.addPass(vignette);

window.addEventListener('resize', () => {
  camera.aspect = window.innerWidth / window.innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(window.innerWidth, window.innerHeight);
  composer.setSize(window.innerWidth, window.innerHeight);
  if (trail) trail.material.resolution.set(window.innerWidth, window.innerHeight);
});

// ----------------------------------------------------------------------------
// Estado do replay
// ----------------------------------------------------------------------------
let replay = null;      // JSON carregado
let creature = null;    // { mesh, geometry, pointMaterials, pointMuscles }
let trail = null;       // linha do rastro
let simTime = 0;
let playing = params.get('auto') !== '0';
let speed = 1;
let comStart = null;
let lastCom = null, velSmooth = 0;
let live = null;        // modo ao vivo: { worker, base, header, replay, done, result } (ver startLive)

const ui = {
  title: document.getElementById('title'), subtitle: document.getElementById('subtitle'),
  world: document.getElementById('s-world'), vox: document.getElementById('s-vox'),
  dist: document.getElementById('s-dist'), vel: document.getElementById('s-vel'), fit: document.getElementById('s-fit'), fitK: document.getElementById('s-fit-k'),
  play: document.getElementById('play'), scrub: document.getElementById('scrub'), time: document.getElementById('time'),
  speed: document.getElementById('speed'), pick: document.getElementById('pick'),
  live: document.getElementById('live'),
  track: document.getElementById('track'),
  lesion: document.getElementById('lesion'), lesionBox: document.getElementById('lesionBox'),
};
// Lesão da visão ao vivo (só com cérebro): manda a máscara ao worker; a simulação continua dali, com o bicho "cego" para os obstáculos.
ui.lesion.checked = params.get('lesion') === '1';
ui.lesion.onchange = () => { if (live) live.worker.postMessage({ type: 'lesion', mask: ui.lesion.checked ? 1 : 0 }); };
ui.play.onclick = () => { playing = !playing; updatePlayButton(); };
ui.speed.onchange = () => { speed = parseFloat(ui.speed.value); };
ui.scrub.oninput = () => {
  if (!replay) return;
  simTime = (ui.scrub.value / 1000) * replay.times.at(-1);
  resetTrailTo(simTime);
};
ui.pick.onchange = () => load(ui.pick.value);
ui.live.checked = params.get('live') === '1';
ui.live.onchange = () => load(ui.pick.value);
ui.track.value = params.get('track') ?? '';   // ?track=N: semente da pista no modo ao vivo (vazio = a do replay)
ui.track.onchange = () => { if (ui.live.checked) load(ui.pick.value); };
function updatePlayButton() { ui.play.textContent = playing ? '❚❚ Pausar' : '▶︎ Tocar'; }

// ----------------------------------------------------------------------------
// Construção da malha a partir do replay
// ----------------------------------------------------------------------------
function buildCreature(r) {
  if (creature) { scene.remove(creature.mesh); creature.geometry.dispose(); }

  // Conjunto de voxels ocupados, para saber quais faces são externas.
  const occupied = new Set(r.voxels.map((v) => `${v[10]},${v[11]},${v[12]}`));
  const quads = [];
  const n = r.numPoints;
  const colorSum = new Float32Array(n * 3);
  const colorCount = new Float32Array(n);
  const pointMuscles = Array.from({ length: n }, () => []);  // músculos externos que tocam cada ponto

  r.voxels.forEach((v, vi) => {
    const [gx, gy, gz] = [v[10], v[11], v[12]];
    const mat = v[8];
    for (const f of FACES) {
      if (occupied.has(`${gx + f.dir[0]},${gy + f.dir[1]},${gz + f.dir[2]}`)) continue;  // face interna
      const q = f.c.map((c) => v[c]);
      quads.push(q);
      for (const p of q) {
        const col = MATERIAL_COLOR[mat];
        colorSum[p * 3] += col.r; colorSum[p * 3 + 1] += col.g; colorSum[p * 3 + 2] += col.b;
        colorCount[p] += 1;
        if (mat === 3 && !pointMuscles[p].includes(vi)) pointMuscles[p].push(vi);
      }
    }
  });

  const baseColor = new Float32Array(n * 3);
  for (let p = 0; p < n; p++) {
    const c = Math.max(colorCount[p], 1);
    baseColor[p * 3] = colorSum[p * 3] / c;
    baseColor[p * 3 + 1] = colorSum[p * 3 + 1] / c;
    baseColor[p * 3 + 2] = colorSum[p * 3 + 2] / c;
  }

  // Pele lisa: 2 níveis de Catmull-Clark (estênceis pré-calculados).
  const sub = buildSubdivision(n, quads, 2);
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array(sub.count * 3), 3).setUsage(THREE.DynamicDrawUsage));
  geometry.setAttribute('color', new THREE.BufferAttribute(new Float32Array(sub.count * 3), 3).setUsage(THREE.DynamicDrawUsage));
  geometry.setIndex(new THREE.BufferAttribute(sub.triangles, 1));

  // Material "gelatina": translúcido (transmission), com verniz (clearcoat) que dá o brilho molhado.
  const material = new THREE.MeshPhysicalMaterial({
    vertexColors: true, roughness: 0.3, metalness: 0.0,
    clearcoat: 1.0, clearcoatRoughness: 0.08,
    transmission: 0.22, thickness: 0.4, ior: 1.34,
    sheen: 0.25, sheenRoughness: 0.5, sheenColor: new THREE.Color('#9feaff'),
  });
  const mesh = new THREE.Mesh(geometry, material);
  mesh.castShadow = true;
  mesh.receiveShadow = true;
  mesh.frustumCulled = false;
  scene.add(mesh);

  creature = {
    mesh, geometry, baseColor, pointMuscles, sub,
    rawPos: new Float32Array(n * 3),   // posições simuladas (antes da subdivisão)
    rawCol: new Float32Array(n * 3),   // cores por ponto simulado
  };
}

function buildTrail(r) {
  if (trail) { scene.remove(trail.line); trail.line.geometry.dispose(); }
  // Rastro do centro de massa: linha grossa (em pixels) e luminosa, logo acima do chão.
  const material = new LineMaterial({ color: 0x7cf3e1, linewidth: 3, transparent: true, opacity: 0.85, worldUnits: false });
  material.resolution.set(window.innerWidth, window.innerHeight);
  const line = new Line2(new LineGeometry(), material);
  line.frustumCulled = false;
  scene.add(line);
  trail = { line, material, points: [] };
}

/// Atualiza a geometria do rastro com os pontos acumulados (o Line2 precisa de ≥ 2 pontos).
function refreshTrail() {
  const pts = trail.points;
  const flat = pts.length >= 2 ? pts.flat() : [0, -1, 0, 0, -1, 0];
  trail.line.geometry.dispose();
  const g = new LineGeometry();
  g.setPositions(flat);
  trail.line.geometry = g;
}

// ----------------------------------------------------------------------------
// Utilidades de reprodução
// ----------------------------------------------------------------------------
/// Mesma fórmula do OpenLoopController (C++): rampa smoothstep × seno.
function activation(t, phase) {
  const r = replay;
  let ramp = 0;
  if (t > r.settleTime) {
    const u = (t - r.settleTime) / r.rampTime;
    ramp = u >= 1 ? 1 : u * u * (3 - 2 * u);
  }
  return ramp * Math.sin(2 * Math.PI * r.frequency * t + phase);
}

/// Posições interpoladas no instante t (os quadros foram gravados a 30 fps).
function positionsAt(t, out) {
  const ts = replay.times;
  let k = Math.min(Math.floor(t * replay.fps), ts.length - 2);
  k = Math.max(k, 0);
  const a = replay.frames[k], b = replay.frames[k + 1];
  const u = Math.min(Math.max((t - ts[k]) / (ts[k + 1] - ts[k]), 0), 1);
  for (let i = 0; i < out.length; i++) out[i] = a[i] + (b[i] - a[i]) * u;
  return k;
}

/// Centro de massa: todos os voxels têm a mesma massa, e a massa de cada voxel
/// fica 1/8 em cada canto, então o CM é a média dos centroides dos voxels.
function centerOfMass(pos) {
  let x = 0, y = 0, z = 0;
  for (const v of replay.voxels) {
    for (let c = 0; c < 8; c++) { const p = v[c] * 3; x += pos[p]; y += pos[p + 1]; z += pos[p + 2]; }
  }
  const m = replay.voxels.length * 8;
  return new THREE.Vector3(x / m, y / m, z / m);
}

function frameCom(k) {
  const f = replay.frames[k];
  return centerOfMass(f);
}

function resetTrailTo(t) {
  const kEnd = Math.min(Math.floor(t * replay.fps), replay.times.length - 1);
  trail.points = [];
  for (let k = 0; k <= kEnd; k += 2) {  // 1 ponto a cada 2 quadros (15 por segundo) basta para uma curva suave
    const c = frameCom(k);
    trail.points.push([c.x, 0.004, c.z]);
  }
  trail.lastK = kEnd;
  refreshTrail();
}

// ----------------------------------------------------------------------------
// Carregamento
// ----------------------------------------------------------------------------
async function load(file) {
  const r = await (await fetch(`data/${file}`)).json();
  if (ui.live.checked) { startLive(r); return; }
  stopLive();
  setupReplay(r);
}

/// Monta a cena para um replay (gravado, ou crescendo no modo ao vivo).
// ----------------------------------------------------------------------------
// CÉREBRO (controle de nível 2): a faixa de visão ("o que ele vê") desenhada no chão à frente e atrás do bicho.
// Cada ponto fica na posição da amostra (centro de massa + frente × offset) à altura REAL do chão naquele ponto + o valor sentido
// (altura relativa ÷ 0,3 m, em [−1, 1]); azul = chão mais baixo (buraco), laranja = mais alto (cerca, degrau), cinza = plano.
// ----------------------------------------------------------------------------
let visionPoints = null;
function buildVision(r) {
  if (visionPoints) { scene.remove(visionPoints); visionPoints.geometry.dispose(); visionPoints.material.dispose(); visionPoints = null; }
  ui.lesionBox.style.display = r.hasBrain ? '' : 'none';
  if (!r.hasBrain) return;
  const n = 61;
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
  g.setAttribute('color', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
  visionPoints = new THREE.Points(g, new THREE.PointsMaterial({ size: 0.045, vertexColors: true, sizeAttenuation: true, depthWrite: false }));
  visionPoints.frustumCulled = false;
  scene.add(visionPoints);
}
function updateVision(kb) {
  if (!visionPoints || !replay.brain || !replay.brain.length) return;
  const b = replay.brain[Math.min(kb, replay.brain.length - 1)];
  const [fx, fz, cmx, , cmz, ground, step, nS] = b;
  const pos = visionPoints.geometry.attributes.position.array, col = visionPoints.geometry.attributes.color.array;
  for (let j = 0; j < nS; j++) {
    const v = b[8 + j], o = (j - (nS - 1) / 2) * step;
    pos[j * 3] = cmx + fx * o;
    pos[j * 3 + 1] = Math.max(0, ground + v * 0.3) + 0.012;
    pos[j * 3 + 2] = cmz + fz * o;
    const a = Math.min(1, Math.abs(v));
    // cinza → laranja (v > 0) ou azul (v < 0)
    col[j * 3] = 0.55 + (v > 0 ? 0.45 * a : -0.4 * a); col[j * 3 + 1] = 0.55 + (v > 0 ? -0.1 * a : 0.1 * a); col[j * 3 + 2] = 0.6 + (v > 0 ? -0.5 * a : 0.4 * a);
  }
  visionPoints.geometry.attributes.position.needsUpdate = true;
  visionPoints.geometry.attributes.color.needsUpdate = true;
}

function setupReplay(r) {
  replay = r;
  buildTerrain(r);
  buildCreature(r);
  buildTrail(r);
  buildVision(r);
  simTime = params.has('t') ? parseFloat(params.get('t')) : 0;

  const kSettle = Math.round(r.settleTime * r.fps);
  comStart = r.frames.length > kSettle ? frameCom(kSettle) : null;  // ao vivo: calculado quando chegar
  lastCom = null;
  resetTrailTo(simTime);

  ui.title.textContent = r.title || NAMES[r.name] || r.name;
  let sub = (r.subtitle || 'simulação de corpo mole em C++').replace(/(\d)\.(\d)/g, '$1,$2');   // vírgula decimal (o texto vem pronto do arquivo do replay)
  const base = live ? live.base : r;                 // ao vivo, `r` ainda está crescendo: a duração e a nota são as do replay gravado
  const tReplay = base.times.at(-1);
  ui.fitK.textContent = 'nota final';
  const lg = /^(LG_.+)_g(\d+)$/.exec(r.name ?? '');
  if (lg) {
    // Replay de uma linhagem da evolução: a nota do subtítulo é a da evolução (20 s), e o replay só tem 10 s (inspeção 04/12, M4).
    ui.title.textContent = `${LINHAGENS[lg[1]]?.titulo ?? `Linhagem ${lg[1]}`} · geração ${milhar(Number(lg[2]))}`;
    sub = sub.replace('na evolução', `na evolução (este replay: ${br(base.fitness)} m em ${br(tReplay, 0)} s)`);
    if (NOTAS_REPLAY[r.name]) sub += `\n${NOTAS_REPLAY[r.name]}`;
    ui.fitK.textContent = `distância em ${br(tReplay, 0)} s`;
  }
  ui.subtitle.textContent = sub;
  ui.world.textContent = WORLDS[r.world] ?? r.world;
  ui.vox.textContent = r.voxels.length;
  ui.fit.textContent = r.valid ? `${br(r.fitness)} m` : `inválido (${r.reason})`;

  // Câmera inicial: plano aberto, num ângulo de 3/4 visto de cima, com espaço para
  // ver o corpo E o caminho que ele vai percorrer (um raio de ~2,5 m ao redor).
  const pos = creature.rawPos;
  positionsAt(simTime, pos);
  const com = centerOfMass(pos);
  const span = Math.max(0.6, r.voxels.reduce((m, v) => Math.max(m, v[10], v[11], v[12]), 0) * r.voxelSize);
  const dist = 2.2 + span * 2.5;
  controls.target.set(com.x, com.y * 0.5, com.z);
  camera.position.set(com.x + dist * 0.55, dist * 0.62, com.z + dist * 0.75);
  controls.update();
  updatePlayButton();
}

// ----------------------------------------------------------------------------
// Modo ao vivo: a física roda no navegador (live_worker.js + wasm/live.cpp)
// ----------------------------------------------------------------------------
// Em vez de tocar os quadros gravados, mandamos o GENOMA do replay para um Web
// Worker, que simula com o mesmo C++ da evolução (compilado para WASM) e devolve
// lotes de quadros. Eles são anexados a um "replay que cresce", então todo o
// resto (pele, cores, rastro, câmera) funciona igual. No fim, a nota calculada
// no navegador é comparada com a gravada: devem ser idênticas (determinismo D7).
function stopLive() {
  if (live) { live.worker.terminate(); live = null; }
}

function startLive(base) {
  stopLive();
  // Genoma (criaturas evoluídas) ou nome da criatura feita à mão ("lagarta_plains" → "lagarta").
  const source = base.genome ? JSON.stringify(base.genome) : (base.name || '').split('_')[0];
  const resolution = base.grid ?? Number(params.get('grid') ?? 10);
  const duration = base.times.at(-1);  // a mesma duração do replay, para comparar as notas
  // Pista do modo ao vivo: a digitada na caixa "pista" (0 = planície) ou, se vazia, a do próprio replay.
  const replayTrack = base.terrain?.seed ?? 0;
  const trackSeed = ui.track.value !== '' ? Number(ui.track.value) : replayTrack;
  const worker = new Worker('./live_worker.js', { type: 'module' });
  live = { worker, base, header: null, replay: null, done: false, result: null, pending: null };
  ui.fit.textContent = 'simulando no navegador…';
  worker.onmessage = (e) => {
    const m = e.data;
    if (m.type === 'header') {
      live.header = m.header;
    } else if (m.type === 'frames') {
      if (live.replay) {
        live.replay.times.push(...m.times);
        live.replay.frames.push(...m.frames);
        if (m.brain) live.replay.brain.push(...m.brain);
        return;
      }
      // Primeiros quadros: só monta a cena quando houver pelo menos 2 (interpolação).
      const p = live.pending ?? { times: [], frames: [], brain: [] };
      p.times.push(...m.times);
      p.frames.push(...m.frames);
      if (m.brain) p.brain.push(...m.brain);
      live.pending = p;
      if (p.times.length < 2) return;
      live.replay = { ...live.header, name: base.name, title: base.title, subtitle: base.subtitle,
                      genome: base.genome, valid: true, fitness: NaN, times: p.times, frames: p.frames,
                      brain: live.header.hasBrain ? p.brain : null };
      setupReplay(live.replay);
      ui.fit.textContent = 'simulando no navegador…';
    } else if (m.type === 'done') {
      live.done = true;
      live.result = m.result;
      const r = m.result;
      let txt = r.valid ? `${br(r.fitness)} m (ao vivo)` : `inválido (${r.reason})`;
      if (base.genome && typeof base.fitness === 'number' && r.valid && trackSeed === replayTrack) {  // só compara na MESMA pista do replay
        txt += Math.abs(r.fitness - base.fitness) < 1e-4 ? ' ✓ igual ao gravado' : ` ≠ gravado ${br(base.fitness)}`;
      }
      ui.fit.textContent = txt;
      if (params.has('t')) { photoFrames = 3; requestAnimationFrame(tick); }  // modo foto: quadro final
    } else if (m.type === 'error') {
      ui.fit.textContent = `erro: ${m.message}`;
    }
  };
  worker.onerror = (e) => { ui.fit.textContent = `erro no worker: ${e.message}`; };
  // A TrackSpec e a regra do detector: a da rodada (pista espelhada = as da campanha do terreno: calibrada, regra V2); ?spec= e ?rule= forçam.
  const mirrored = !!base.terrain?.mirrored;
  const trackSpec = params.get('spec') ?? (mirrored ? 'calibrada-espelhada' : 'padrao');
  const speedRule = params.get('rule') ?? (mirrored ? 'v2' : 'legacy');
  worker.postMessage({ source, resolution, duration, trackSeed, trackSpec, speedRule, lesion: ui.lesion.checked ? 1 : 0 });
}

async function init() {
  // Duas listas: `curados.json` (VERSIONADO: o recordista, a lagarta e o quadrúpede; é o que o site publicado tem) e
  // `index.json` (gerado por genese-replay no disco de quem rodou: milhares de replays de rodadas, não versionados).
  // O menu mostra os curados primeiro e, depois, o que mais houver no disco local. Antes só havia o index.json, e no
  // site publicado a página abria vazia (inspeção 03/12, N3).
  const lerLista = async (url) => { try { const r = await fetch(url); return r.ok ? await r.json() : []; } catch { return []; } };
  const curados = await lerLista('data/curados.json');
  const local = await lerLista('data/index.json');
  const list = [...curados, ...local.filter((f) => !curados.includes(f))];
  // Agrupa o menu por origem: feitas à mão, linhagens do AG (<corrida>_gNNN) e zoológicos (<zoo>_cXX_YY).
  const groups = new Map();
  const groupOf = (label) => { if (!groups.has(label)) groups.set(label, []); return groups.get(label); };
  for (const f of list) {
    const base = f.replace('.json', '');
    const evo = base.match(/^(.*)_g(\d+)$/);
    const zoo = base.match(/^(.*)_c(\d+)_(\d+)$/);
    if (evo) groupOf(LINHAGENS[evo[1]]?.grupo ?? `Linhagem ${evo[1]} (AG)`).push([f, `geração ${milhar(Number(evo[2]))}${f === 'LG_lim_s17_g1499.json' ? ' (a final)' : ''}`]);
    else if (zoo) groupOf(`Zoológico ${zoo[1]} (MAP-Elites)`).push([f, `espécie ${zoo[2]},${zoo[3]}`]);
    else {
      const [n, w] = base.split('_');
      groupOf('Feitas à mão (teste do motor)').push([f, `${NAMES[n] ?? n} · ${WORLDS[w] ?? w}`]);
    }
  }
  for (const [label, items] of groups) {
    const og = document.createElement('optgroup');
    og.label = label;
    for (const [value, text] of items) {
      const o = document.createElement('option');
      o.value = value;
      o.textContent = text;
      og.appendChild(o);
    }
    ui.pick.appendChild(og);
  }
  // Padrão: o recordista (a última geração da linhagem curada, 36,17 m em 20 s), e não a geração 0 (um bloco de 1,4 m,
  // fraca como 1ª impressão). Sem curados (pasta antiga), cai no último da primeira linhagem do índice.
  const lin = list.filter((f) => /_g\d+\.json$/.test(f)).filter((f, _, a) => f.replace(/_g\d+\.json$/, '') === a[0].replace(/_g\d+\.json$/, ''));
  const PADRAO = 'LG_lim_s17_g1499.json';   // o recordista, versionado em data/curados.json
  const first = params.get('r') ?? (list.includes(PADRAO) ? PADRAO : lin.length ? lin[lin.length - 1] : list[0]);
  ui.pick.value = first;
  if (params.has('t')) playing = false;
  // Os replays de rodadas são grandes e NÃO vão para o git nem para o site publicado (só o index.json): sem o arquivo,
  // avisa em vez de quebrar (uma exceção aqui deixava a página muda).
  try { await load(first); } catch (e) { ui.fit.textContent = 'replay indisponível: os replays de rodadas não são publicados (veja o Duelo, a Corrida e o Cérebro)'; }
  requestAnimationFrame(tick);
}

// ----------------------------------------------------------------------------
// Laço de renderização
// ----------------------------------------------------------------------------
const clock = new THREE.Clock();
// Modo foto (?t=...): renderiza poucos quadros e para. Serve para gerar imagens
// estáticas (README, testes visuais automáticos) sem gastar GPU à toa.
let photoFrames = params.has('t') ? 3 : Infinity;
function tick() {
  // (no modo foto ao vivo, continua até a simulação terminar)
  if (photoFrames-- > 0 || (live && !live.done)) requestAnimationFrame(tick);
  const dt = Math.min(clock.getDelta(), 0.05);
  if (!replay) return;

  const tEnd = replay.times.at(-1);
  const liveRunning = live && !live.done;  // ao vivo: os quadros ainda estão chegando
  if (playing) {
    simTime += dt * speed;
    if (!liveRunning && simTime > tEnd + 1.0) { simTime = 0; resetTrailTo(0); lastCom = null; }  // pausa de 1 s e recomeça
  }
  if (liveRunning && playing && simTime > tEnd) simTime = tEnd;  // a reprodução espera a simulação
  const t = Math.min(simTime, tEnd);

  // (1) Posições simuladas interpoladas → (2) pele subdividida.
  const raw = creature.rawPos;
  const k = positionsAt(t, raw);
  const posAttr = creature.geometry.attributes.position;
  applyStencils(creature.sub, raw, posAttr.array);
  posAttr.needsUpdate = true;
  creature.geometry.computeVertexNormals();

  // (3) Cores: base do material + brilho dos músculos que estão CONTRAINDO (ativação < 0). Com cérebro, a ativação inclui o δ e o ciano mostra o desvio.
  const kBrain = replay.brain && replay.brain.length ? replay.brain[Math.min(Math.round(t * replay.fps), replay.brain.length - 1)] : null;
  updateVision(replay.brain ? Math.round(t * replay.fps) : 0);
  const col = creature.rawCol, base = creature.baseColor;
  for (let p = 0; p < creature.pointMuscles.length; p++) {
    let glow = 0;
    const ms = creature.pointMuscles[p];
    let dev = 0;  // com cérebro: o quanto o músculo se desvia do ritmo (|δ|, de 0 a 2)
    for (const vi of ms) {
      if (kBrain) {
        const d = kBrain[8 + kBrain[7] + vi], sn = Math.sin(2 * Math.PI * replay.frequency * t + replay.voxels[vi][9]);
        const lo = Math.min(-1, sn), hi = Math.max(1, sn), v = Math.min(hi, Math.max(lo, sn + d));  // a mesma conta de OpenLoopController::scaleWithDelta
        let ramp = 0;  // a mesma rampa smoothstep de activation()
        if (t > replay.settleTime) { const u = (t - replay.settleTime) / replay.rampTime; ramp = u >= 1 ? 1 : u * u * (3 - 2 * u); }
        glow += Math.max(0, -ramp * v);
        dev += Math.abs(d);
      } else {
        glow += Math.max(0, -activation(t, replay.voxels[vi][9]));
      }
    }
    if (ms.length) { glow /= ms.length; dev /= ms.length; }
    col[p * 3] = base[p * 3] + GLOW_COLOR.r * glow * 0.5;
    col[p * 3 + 1] = base[p * 3 + 1] + GLOW_COLOR.g * glow * 0.5 + 0.35 * Math.min(1, dev / 1.5);  // ciano = desvio do ritmo (o cérebro agindo)
    col[p * 3 + 2] = base[p * 3 + 2] + GLOW_COLOR.b * glow * 0.5 + 0.5 * Math.min(1, dev / 1.5);
  }
  const colAttr = creature.geometry.attributes.color;
  applyStencils(creature.sub, col, colAttr.array);
  colAttr.needsUpdate = true;

  // (4) Centro de massa: câmera segue, rastro cresce, estatísticas.
  const com = centerOfMass(raw);
  const desired = new THREE.Vector3(com.x, com.y * 0.7, com.z);
  const delta = desired.sub(controls.target).multiplyScalar(params.has('t') ? 1 : 0.06);
  controls.target.add(delta);
  camera.position.add(delta);
  key.position.set(com.x + 3, 6, com.z + 4);
  key.target.position.set(com.x, 0, com.z);
  gridUniforms.uFocus.value.set(com.x, com.z);

  if (playing && k >= trail.lastK + 2) {
    trail.points.push([com.x, 0.004, com.z]);
    trail.lastK = k;
    refreshTrail();
  }

  if (!comStart) {
    const kSettle = Math.round(replay.settleTime * replay.fps);
    if (replay.frames.length > kSettle) comStart = frameCom(kSettle);
  }
  const dist = t >= replay.settleTime && comStart ? Math.hypot(com.x - comStart.x, com.z - comStart.z) : 0;
  if (lastCom && dt > 0 && playing) {
    const v = Math.hypot(com.x - lastCom.x, com.z - lastCom.z) / (dt * speed);
    velSmooth += (v - velSmooth) * 0.05;
  }
  lastCom = com;
  ui.dist.textContent = `${br(dist)} m`;
  ui.vel.textContent = `${br(velSmooth)} m/s`;
  ui.time.textContent = `${br(t)} s`;
  ui.scrub.value = Math.round((t / tEnd) * 1000);

  controls.update();
  composer.render();
}

init();
