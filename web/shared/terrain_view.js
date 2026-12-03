// =============================================================================
// terrain_view.js — Desenha a pista (perfil de altura H(x) da física) como RAIAS paralelas
// -----------------------------------------------------------------------------
// O terreno da simulação (core/physics/terrain.hpp) é um perfil de altura H(x), constante em z (infinito na
// largura). O JSON que vem do WASM traz {x0, cell, height[], obstacles[], mirrored}. Para a corrida, cada bicho
// tem a sua raia: desenhamos a MESMA pista várias vezes, lado a lado em z, com uma faixa escura entre elas.
//
// Cada trecho de células consecutivas de mesma altura vira um bloco; o topo usa o material do chão (com a grade
// procedural) e as laterais, um material de "pedra" mais claro, para degraus, cercas e buracos se destacarem.
// A geometria é construída UMA vez (dois malhas: topo e laterais) e clonada por raia (clone() compartilha a
// geometria): 2 chamadas de desenho por raia, e não uma por bloco.
//
// Na planície (sem pista) a raia é uma laje plana; a "pista" sintética tem altura 0 em todo o comprimento.
// =============================================================================
import * as THREE from 'three';

export const BOTTOM = -1.0;  // fundo dos buracos [m] (como no visualizador); na planície usa-se uma laje mais baixa

/** Terreno sintético para a planície: uma laje plana de `length` metros centrada em x = 0. */
export function flatTerrain(length = 96) {
  return { x0: -length / 2, cell: length, height: [0], obstacles: [], mirrored: 1, seed: 0 };
}

/**
 * Constrói as duas malhas (topo e laterais) de UMA raia, centrada em z = 0 e com largura `width`.
 * @returns {{top: THREE.Mesh, sides: THREE.Mesh, x0: number, x1: number}}
 */
export function buildLane(terrain, width, topMat, sideMat, bottom = BOTTOM) {
  const hw = width / 2;
  const BOT = bottom;
  const topPos = [], topNor = [], sidePos = [], sideNor = [];
  // Um quad (4 cantos, anti-horário visto de fora) como 2 triângulos.
  const quad = (pos, nor, a, b, c, d, n) => {
    for (const p of [a, b, c, a, c, d]) { pos.push(...p); nor.push(...n); }
  };
  const h = terrain.height, cell = terrain.cell;
  for (let i = 0; i < h.length;) {
    let j = i + 1;
    while (j < h.length && h[j] === h[i]) j++;
    const top = h[i];
    if (top > BOT + 1e-6) {  // trecho que não é buraco
      const xa = terrain.x0 + i * cell, xb = terrain.x0 + j * cell;
      quad(topPos, topNor, [xa, top, hw], [xb, top, hw], [xb, top, -hw], [xa, top, -hw], [0, 1, 0]);         // topo
      quad(sidePos, sideNor, [xa, BOT, hw], [xb, BOT, hw], [xb, top, hw], [xa, top, hw], [0, 0, 1]);   // frente (+z)
      quad(sidePos, sideNor, [xb, BOT, -hw], [xa, BOT, -hw], [xa, top, -hw], [xb, top, -hw], [0, 0, -1]);  // fundo (−z)
      quad(sidePos, sideNor, [xb, BOT, hw], [xb, BOT, -hw], [xb, top, -hw], [xb, top, hw], [1, 0, 0]);  // +x
      quad(sidePos, sideNor, [xa, BOT, -hw], [xa, BOT, hw], [xa, top, hw], [xa, top, -hw], [-1, 0, 0]); // −x
    }
    i = j;
  }
  const mk = (pos, nor, mat, cast) => {
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    g.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
    const m = new THREE.Mesh(g, mat);
    m.receiveShadow = true;
    m.castShadow = cast;
    return m;
  };
  return {
    top: mk(topPos, topNor, topMat, false),
    sides: mk(sidePos, sideNor, sideMat, true),
    x0: terrain.x0, x1: terrain.x0 + h.length * cell,
  };
}

/**
 * Monta o conjunto de raias e as devolve num grupo, com a raia i em z = laneZ(i).
 * @param {object} terrain  perfil (do WASM) ou flatTerrain()
 * @param {number} lanes    número de raias
 * @param {object} o        {laneWidth, spacing (distância entre os centros), topMat, sideMat, colors, bottom (fundo da laje)}
 */
export function buildLanes(terrain, lanes, { laneWidth = 2.0, spacing = 2.4, topMat, sideMat, colors = [], bottom = BOTTOM } = {}) {
  const group = new THREE.Group();
  const proto = buildLane(terrain, laneWidth, topMat, sideMat, bottom);
  const zs = [];
  for (let i = 0; i < lanes; i++) {
    const z = (i - (lanes - 1) / 2) * spacing;
    zs.push(z);
    const lane = new THREE.Group();
    lane.position.z = z;
    lane.add(proto.top.clone(), proto.sides.clone());
    // Linha de largada: uma faixa fina na cor da raia, em x = 0 (as pistas espelhadas largam no meio).
    const startMat = new THREE.MeshBasicMaterial({ color: colors[i] ?? '#7cf3e1' });
    const start = new THREE.Mesh(new THREE.PlaneGeometry(0.06, laneWidth), startMat);
    start.rotation.x = -Math.PI / 2;
    start.position.set(0, 0.004, 0);
    lane.add(start);
    group.add(lane);
  }
  return { group, zs, x0: proto.x0, x1: proto.x1 };
}

/**
 * Faz a raia i acompanhar o bicho de lado (eixo z). O relevo da física só depende de x (H(x)): o chão simulado é
 * infinito em z, e a raia desenhada, não (3,2 m de largura). Um bicho que deriva de lado (a nota da pista só conta
 * |dx|, então nada o impede) saía da laje desenhada e parecia andar no vazio (03/12, página Cérebro). Mover a laje
 * em z sob o bicho é fiel à física, porque transladar o chão em z não muda nada.
 */
export function followLane(set, i, z) {
  const lane = set?.group?.children?.[i];
  if (lane) lane.position.z = z;
}

/** Libera as geometrias de um conjunto de raias. */
export function disposeLanes(set) {
  if (!set) return;
  set.group.traverse((o) => { if (o.geometry) o.geometry.dispose(); });
}
