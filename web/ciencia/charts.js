// =============================================================================
// charts.js — Gráficos SVG feitos à mão (sem biblioteca) para a página Ciência
// -----------------------------------------------------------------------------
// Três tipos, todos a partir dos números COMO TEXTO que vêm de web/data/ciencia.json (cópias dos relatórios):
//   - pontos   : uma fileira por série, um ponto por semente, traço na mediana (comparar braços sem esconder a dispersão)
//   - halteres : "de → para" por linha (antes e depois)
//   - barras   : grupos de barras horizontais
// Os textos são lidos com a vírgula decimal ("8,16") e mostrados do jeito que vieram: nada é recalculado nem arredondado
// aqui (a posição no gráfico usa o número; o rótulo usa o texto original).
// Cada gráfico é um <svg> com viewBox fixo (escala com a largura) e um atributo data-anim que a página usa para
// animar a entrada quando o gráfico aparece na tela.
// =============================================================================
const NS = 'http://www.w3.org/2000/svg';
let W = 720;                   // largura do viewBox
const X0 = 14;
let X1 = W - 22;               // área do eixo (muda com a largura do viewBox: ver `layout`)

/**
 * Escolhe a largura do viewBox. No celular (tela de até 640 px) os gráficos "pontos" continuam largos (640 px mínimos, com
 * rolagem lateral), mas "halteres" e "barras" são desenhados num viewBox estreito (360) que CABE na caixa sem rolar: antes,
 * os números das pontas (valor final, legenda, rótulo da barra) saíam da caixa e só apareciam rolando (inspeção 04/12, M6).
 * Decidido na hora de desenhar; o CSS limita a largura do gráfico estreito se a tela girar depois.
 * @returns {boolean} true se o layout é o estreito
 */
function layout(compactavel) {
  const estreito = compactavel && typeof matchMedia === 'function' && matchMedia('(max-width: 640px)').matches;
  W = estreito ? 360 : 720;
  X1 = W - 22;
  return estreito;
}

/** "−0,08" → −0.08 (o relatório usa o sinal de menos tipográfico e a vírgula decimal). */
export const num = (s) => parseFloat(String(s).replace('−', '-').replace(',', '.'));

function el(tag, attrs = {}, parent = null, text = null) {
  const e = document.createElementNS(NS, tag);
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
  if (text !== null) e.textContent = text;
  if (parent) parent.appendChild(e);
  return e;
}

/** Eixo horizontal com grade vertical suave e rótulos. Devolve a função valor → x. */
function axis(svg, [lo, hi], passo, y0, y1, unidade) {
  const sx = (v) => X0 + ((v - lo) / (hi - lo)) * (X1 - X0);
  const decimals = passo < 1 ? 1 : 0;
  for (let v = Math.ceil(lo / passo - 1e-9) * passo; v <= hi + 1e-9; v += passo) {
    const x = sx(v);
    el('line', { x1: x, x2: x, y1: y0, y2: y1, class: 'grid' }, svg);
    el('text', { x, y: y1 + 15, class: 'tick', 'text-anchor': 'middle' }, svg, v.toFixed(decimals).replace('.', ',') + (unidade && Math.abs(v - hi) < 1e-9 ? ' ' + unidade : ''));
  }
  el('line', { x1: X0, x2: X1, y1: y1, y2: y1, class: 'axis' }, svg);
  return sx;
}

