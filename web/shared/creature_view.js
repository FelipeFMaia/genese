// =============================================================================
// creature_view.js — Desenha UMA criatura (pele suave de gelatina) a partir do cabeçalho da simulação
// -----------------------------------------------------------------------------
// Reaproveita, para as páginas novas (abertura, corrida), o que o visualizador (viewer/main.js) faz com o
// replay de uma criatura só:
//   1. faces externas dos voxels → 2 níveis de Catmull-Clark (viewer/subdivision.js, com estênceis fixos);
//   2. a cada quadro: posições simuladas → pele (applyStencils) e cor por ponto → cor da pele;
//   3. cada músculo brilha ao contrair, com a MESMA fórmula do simulador (core/control/open_loop.hpp):
//      rampa smoothstep × seno; contrai quando a ativação é negativa.
//
// O cabeçalho vem do WASM (wasm/live.cpp, `header()`), no formato dos replays: voxels = [8 cantos, material,
// fase, gx, gy, gz]; frequency, settleTime, rampTime, numPoints.
//
// Mesma aparência do visualizador: tecido mole ciano, osso branco-perolado, músculo vermelho que brilha.
// =============================================================================
import * as THREE from 'three';
import { buildSubdivision, applyStencils } from '../viewer/subdivision.js';

// Cores por material (índices = enum Material do C++): 1 mole, 2 rígido, 3 músculo.
const MATERIAL_COLOR = {
  1: new THREE.Color('#5fe3d0'),
  2: new THREE.Color('#c9c3e6'),
  3: new THREE.Color('#f0263f'),
};
const GLOW_COLOR = new THREE.Color('#ff9a6b').multiplyScalar(3.2);  // HDR: só o brilho passa do limiar do bloom

// As 6 faces de um voxel (cantos numerados por bits: bit0 = +x, bit1 = +y, bit2 = +z), anti-horário visto de fora.
const FACES = [
  { dir: [-1, 0, 0], c: [0, 4, 6, 2] },
  { dir: [1, 0, 0], c: [5, 1, 3, 7] },
  { dir: [0, -1, 0], c: [0, 1, 5, 4] },
  { dir: [0, 1, 0], c: [2, 6, 7, 3] },
  { dir: [0, 0, -1], c: [0, 2, 3, 1] },
  { dir: [0, 0, 1], c: [4, 5, 7, 6] },
];

// Dois materiais compartilhados por todas as criaturas da página: "gelatina" (translúcida, mais cara por causa
// da passagem extra de transmissão) e "leve" (sem transmissão; para muitas criaturas ao mesmo tempo).
let jellyMat = null, lightMat = null;
function sharedMaterial(jelly) {
  if (jelly) {
    jellyMat ??= new THREE.MeshPhysicalMaterial({
      vertexColors: true, roughness: 0.3, metalness: 0.0, clearcoat: 1.0, clearcoatRoughness: 0.08,
      transmission: 0.22, thickness: 0.4, ior: 1.34, sheen: 0.25, sheenRoughness: 0.5, sheenColor: new THREE.Color('#9feaff'),
    });
    return jellyMat;
  }
  lightMat ??= new THREE.MeshPhysicalMaterial({
    vertexColors: true, roughness: 0.32, metalness: 0.0, clearcoat: 0.8, clearcoatRoughness: 0.12,
    sheen: 0.25, sheenRoughness: 0.5, sheenColor: new THREE.Color('#9feaff'),
  });
  return lightMat;
}

