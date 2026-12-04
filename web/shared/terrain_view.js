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

/** Quanto a faixa pintada de uma raia pode se afastar do centro dela para seguir o bicho (m). */
const DERIVA_MAX = 0.45;

/**
 * Faz a raia i acompanhar o bicho de lado (eixo z). O relevo da física só depende de x (H(x)): o chão simulado é
 * infinito em z, e a raia desenhada, não (3,2 m de largura). Um bicho que deriva de lado (a nota da pista só conta
 * |dx|, então nada o impede) saía da laje desenhada e parecia andar no vazio (03/12, página Cérebro). Mover a laje
 * em z sob o bicho é fiel à física, porque transladar o chão em z não muda nada.
 *
 * `z` é SEMPRE a coordenada z do MUNDO do bicho (não a local do grupo: o grupo pode estar girado em yaw, e o z local
 * então mistura avanço e deriva; era o defeito I1 da inspeção de 03/12). Em conjuntos criados por buildWideTrack, o
 * que se move é a FAIXA PINTADA da raia (o chão é uma peça só e não anda); `k` (0 a 1) suaviza o movimento.
 */
export function followLane(set, i, z, k = 1) {
  if (set?.stripes) {
    const s = set.stripes[i];
    // A faixa só acompanha o bicho até DERIVA_MAX m do centro da raia (inspeção 03/12, N7: sem limite, as faixas dos
    // vizinhos se cruzavam e a cor da raia deixava de identificar o dono). Quem marca a posição exata do bicho é o
    // anel no chão sob ele (`followMark`), que nunca sai de baixo dele.
    if (s) {
      const alvo = Math.max(set.zs[i] - DERIVA_MAX, Math.min(set.zs[i] + DERIVA_MAX, z));
      s.position.z += (alvo - s.position.z) * k;
    }
    return;
  }
  const lane = set?.group?.children?.[i];
  if (lane) lane.position.z = z;
}

/**
 * Chão LARGO e contínuo, com as raias só PINTADAS (planície e pista com obstáculos das páginas Corrida e Duelo).
 *
 * Por que não uma laje por raia: o chão da física é infinito em z, e o bicho deriva de lado (e, na planície, é girado em
 * yaw para correr para +x). Lajes estreitas que andam atrás de cada bicho mostram a lateral e se afastam umas das
 * outras (inspeção de 03/12, I1). Aqui existe UMA laje que cobre `halfWidth` metros para cada lado, sem raias
 * separadas; cada raia é uma faixa fina e translúcida, na cor do bicho, que segue o z do mundo dele (followLane),
 * colada ao relevo H(x) (a faixa some sob um degrau e não flutua sobre um buraco). A linha de largada é uma só e
 * atravessa todas as raias.
 *
 * `flat` = planície: não desenha laje nenhuma (o chão do palco, `stage.ground`, já é a grade contínua) e as faixas
 * são retas.
 * @returns {{group: THREE.Group, zs: number[], stripes: THREE.Object3D[], marks: THREE.Group[], x0: number, x1: number}}
 */