/** Fileira por série. linhas: [{rotulo, cor, valores:[texto], mediana:texto, rotulo_mediana}] */
export function pontos(p) {
  layout(false);
  const rowH = 58, top = 6, n = p.linhas.length;
  const H = top + n * rowH + 26;
  const svg = el('svg', { viewBox: `0 0 ${W} ${H}`, class: 'chart', 'data-anim': '1', role: 'img', 'aria-label': p.titulo });
  const sx = axis(svg, p.dominio, p.passo, top, top + n * rowH, p.unidade);
  p.linhas.forEach((ln, i) => {
    const y = top + i * rowH;
    const g = el('g', { class: 'row', style: `--d:${i * 120}ms` }, svg);
    el('text', { x: X0, y: y + 14, class: 'rlabel fixo' }, g, ln.rotulo);   // 'fixo': no celular fica preso à borda esquerda da caixa rolável (ciencia.js)
    const cy = y + 38;
    el('line', { x1: X0, x2: X1, y1: cy, y2: cy, class: 'track' }, g);
    const vals = ln.valores.map((t) => ({ t, v: num(t) }));
    // Desloca verticalmente os pontos muito próximos, para não esconderem uns aos outros.
    const order = [...vals].sort((a, b) => a.v - b.v);
    const OFFS = [0, 9, -9, 18, -18, 27];   // até 6 pontos empilhados (valores iguais ou muito próximos); descem primeiro: não encostam no rótulo da mediana acima
    order.forEach((d, k) => {
      // quantos pontos anteriores estão a menos de 12 px: cada um desloca este um degrau na vertical
      d.row = order.slice(0, k).filter((q) => sx(d.v) - sx(q.v) < 12).length % OFFS.length;
    });
    vals.forEach((d, k) => {
      const c = el('circle', { cx: sx(d.v), cy: cy + OFFS[d.row], r: 6.5, fill: ln.cor, class: 'dot', style: `--k:${k}` }, g);
      el('title', {}, c, `${d.t}${p.unidade ? ' ' + p.unidade : ''}`);
    });
    if (ln.mediana) {
      const mx = sx(num(ln.mediana));
      el('line', { x1: mx, x2: mx, y1: cy - 17, y2: cy + 17, stroke: ln.cor, class: 'med' }, g);
      // O valor da mediana vai alinhado à direita, na linha do rótulo: nunca colide com o nome da série.
      el('text', { x: X1, y: y + 14, class: 'mval', 'text-anchor': 'end', fill: ln.cor }, g, `${ln.rotulo_mediana ?? 'mediana'} ${ln.mediana}`);
    }
  });
  return svg;
}

