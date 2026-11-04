// =============================================================================
// subdivision.js — Pele suave por subdivisão de Catmull-Clark com "estênceis"
// -----------------------------------------------------------------------------
// A superfície da criatura é feita de quadriláteros (faces externas dos voxels).
// Catmull-Clark (1978) refina cada quad em 4, puxando os vértices para a média
// dos vizinhos. Depois de 2 níveis, a caixa vira uma superfície lisa e orgânica.
//
// Truque de desempenho: a TOPOLOGIA da pele nunca muda durante a simulação, só
// as posições. Cada vértice refinado é uma combinação linear FIXA dos pontos
// simulados (um "estêncil"). Calculamos os estênceis uma vez, ao carregar, e a
// cada quadro fazemos só  refinado = S · pontos  (multiplicação esparsa).
//
// Regras (Catmull-Clark):
//   ponto de face   f = média dos 4 cantos
//   ponto de aresta e = (v1 + v2 + f1 + f2) / 4        (aresta com 2 faces)
//                   e = (v1 + v2) / 2                  (borda/não-manifold: vinco)
//   vértice         v' = (F + 2R + (n-3)P) / n         (F: média dos pontos de face,
//                                                       R: média dos pontos médios das
//                                                       arestas, n: valência)
//                   v' = P                             (vértice em aresta não-manifold)
// Arestas "não-manifold" aparecem quando dois voxels se tocam só por uma aresta;
// tratá-las como vinco evita buracos e auto-interseções.
// =============================================================================

/** Vetor esparso: Map(índiceDoPontoOriginal → peso). */
function add(target, src, w) {
  for (const [i, a] of src) target.set(i, (target.get(i) ?? 0) + a * w);
}

/**
 * Um nível de Catmull-Clark simbólico.
 * @param {Map[]} verts  estênceis dos vértices atuais
 * @param {number[][]} quads  faces (4 índices em verts, anti-horário visto de fora)
 * @returns {{verts: Map[], quads: number[][]}}
 */
function subdivideOnce(verts, quads) {
  const nv = verts.length;
  // --- pontos de face ---
  const facePts = quads.map((q) => {
    const m = new Map();
    for (const v of q) add(m, verts[v], 0.25);
    return m;
  });
  // --- arestas: mapa (min,max) → {faces, id} ---
  const edges = new Map();
  const key = (a, b) => (a < b ? a * 1e7 + b : b * 1e7 + a);
  quads.forEach((q, fi) => {
    for (let k = 0; k < 4; k++) {
      const a = q[k], b = q[(k + 1) % 4];
      const kk = key(a, b);
      if (!edges.has(kk)) edges.set(kk, { a, b, faces: [] });
      edges.get(kk).faces.push(fi);
    }
  });
  const vertEdges = Array.from({ length: nv }, () => []);
  const vertFaces = Array.from({ length: nv }, () => []);
  quads.forEach((q, fi) => q.forEach((v) => vertFaces[v].push(fi)));
  const crease = new Uint8Array(nv);  // 1 se o vértice toca aresta não-manifold
  for (const e of edges.values()) {
    vertEdges[e.a].push(e); vertEdges[e.b].push(e);
    if (e.faces.length !== 2) { crease[e.a] = 1; crease[e.b] = 1; }
  }
  // --- pontos de aresta ---
  const newVerts = [];
  const edgeId = new Map();
  for (const [kk, e] of edges) {
    const m = new Map();
    if (e.faces.length === 2) {
      add(m, verts[e.a], 0.25); add(m, verts[e.b], 0.25);
      add(m, facePts[e.faces[0]], 0.25); add(m, facePts[e.faces[1]], 0.25);
    } else {
      add(m, verts[e.a], 0.5); add(m, verts[e.b], 0.5);
    }
    edgeId.set(kk, nv + quads.length + newVerts.length);
    newVerts.push(m);
  }
  // --- vértices originais reposicionados ---
  const movedVerts = verts.map((P, v) => {
    const n = vertEdges[v].length;
    if (crease[v] || n < 3 || vertFaces[v].length !== n) return new Map(P);
    const m = new Map();
    for (const fi of vertFaces[v]) add(m, facePts[fi], 1 / (n * n));          // F/n
    for (const e of vertEdges[v]) { add(m, verts[e.a], 1 / (n * n)); add(m, verts[e.b], 1 / (n * n)); }  // 2R/n
    add(m, P, (n - 3) / n);                                                    // (n-3)P/n
    return m;
  });
  // --- novas faces: cada quad vira 4 ---
  const outQuads = [];
  quads.forEach((q, fi) => {
    const f = nv + fi;
    for (let k = 0; k < 4; k++) {
      const v = q[k];
      const eNext = edgeId.get(key(q[k], q[(k + 1) % 4]));
      const ePrev = edgeId.get(key(q[(k + 3) % 4], q[k]));
      outQuads.push([v, eNext, f, ePrev]);
    }
  });
  return { verts: [...movedVerts, ...facePts, ...newVerts], quads: outQuads };
}

/**
 * Pré-calcula a subdivisão de `levels` níveis.
 * @param {number} numPoints  número de pontos simulados
 * @param {number[][]} quads  faces externas (índices de pontos)
 * @returns {{count, offsets: Uint32Array, indices: Uint32Array, weights: Float32Array, triangles: Uint32Array}}
 *   estênceis em formato CSR e a lista de triângulos da malha refinada.
 */
export function buildSubdivision(numPoints, quads, levels = 2) {
  // Só os pontos que aparecem na superfície viram vértices (os internos não entram).
  const used = [...new Set(quads.flat())].sort((a, b) => a - b);
  const local = new Map(used.map((p, i) => [p, i]));
  let verts = used.map((p) => new Map([[p, 1]]));
  let qs = quads.map((q) => q.map((p) => local.get(p)));
  for (let l = 0; l < levels; l++) ({ verts, quads: qs } = subdivideOnce(verts, qs));

  const offsets = new Uint32Array(verts.length + 1);
  let total = 0;
  verts.forEach((m, i) => { offsets[i] = total; total += m.size; });
  offsets[verts.length] = total;
  const indices = new Uint32Array(total);
  const weights = new Float32Array(total);
  verts.forEach((m, i) => {
    let o = offsets[i];
    for (const [p, w] of m) { indices[o] = p; weights[o] = w; o++; }
  });
  const triangles = new Uint32Array(qs.length * 6);
  qs.forEach((q, i) => triangles.set([q[0], q[1], q[2], q[0], q[2], q[3]], i * 6));
  return { count: verts.length, offsets, indices, weights, triangles };
}

/** Aplica os estênceis: out[v] = Σ w · src[p], para dados com `stride` componentes. */
export function applyStencils(sub, src, out, stride = 3) {
  const { count, offsets, indices, weights } = sub;
  for (let v = 0; v < count; v++) {
    let a = 0, b = 0, c = 0;
    for (let o = offsets[v]; o < offsets[v + 1]; o++) {
      const p = indices[o] * stride, w = weights[o];
      a += src[p] * w; b += src[p + 1] * w; c += src[p + 2] * w;
    }
    out[v * 3] = a; out[v * 3 + 1] = b; out[v * 3 + 2] = c;
  }
}
