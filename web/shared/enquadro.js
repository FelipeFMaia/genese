// =============================================================================
// enquadro.js — Enquadramento de câmera por "caixa no espaço da câmera" (Duelo e Corrida)
// -----------------------------------------------------------------------------
// Problema (inspeção de 03/12, N1 e N2): as câmeras mediam só a abertura em x e miravam o z MÉDIO dos bichos. Como a
// câmera olha em diagonal, a diferença em z vira altura na tela, e nada disso entrava na distância; além disso a área
// livre do quadro não descontava o placar (no alto) nem a barra de controles (embaixo), e um bicho que andava de
// lado puxava o z médio para um campo vazio.
//
// Aqui o enquadramento é feito de verdade, com a projeção em perspectiva:
//   1. a base da câmera atual: `d` = direção do alvo até a câmera, `right = fwd × cima`, `up = right × fwd`;
//   2. cada bicho vira quatro pontos (o pé, 0,6 m à frente e atrás dele, e a "etiqueta", 1,6 m acima), com uma folga lateral em metros;
//   3. o ponto P sai na tela em NDC x = (P−T)·right / (tanH·prof) e y = (P−T)·up / (tanV·prof), com
//      prof = D + (P−T)·fwd (D = distância da câmera ao alvo T). Exigimos |x| ≤ SEGURO_X e y dentro de
//      [yBaixo, yAlto], a janela livre medida nos elementos da página (placar e título no alto, barra embaixo);
//   4. a distância mínima sai direto dessas desigualdades (lineares em D); o alvo T é escolhido para a caixa cair no
//      centro da janela livre, e como T e D dependem um do outro, repete-se 4 vezes (converge em 2).
//
// Quando a distância necessária passa do teto (bando muito aberto), o grupo encolhe, um bicho de cada vez, do
// último colocado para o líder (o placar mostra o resto), com histerese para a câmera não ficar alternando.
// =============================================================================
import * as THREE from 'three';

const UP = new THREE.Vector3(0, 1, 0);
const _fwd = new THREE.Vector3(), _right = new THREE.Vector3(), _up = new THREE.Vector3(), _p = new THREE.Vector3();

/**
 * Janela livre da tela, em coordenadas NDC (y: −1 embaixo, +1 em cima), descontando o que cobre o palco.
 * @param {HTMLElement[]} topo    elementos presos ao alto (título, placar): a janela começa abaixo do mais baixo
 * @param {HTMLElement[]} baixo   elementos presos ao pé (barra, régua): a janela termina acima do mais alto
 * @param {number} H altura do palco em pixels
 * @param {number} margem folga em pixels entre a janela e esses elementos
 */
export function janelaLivre(topo, baixo, H, margem = 14) {
  let yTop = 54 + 8, yBot = H - 8;     // 54 px = barra de navegação do site
  for (const el of topo) {
    if (!el || el.hidden || el.classList.contains('hidden')) continue;
    const r = el.getBoundingClientRect();
    if (r.height > 0 && r.width > 0) yTop = Math.max(yTop, r.bottom + margem);
  }
  for (const el of baixo) {
    if (!el || el.hidden || el.classList.contains('hidden')) continue;
    const r = el.getBoundingClientRect();
    if (r.height > 0 && r.width > 0) yBot = Math.min(yBot, r.top - margem);
  }
  // Janela mínima (25% da altura) quando o resto cobre quase tudo. A janela cresce PARA CIMA, mantendo o pé: o que cobre o
  // pé (barra, painel do resultado) é opaco e esconde o bicho, enquanto o que está no alto (título, placar) é mais fácil de
  // contornar. Antes ela crescia para os dois lados e entrava atrás do painel do resultado (inspeção 04/12, M1).
  const minimo = H * 0.25;
  if (yBot - yTop < minimo) {
    yTop = Math.max(54 + 8, yBot - minimo);
    if (yBot - yTop < minimo) yBot = yTop + minimo;
  }
  return { yAlto: 1 - (2 * yTop) / H, yBaixo: 1 - (2 * yBot) / H };
}

/**
 * Distância, em pixels, da borda de baixo da tela até o topo do mais alto dos elementos presos ao pé (barra, régua),
 * mais uma folga. Serve para encostar o painel "Resultado" logo acima deles (CSS `--res-b`), em vez de no meio da tela,
 * onde cobria o vencedor (inspeção 04/12, M1).
 */
export function alturaAteTopo(elementos, folga = 12) {
  let topo = window.innerHeight;
  for (const el of elementos) {
    if (!el || el.hidden || el.classList.contains('hidden')) continue;
    const r = el.getBoundingClientRect();
    if (r.height > 0 && r.width > 0) topo = Math.min(topo, r.top);
  }
  return Math.round(window.innerHeight - topo + folga);
}

/**
 * Calcula o alvo e a distância da câmera para enquadrar os bichos.
 * @param {THREE.PerspectiveCamera} camera
 * @param {THREE.Vector3} alvoAtual  `controls.target` (só dá a direção da câmera; a base sai de camera.position − alvo)
 * @param {Array<{x:number,z:number}>} bichos  centro de massa no mundo (x, z) de cada bicho a enquadrar
 * @param {{yAlto:number,yBaixo:number}} janela  a janela livre (ver `janelaLivre`)
 * @param {{folgaX?:number, altura?:number, seguroX?:number, piso?:number}} op  folgaX: meia largura de um bicho em metros (padrão 0,8);
 *        altura: altura da etiqueta acima do chão (padrão 1,6); seguroX: fração da meia largura da tela (padrão 0,86);
 *        piso: distância mínima da câmera ao alvo em metros (padrão 3)
 * @returns {{x:number,z:number,dist:number}} novo alvo (y = 0,6) e a distância câmera–alvo que enquadra todos
 */