/** "de → para" por linha. */
export function halteres(p) {
  const estreito = layout(true);
  const rowH = 46, top = 24, n = p.linhas.length;   // o rótulo da linha fica ACIMA dela (e preso à borda no celular: N12)
  const H = top + n * rowH + 28;
  const svg = el('svg', { viewBox: `0 0 ${W} ${H}`, class: 'chart' + (estreito ? ' compacto' : ''), 'data-anim': '1', role: 'img', 'aria-label': p.titulo });
  const labW = 70;   // folga à esquerda do eixo (só para o valor "de" à esquerda do primeiro ponto)
  const lo = p.dominio[0], hi = p.dominio[1];
  const sx = (v) => labW + ((v - lo) / (hi - lo)) * (X1 - labW - 40);
  const decimals = p.passo < 1 ? 1 : 0;
  for (let v = Math.ceil(lo / p.passo - 1e-9) * p.passo; v <= hi + 1e-9; v += p.passo) {
    el('line', { x1: sx(v), x2: sx(v), y1: top - 8, y2: top + n * rowH, class: 'grid' }, svg);
    el('text', { x: sx(v), y: top + n * rowH + 15, class: 'tick', 'text-anchor': 'middle' }, svg, v.toFixed(decimals).replace('.', ',') + (Math.abs(v - hi) < 1e-9 ? ' ' + p.unidade : ''));
  }
  // Legenda no canto: bolinha azul = "de", bolinha verde = "para".
  // (no layout estreito a legenda começa na borda esquerda, e o segundo item vem logo depois do texto do primeiro)
  const xDe = estreito ? X0 + 5 : X1 - 250;
  const xPara = estreito ? xDe + 16 + p.de_rotulo.length * 6.8 + 14 : X1 - 110;
  el('circle', { cx: xDe, cy: 8, r: 5, fill: '#8aa4ff' }, svg);
  el('text', { x: xDe + 10, y: 12, class: 'mval', fill: '#8aa4ff' }, svg, p.de_rotulo);
  el('circle', { cx: xPara, cy: 8, r: 5, fill: '#7cf3e1' }, svg);
  el('text', { x: xPara + 10, y: 12, class: 'mval', fill: '#7cf3e1' }, svg, p.para_rotulo);
  p.linhas.forEach((ln, i) => {
    const y = top + i * rowH + rowH * 0.68;
    const g = el('g', { class: 'row', style: `--d:${i * 110}ms` }, svg);
    el('text', { x: X0, y: y - 15, class: 'rlabel small fixo' }, g, ln.rotulo);
    const a = sx(num(ln.de)), b = sx(num(ln.para));
    el('line', { x1: a, x2: b, y1: y, y2: y, stroke: '#7cf3e1', 'stroke-width': 3, class: 'bar-grow', 'stroke-linecap': 'round' }, g);
    el('circle', { cx: a, cy: y, r: 6, fill: '#8aa4ff', class: 'dot' }, g);
    el('circle', { cx: b, cy: y, r: 6.5, fill: '#7cf3e1', class: 'dot' }, g);
    // Rótulos nos lados de FORA dos dois pontos: se o valor DIMINUI (para < de), o "de" vai à direita e o "para" à esquerda
    // (senão os dois números se sobrepõem quando os pontos estão perto).
    const sobe = b >= a;
    el('text', { x: sobe ? a - 11 : a + 12, y: y + 4, class: 'vlabel', 'text-anchor': sobe ? 'end' : 'start' }, g, ln.de);
    el('text', { x: sobe ? b + 12 : b - 11, y: y + 4, class: 'vlabel', 'text-anchor': sobe ? 'start' : 'end' }, g, ln.para);
  });
  return svg;
}

/** Grupos de barras horizontais. grupos: [{rotulo, barras:[{rotulo, valor:texto, cor}]}] */
export function barras(p) {
  const estreito = layout(true);
  const barH = 20, gap = 6, gpad = 24;
  const labW = p.grupos.some((g) => g.barras.some((b) => b.rotulo)) ? (estreito ? 76 : 96) : 0;
  let H = 6;
  p.grupos.forEach((g) => { H += gpad + g.barras.length * (barH + gap); });
  H += 22;
  const svg = el('svg', { viewBox: `0 0 ${W} ${H}`, class: 'chart' + (estreito ? ' compacto' : ''), 'data-anim': '1', role: 'img', 'aria-label': p.titulo });
  const lo = p.dominio[0], hi = p.dominio[1];
  const x0 = X0 + labW, x1 = X1 - 64;   // 64 px à direita da maior barra: o rótulo do valor (ex.: "5,88 famílias") cabe aqui
  const sx = (v) => x0 + ((v - lo) / (hi - lo)) * (x1 - x0);
  let y = 6;
  p.grupos.forEach((g, gi) => {
    el('text', { x: X0, y: y + 14, class: 'glabel' }, svg, g.rotulo);
    y += gpad;
    g.barras.forEach((b, bi) => {
      const grp = el('g', { class: 'row', style: `--d:${(gi * 2 + bi) * 110}ms` }, svg);
      if (b.rotulo) el('text', { x: X0, y: y + 14, class: 'rlabel small' }, grp, b.rotulo);
      el('rect', { x: x0, y, width: Math.max(2, sx(num(b.valor)) - x0), height: barH, rx: 4, fill: b.cor, class: 'bar-x' }, grp);
      el('text', { x: sx(num(b.valor)) + 8, y: y + 14.5, class: 'vlabel' }, grp, b.valor + (p.unidade && p.unidade !== 'famílias' ? ' ' + p.unidade : ''));
      y += barH + gap;
    });
  });
  return svg;
}

export const CHARTS = { pontos, halteres, barras };