export function buildWideTrack(terrain, lanes, { stripeWidth = 1.1, spacing = 1.75, topMat, sideMat, bottom = BOTTOM, colors = [], flat = false, halfWidth = 40 } = {}) {
  const group = new THREE.Group();
  const x0 = terrain.x0, x1 = terrain.x0 + terrain.height.length * terrain.cell;
  if (!flat) {
    const slab = buildLane(terrain, halfWidth * 2, topMat, sideMat, bottom);
    group.add(slab.top, slab.sides);
  }
  // Geometria das faixas: um quad por trecho que não é buraco, 4 mm acima do topo (como a antiga linha de largada).
  const pos = [], nor = [];
  const h = terrain.height, cell = terrain.cell, hw = stripeWidth / 2;
  const xa0 = flat ? -200 : x0;   // na planície a faixa é longa: não acaba à vista
  if (flat) {
    for (const p of [[xa0, 0, hw], [200, 0, hw], [200, 0, -hw], [xa0, 0, hw], [200, 0, -hw], [xa0, 0, -hw]]) { pos.push(p[0], 0.004, p[2]); nor.push(0, 1, 0); }
  } else {
    for (let i = 0; i < h.length;) {
      let j = i + 1;
      while (j < h.length && h[j] === h[i]) j++;
      if (h[i] > bottom + 1e-6) {
        const xa = x0 + i * cell, xb = x0 + j * cell, y = h[i] + 0.004;
        for (const p of [[xa, hw], [xb, hw], [xb, -hw], [xa, hw], [xb, -hw], [xa, -hw]]) { pos.push(p[0], y, p[1]); nor.push(0, 1, 0); }
      }
      i = j;
    }
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  geo.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
  const zs = [], stripes = [];
  for (let i = 0; i < lanes; i++) {
    const z = (i - (lanes - 1) / 2) * spacing;
    zs.push(z);
    const mat = new THREE.MeshBasicMaterial({ color: colors[i] ?? '#7cf3e1', transparent: true, opacity: 0.16, depthWrite: false, fog: true });
    const m = new THREE.Mesh(geo, mat);
    m.position.z = z;
    m.renderOrder = 1;
    // Na planície, fio nas duas bordas: dá a "cara" de raia pintada (o miolo é quase transparente).
    if (flat) {
      for (const sgn of [-1, 1]) {
        const edge = new THREE.Mesh(new THREE.PlaneGeometry(400, 0.025), new THREE.MeshBasicMaterial({ color: colors[i] ?? '#7cf3e1', transparent: true, opacity: 0.55, depthWrite: false }));
        edge.rotation.x = -Math.PI / 2;
        edge.position.set(0, 0.006, sgn * hw);
        edge.renderOrder = 2;
        m.add(edge);
      }
    }
    group.add(m);
    stripes.push(m);
  }
  // Marca de cada bicho: um anel (e um disco translúcido) na cor da raia, no chão, sob o centro de massa. É o que liga o
  // bicho à etiqueta e ao placar mesmo quando ele sai da faixa ou passa por cima de outra (inspeção 03/12, N7).
  const marks = [];
  const ringGeo = new THREE.RingGeometry(0.5, 0.62, 48), discGeo = new THREE.CircleGeometry(0.5, 48);
  for (let i = 0; i < lanes; i++) {
    const cor = colors[i] ?? '#7cf3e1';
    const mark = new THREE.Group();
    const ring = new THREE.Mesh(ringGeo, new THREE.MeshBasicMaterial({ color: cor, transparent: true, opacity: 0.7, depthWrite: false }));
    const disc = new THREE.Mesh(discGeo, new THREE.MeshBasicMaterial({ color: cor, transparent: true, opacity: 0.14, depthWrite: false }));
    for (const m of [ring, disc]) { m.rotation.x = -Math.PI / 2; m.renderOrder = 3; mark.add(m); }
    mark.visible = false;     // aparece quando o bicho tem posição (followMark)
    group.add(mark);
    marks.push(mark);
  }
  // Linha de largada: UMA só, atravessando todas as raias (as pistas espelhadas largam em x = 0), discreta.
  const span = Math.max(lanes * spacing + 8, 14);
  const start = new THREE.Mesh(new THREE.PlaneGeometry(0.05, span), new THREE.MeshBasicMaterial({ color: '#ffffff', transparent: true, opacity: 0.3, depthWrite: false }));
  start.rotation.x = -Math.PI / 2;
  start.position.set(0, 0.006, 0);
  start.renderOrder = 2;
  group.add(start);
  return { group, zs, stripes, marks, x0, x1, wide: true, height: terrain.height, cell, flat };
}

/**
 * Põe o anel do bicho i no chão sob o centro de massa (x, z do MUNDO), na altura do relevo naquele x (some sobre um
 * buraco). Sem suavização: o anel tem de ficar exatamente sob o bicho.
 */
export function followMark(set, i, x, z) {
  const m = set?.marks?.[i];
  if (!m) return;
  let y = 0;
  if (!set.flat) {
    const idx = Math.floor((x - set.x0) / set.cell);
    const h = set.height[Math.max(0, Math.min(set.height.length - 1, idx))];
    if (!(h > -0.5)) { m.visible = false; return; }
    y = h;
  }
  m.visible = true;
  m.position.set(x, y + 0.008, z);
}

/** Libera as geometrias de um conjunto de raias. */
export function disposeLanes(set) {
  if (!set) return;
  set.group.traverse((o) => { if (o.geometry) o.geometry.dispose(); });
}