export class CreatureView {
  /**
   * @param {object} header  cabeçalho da simulação (voxels, numPoints, frequency, settleTime, rampTime)
   * @param {object} opts    {levels: níveis de Catmull-Clark (2 = liso; 1 = mais leve), jelly: material translúcido}
   */
  constructor(header, { levels = 2, jelly = true } = {}) {
    this.header = header;
    const n = header.numPoints;
    this.n = n;
    const occupied = new Set(header.voxels.map((v) => `${v[10]},${v[11]},${v[12]}`));
    const quads = [];
    const colorSum = new Float32Array(n * 3), colorCount = new Float32Array(n);
    this.pointMuscles = Array.from({ length: n }, () => []);  // músculos externos que tocam cada ponto
    this.counts = { soft: 0, rigid: 0, muscle: 0 };

    header.voxels.forEach((v, vi) => {
      const mat = v[8];
      if (mat === 1) this.counts.soft++; else if (mat === 2) this.counts.rigid++; else this.counts.muscle++;
      for (const f of FACES) {
        if (occupied.has(`${v[10] + f.dir[0]},${v[11] + f.dir[1]},${v[12] + f.dir[2]}`)) continue;  // face interna
        const q = f.c.map((c) => v[c]);
        quads.push(q);
        const col = MATERIAL_COLOR[mat];
        for (const p of q) {
          colorSum[p * 3] += col.r; colorSum[p * 3 + 1] += col.g; colorSum[p * 3 + 2] += col.b;
          colorCount[p] += 1;
          if (mat === 3 && !this.pointMuscles[p].includes(vi)) this.pointMuscles[p].push(vi);
        }
      }
    });
    this.baseColor = new Float32Array(n * 3);
    for (let p = 0; p < n; p++) {
      const c = Math.max(colorCount[p], 1);
      this.baseColor[p * 3] = colorSum[p * 3] / c;
      this.baseColor[p * 3 + 1] = colorSum[p * 3 + 1] / c;
      this.baseColor[p * 3 + 2] = colorSum[p * 3 + 2] / c;
    }

    this.sub = buildSubdivision(n, quads, levels);
    this.geometry = new THREE.BufferGeometry();
    this.geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array(this.sub.count * 3), 3).setUsage(THREE.DynamicDrawUsage));
    this.geometry.setAttribute('color', new THREE.BufferAttribute(new Float32Array(this.sub.count * 3), 3).setUsage(THREE.DynamicDrawUsage));
    this.geometry.setIndex(new THREE.BufferAttribute(this.sub.triangles, 1));
    this.mesh = new THREE.Mesh(this.geometry, sharedMaterial(jelly));
    this.mesh.castShadow = true;
    this.mesh.receiveShadow = true;
    this.mesh.frustumCulled = false;  // a geometria muda todo quadro

    this.raw = new Float32Array(n * 3);     // posições simuladas (antes da subdivisão)
    this.rawCol = new Float32Array(n * 3);  // cor por ponto simulado (base + brilho)
    this.com = new THREE.Vector3();         // centro de massa do último quadro [m, coordenadas da simulação]
  }

  /** Ativação do músculo de fase `phase` no instante t (mesma fórmula do OpenLoopController). */
  activation(t, phase) {
    const h = this.header;
    let ramp = 0;
    if (t > h.settleTime) {
      const u = (t - h.settleTime) / h.rampTime;
      ramp = u >= 1 ? 1 : u * u * (3 - 2 * u);
    }
    return ramp * Math.sin(2 * Math.PI * h.frequency * t + phase);
  }

  /** Centro de massa: massa igual em todos os voxels e 1/8 em cada canto → média dos cantos de todos os voxels. */
  computeCom(pos, out = this.com) {
    let x = 0, y = 0, z = 0;
    const vox = this.header.voxels;
    for (const v of vox) {
      for (let c = 0; c < 8; c++) { const p = v[c] * 3; x += pos[p]; y += pos[p + 1]; z += pos[p + 2]; }
    }
    const m = vox.length * 8;
    return out.set(x / m, y / m, z / m);
  }

  /**
   * Atualiza pele e cores para as posições em `this.raw` no instante t (a tela preenche `raw` antes).
   * @param {Float32Array|null} brain  só para bichos COM CÉREBRO: o estado do cérebro naquele quadro (wasm/live.cpp, brainState():
   *        [fx, fz, cmx, cmy, cmz, chão, passo, nº de amostras, faixa de visão..., δ de cada voxel]). Com ele, o músculo brilha pela
   *        contração EFETIVA (a mesma conta de OpenLoopController::scaleWithDelta: seno + δ, limitado) e ganha um tom ciano
   *        proporcional a |δ| (o quanto o cérebro desvia o músculo do ritmo). Sem ele, nada muda.
   */
  refresh(t, brain = null) {
    const posAttr = this.geometry.attributes.position;
    applyStencils(this.sub, this.raw, posAttr.array);
    posAttr.needsUpdate = true;
    this.geometry.computeVertexNormals();

    const col = this.rawCol, base = this.baseColor, vox = this.header.voxels;
    // A ativação depende só da fase do voxel: calcula uma vez por voxel de músculo, e não por ponto.
    if (!this._act || this._act.length !== vox.length) this._act = new Float32Array(vox.length);
    if (!this._dev || this._dev.length !== vox.length) this._dev = new Float32Array(vox.length);
    const dOff = brain ? 8 + brain[7] : 0;   // onde começam os δ no vetor do cérebro
    for (let i = 0; i < vox.length; i++) {
      if (vox[i][8] !== 3) continue;
      if (brain) {
        const h = this.header, d = brain[dOff + i];
        const sn = Math.sin(2 * Math.PI * h.frequency * t + vox[i][9]);
        const v = Math.min(Math.max(1, sn), Math.max(Math.min(-1, sn), sn + d));   // clip(sen + δ, min(−1, sen), max(1, sen))
        let ramp = 0;
        if (t > h.settleTime) { const u = (t - h.settleTime) / h.rampTime; ramp = u >= 1 ? 1 : u * u * (3 - 2 * u); }
        this._act[i] = Math.max(0, -ramp * v);
        this._dev[i] = Math.abs(d);
      } else {
        this._act[i] = Math.max(0, -this.activation(t, vox[i][9]));
        this._dev[i] = 0;
      }
    }
    for (let p = 0; p < this.n; p++) {
      let glow = 0, dev = 0;
      const ms = this.pointMuscles[p];
      for (let k = 0; k < ms.length; k++) { glow += this._act[ms[k]]; dev += this._dev[ms[k]]; }
      if (ms.length) { glow /= ms.length; dev /= ms.length; }
      const tint = Math.min(1, dev / 1.5);   // ciano = desvio do ritmo (o cérebro agindo)
      col[p * 3] = base[p * 3] + GLOW_COLOR.r * glow * 0.5;
      col[p * 3 + 1] = base[p * 3 + 1] + GLOW_COLOR.g * glow * 0.5 + 0.35 * tint;
      col[p * 3 + 2] = base[p * 3 + 2] + GLOW_COLOR.b * glow * 0.5 + 0.5 * tint;
    }
    const colAttr = this.geometry.attributes.color;
    applyStencils(this.sub, col, colAttr.array);
    colAttr.needsUpdate = true;
    this.computeCom(this.raw);
    this.topY = this.computeTopY(this.raw);
  }

  /**
   * Altura (y local) do ponto mais alto do corpo. As telas de prova ancoram a etiqueta do bicho um pouco acima dele:
   * com uma âncora de altura fixa, a etiqueta de um bicho baixo caía sobre o bicho de trás (inspeção 04/12, M2).
   */
  computeTopY(pos) {
    let top = -Infinity;
    for (const v of this.header.voxels) for (let c = 0; c < 8; c++) { const y = pos[v[c] * 3 + 1]; if (y > top) top = y; }
    return top;
  }

  dispose() { this.geometry.dispose(); }
}