export function enquadrar(camera, alvoAtual, bichos, janela, op = {}) {
  const piso = op.piso ?? 3, folgaX = op.folgaX ?? 0.8, altura = op.altura ?? 1.6, seguroX = op.seguroX ?? 0.86;
  _fwd.copy(alvoAtual).sub(camera.position).normalize();          // da câmera para o alvo
  _right.crossVectors(_fwd, UP).normalize();
  _up.crossVectors(_right, _fwd).normalize();
  const tanV = Math.tan((camera.fov * Math.PI) / 360), tanH = tanV * camera.aspect;
  const yAlto = Math.max(janela.yAlto, 0.1), yBaixo = Math.min(janela.yBaixo, -0.1);   // a janela contém o centro da tela
  const yMeio = (yAlto + yBaixo) / 2;
  // pontos a enquadrar (pé e etiqueta de cada bicho), com os índices (a, b, c) = (direita, cima, frente)
  const pts = [];
  // pé: o centro e os pontos 0,6 m à frente e atrás (em z; o corpo tem ~1 m de lado e o mais próximo da câmera aparece
  // MAIS BAIXO que o centro: sem isso ele caía atrás da barra de controles); topo: o centro, na altura da etiqueta
  for (const q of bichos) for (const [y, dz] of [[0.0, 0], [0.0, 0.6], [0.0, -0.6], [altura, 0]]) {
    _p.set(q.x, y, q.z + dz);
    pts.push({ a: _p.dot(_right), b: _p.dot(_up), c: _p.dot(_fwd) });
  }
  if (!pts.length) return { x: alvoAtual.x, z: alvoAtual.z, dist: camera.position.distanceTo(alvoAtual) };
  const aMin = Math.min(...pts.map((p) => p.a)) - folgaX, aMax = Math.max(...pts.map((p) => p.a)) + folgaX;
  const bMin = Math.min(...pts.map((p) => p.b)), bMax = Math.max(...pts.map((p) => p.b));
  const aC = (aMin + aMax) / 2, bC = (bMin + bMax) / 2;
  // Distância: para cada ponto, |x_ndc| ≤ seguroX e y_ndc ∈ [yBaixo, yAlto]. O alvo T fica em (a, b) = (aC, bT) com
  // bT = bC − yMeio·tanV·D (assim a caixa cai no centro da janela livre); o ponto de T no mundo (y = 0,6) sai de um
  // sistema 2×2 em (x, z), e a profundidade de cada ponto é D + (c − cT). Cada desigualdade é linear em D; como T e D
  // dependem um do outro, repete-se algumas vezes.
  const y0 = 0.6;
  const rx = _right.x, rz = _right.z, ux = _up.x, uz = _up.z, uy = _up.y;   // right.y = 0 por construção (right = fwd × cima)
  const det = rx * uz - rz * ux;
  const alvoDe = (bT) => {
    if (Math.abs(det) < 1e-6) return { x: bichos.reduce((s, q) => s + q.x, 0) / bichos.length, z: bichos.reduce((s, q) => s + q.z, 0) / bichos.length };
    const B = bT - uy * y0;
    return { x: (aC * uz - rz * B) / det, z: (rx * B - ux * aC) / det };
  };
  let D = Math.max(camera.position.distanceTo(alvoAtual), 3), T = alvoDe(bC);
  for (let it = 0; it < 4; it++) {
    const bT = bC - yMeio * tanV * D;
    T = alvoDe(bT);
    const cT = T.x * _fwd.x + y0 * _fwd.y + T.z * _fwd.z;
    let need = piso;   // piso (m): bichos pequenos não pedem uma câmera colada
    for (const p of pts) {
      const dc = p.c - cT;
      // x: |a − aC| + folga ≤ seguroX·tanH·(D + dc)
      need = Math.max(need, (Math.abs(p.a - aC) + folgaX) / (seguroX * tanH) - dc);
      // y: (b − bT) / (tanV·(D + dc)) tem de ficar entre yBaixo (<0) e yAlto (>0)
      const db = p.b - bT;
      need = Math.max(need, db >= 0 ? db / (tanV * yAlto) - dc : -db / (tanV * -yBaixo) - dc);
    }
    D = need;
  }
  return { x: T.x, z: T.z, dist: D };
}

/**
 * Escolhe quantos bichos entram no quadro (os N primeiros do ranque, de todos até só o líder): o maior grupo cuja
 * distância necessária cabe no teto `dmax`. Para um grupo MAIOR que o atual voltar, exige caber em 85% do teto (histerese: sem
 * isso a câmera alternava de grupo a cada quadro quando o bando oscilava no limite).
 * @param {Array} ranque  bichos do 1º ao último (já sem desclassificados); cada item é {x, z} do mundo
 * @param {(g:Array)=>{x:number,z:number,dist:number}} calc  enquadramento de um grupo (ver `enquadrar`)
 * @param {number} dmax  distância máxima desejada da câmera (m)
 * @param {{n:number}} estado  guarda o tamanho do grupo atual entre quadros (começa com {n: Infinity})
 */
export function escolherGrupo(ranque, calc, dmax, estado) {
  for (let n = ranque.length; n >= 1; n--) {   // do bando inteiro até só o líder: o maior grupo que cabe
    const r = calc(ranque.slice(0, n));
    const limite = n > estado.n ? 0.85 * dmax : dmax;
    if (r.dist <= limite || n === 1) { estado.n = n; return { ...r, n }; }
  }
}
