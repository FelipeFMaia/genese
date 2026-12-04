// =============================================================================
// gallery.js — Mostra lado a lado os corpos gerados por CPPNs aleatórias.
// Todos têm o MESMO tamanho físico (a aresta da grade vale sempre ~1,2 m), então
// a diferença entre 6³, 10³ e 14³ é de DETALHE, não de escala.
// =============================================================================
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { CSS2DRenderer, CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';
import { buildSubdivision, applyStencils } from '../viewer/subdivision.js';
import { mountNav } from '../shared/nav.js';

mountNav('gallery', '../');   // barra do site (inspeção 03/12, I7)

const MATERIAL_COLOR = { 1: new THREE.Color('#5fe3d0'), 2: new THREE.Color('#c9c3e6'), 3: new THREE.Color('#f0263f') };
const FACES = [
  { dir: [-1, 0, 0], c: [0, 4, 6, 2] }, { dir: [1, 0, 0], c: [5, 1, 3, 7] },
  { dir: [0, -1, 0], c: [0, 1, 5, 4] }, { dir: [0, 1, 0], c: [2, 6, 7, 3] },
  { dir: [0, 0, -1], c: [0, 2, 3, 1] }, { dir: [0, 0, 1], c: [4, 5, 7, 6] },
];
const BODY_SIZE = 1.2;   // aresta da grade, em metros, em qualquer resolução
const SPACING = 2.2;     // distância entre os centros das criaturas
let COLS = 4;            // colunas da grade (3 no celular: mais alto do que largo)

// ---------------------------------------------------------------- cena
const stage = document.getElementById('stage');
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
renderer.setSize(window.innerWidth, window.innerHeight);
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;
stage.appendChild(renderer.domElement);
const labels = new CSS2DRenderer();
labels.setSize(window.innerWidth, window.innerHeight);
labels.domElement.style.cssText = 'position:fixed;inset:0;pointer-events:none;z-index:1';   // abaixo da barra de botões (z-index 5): os rótulos não a cobrem mais (I9)
document.body.appendChild(labels.domElement);

const scene = new THREE.Scene();
scene.background = new THREE.Color('#05070d');
scene.fog = new THREE.Fog('#05070d', 22, 52);   // a câmera pode ficar a ~30 m no celular (grade 3 colunas)
scene.environment = new THREE.PMREMGenerator(renderer).fromScene(new RoomEnvironment(), 0.04).texture;
scene.environmentIntensity = 0.45;
scene.add(new THREE.HemisphereLight('#9fb7ff', '#05060a', 0.4));
const key = new THREE.DirectionalLight('#fff4e8', 2.3);
key.position.set(4, 9, 6);
key.castShadow = true;
key.shadow.mapSize.set(2048, 2048);
Object.assign(key.shadow.camera, { left: -6, right: 6, top: 6, bottom: -6, near: 1, far: 30 });
key.shadow.radius = 4;
scene.add(key);
const rim = new THREE.DirectionalLight('#5fe3d0', 1.2);
rim.position.set(-5, 3, -4);
scene.add(rim);
const ground = new THREE.Mesh(new THREE.PlaneGeometry(60, 60), new THREE.MeshStandardMaterial({ color: '#0b0f1c', roughness: 0.95 }));
ground.rotation.x = -Math.PI / 2;
ground.receiveShadow = true;
scene.add(ground);

const camera = new THREE.PerspectiveCamera(36, window.innerWidth / window.innerHeight, 0.05, 80);
camera.position.set(4.2, 6.2, 8.6);
const controls = new OrbitControls(camera, renderer.domElement);
controls.target.set(0, 0.4, 0);
controls.enableDamping = true;
controls.maxPolarAngle = Math.PI * 0.48;
controls.update();
/**
 * Enquadra a grade inteira: a câmera começa na distância que faz a largura da grade (COLS · SPACING) caber e AFASTA-SE
 * (×1,05 por passo, até 24 passos) enquanto algum canto da grade, com os rótulos da fileira da frente, cair fora da
 * área livre da tela: de 16 px até W − 16 px na horizontal e do menu até a barra de botões embaixo (inspeção 03/12,
 * N4: só a largura entrava na conta, e a última fileira ficava atrás da barra). Chamada ao mostrar um conjunto e ao
 * redimensionar.
 * @param {number} rows número de fileiras do conjunto atual
 */
function frameGrid(rows) {
  COLS = window.innerWidth < 760 ? 3 : 4;
  const W = window.innerWidth, H = window.innerHeight;
  const tanH = Math.tan((camera.fov * Math.PI) / 360) * camera.aspect;
  let dist = Math.max(11.5, (COLS * SPACING + 1.4) / (2 * tanH));
  const dir = new THREE.Vector3(4.2, 6.2, 8.6).normalize();
  controls.target.set(0, 0.4, W < 760 ? 1.8 : 0.9);
  // cantos da grade (com os rótulos, que ficam 0,9 m à frente de cada corpo) e as bordas da área livre em pixels
  const hx = (COLS * SPACING) / 2, zf = ((rows - 1) / 2) * SPACING + 1.0, zb = -((rows - 1) / 2) * SPACING - 0.6;
  const cantos = [[-hx, 0, zf], [hx, 0, zf], [-hx, BODY_SIZE, zb], [hx, BODY_SIZE, zb], [-hx, BODY_SIZE, zf], [hx, BODY_SIZE, zf]].map((c) => new THREE.Vector3(...c));
  const barra = document.getElementById('tabs').getBoundingClientRect();
  const yMax = Math.min(H, barra.top > 0 ? barra.top : H) - 20, yMin = 62;
  const v = new THREE.Vector3();
  for (let i = 0; i < 24; i++) {
    camera.position.copy(controls.target).addScaledVector(dir, dist);
    camera.lookAt(controls.target);
    camera.updateMatrixWorld();
    camera.updateProjectionMatrix();
    const cabe = cantos.every((c) => {
      v.copy(c).project(camera);
      const px = ((v.x + 1) / 2) * W, py = ((1 - v.y) / 2) * H;
      return px >= 16 && px <= W - 16 && py >= yMin && py <= yMax;
    });
    if (cabe) break;
    dist *= 1.05;
  }
  controls.update();
}
window.addEventListener('resize', () => {
  camera.aspect = window.innerWidth / window.innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(window.innerWidth, window.innerHeight);
  labels.setSize(window.innerWidth, window.innerHeight);
  if (group && COLS !== (window.innerWidth < 760 ? 3 : 4)) show(currentSet, currentIdx);   // mudou de celular para tela larga (ou o contrário)
  else if (currentSet) frameGrid(Math.ceil(currentSet.bodies.length / COLS));                 // mesmo layout: só reenquadra
});

const material = new THREE.MeshPhysicalMaterial({
  vertexColors: true, roughness: 0.3, clearcoat: 1, clearcoatRoughness: 0.08,
  transmission: 0.2, thickness: 0.4, ior: 1.34, sheen: 0.25, sheenColor: new THREE.Color('#9feaff'),
});

// ---------------------------------------------------------------- um corpo → malha suave
function buildBody(body) {
  const res = body.resolution, vs = BODY_SIZE / res;
  const cells = body.cells;
  const occ = new Set();
  for (let i = 0; i < cells.length; i += 4) occ.add(`${cells[i]},${cells[i + 1]},${cells[i + 2]}`);
  const cornerId = new Map(), pos = [], colSum = [], colCnt = [];
  const corner = (x, y, z) => {
    const k = `${x},${y},${z}`;
    if (!cornerId.has(k)) {
      cornerId.set(k, pos.length / 3);
      pos.push((x - res / 2) * vs, y * vs, (z - res / 2) * vs);
      colSum.push(0, 0, 0); colCnt.push(0);
    }
    return cornerId.get(k);
  };
  const quads = [];
  for (let i = 0; i < cells.length; i += 4) {
    const [x, y, z, m] = [cells[i], cells[i + 1], cells[i + 2], cells[i + 3]];
    const c = [];
    for (let b = 0; b < 8; b++) c.push(corner(x + (b & 1), y + ((b >> 1) & 1), z + ((b >> 2) & 1)));
    for (const f of FACES) {
      if (occ.has(`${x + f.dir[0]},${y + f.dir[1]},${z + f.dir[2]}`)) continue;
      const q = f.c.map((k) => c[k]);
      quads.push(q);
      for (const p of q) {
        const col = MATERIAL_COLOR[m];
        colSum[p * 3] += col.r; colSum[p * 3 + 1] += col.g; colSum[p * 3 + 2] += col.b; colCnt[p] += 1;
      }
    }
  }
  const n = pos.length / 3;
  const raw = new Float32Array(pos), rawCol = new Float32Array(n * 3);
  for (let p = 0; p < n; p++) for (let k = 0; k < 3; k++) rawCol[p * 3 + k] = colSum[p * 3 + k] / Math.max(colCnt[p], 1);
  const sub = buildSubdivision(n, quads, res >= 14 ? 1 : 2);
  const g = new THREE.BufferGeometry();
  const P = new Float32Array(sub.count * 3), C = new Float32Array(sub.count * 3);
  applyStencils(sub, raw, P);
  applyStencils(sub, rawCol, C);
  g.setAttribute('position', new THREE.BufferAttribute(P, 3));
  g.setAttribute('color', new THREE.BufferAttribute(C, 3));
  g.setIndex(new THREE.BufferAttribute(sub.triangles, 1));
  g.computeVertexNormals();
  const mesh = new THREE.Mesh(g, material);
  mesh.castShadow = mesh.receiveShadow = true;
  return mesh;
}

// ---------------------------------------------------------------- conjuntos
let group = null, currentSet = null, currentIdx = 0;
function show(set, idx) {
  currentSet = set; currentIdx = idx;
  frameGrid(Math.ceil(set.bodies.length / (window.innerWidth < 760 ? 3 : 4)));
  if (group) { group.traverse((o) => { if (o.isCSS2DObject) o.element.remove(); if (o.geometry) o.geometry.dispose(); }); scene.remove(group); }
  group = new THREE.Group();
  const rows = Math.ceil(set.bodies.length / COLS);
  set.bodies.forEach((b, i) => {
    const mesh = buildBody(b);
    const cx = (i % COLS - (COLS - 1) / 2) * SPACING, cz = (Math.floor(i / COLS) - (rows - 1) / 2) * SPACING;
    mesh.position.set(cx, 0, cz);
    group.add(mesh);
    const el = document.createElement('div');
    el.className = 'label';
    // Rótulo curto (não cobre os vizinhos); os detalhes aparecem na dica (title) e nos dados da galeria.
    el.innerHTML = `<b>#${i + 1}</b><span class="vx"> · ${b.voxels} vox</span>`;   // no celular só o número (os rótulos se sobrepunham)
    el.title = `${b.hidden} nós ocultos · ${b.voxels} voxels · simetria ${b.symmetry.toFixed(2).replace('.', ',')}`;
    const lab = new CSS2DObject(el);
    lab.position.set(cx, -0.05, cz + BODY_SIZE * 0.75);
    group.add(lab);
  });
  scene.add(group);
  document.getElementById('title').textContent = set.name;
  document.getElementById('desc').textContent = set.desc;
  document.querySelectorAll('.tabs button').forEach((btn, k) => btn.classList.toggle('on', k === idx));
}

const data = await (await fetch('data/gallery.json')).json();
const tabs = document.getElementById('tabs');
data.sets.forEach((s, i) => {
  const btn = document.createElement('button');
  btn.textContent = s.name;
  btn.onclick = () => show(s, i);
  tabs.appendChild(btn);
});
const params = new URLSearchParams(location.search);
const start = Math.min(parseInt(params.get('set') ?? '3', 10), data.sets.length - 1);  // padrão: rede grande · 10³
show(data.sets[start], start);

let frames = params.has('still') ? 3 : Infinity;  // ?still=1: modo foto
(function tick() {
  if (frames-- > 0) requestAnimationFrame(tick);
  controls.update();
  renderer.render(scene, camera);
  labels.render(scene, camera);
})();
