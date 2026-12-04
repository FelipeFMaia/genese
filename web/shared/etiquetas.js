// =============================================================================
// etiquetas.js — Posiciona as etiquetas flutuantes dos bichos sem deixar uma cobrir a outra
// -----------------------------------------------------------------------------
// Cada bicho tem uma etiqueta HTML ("2 Bolota · 1,2 m") ancorada na tela, um pouco acima do corpo. Na largada todos
// estão no mesmo x, e as etiquetas se encavalavam (inspeção de 03/12, I6). Aqui, depois de projetar as âncoras, as
// etiquetas são ordenadas de baixo para cima na tela e cada uma que bater numa já colocada é empurrada para cima,
// logo acima dela. Não há layout do navegador no meio (o tamanho vem de uma estimativa pelo número de caracteres:
// fonte monoespaçada de 11 px), então custa quase nada por quadro.
//
// Inspeção de 03/12, N6: as etiquetas passavam por cima do placar e do título e saíam pela borda da tela. Agora cada
// etiqueta é (1) mantida dentro da tela (x entre metade da largura + 6 px e W − isso; y abaixo da barra de navegação) e
// (2) apagada (opacidade 0,15) quando a caixa dela cruza um dos elementos de `evitar` (placar, título): o bicho continua
// identificado pelo anel colorido no chão.
// =============================================================================

/**
 * @param {Array<{el: HTMLElement, x: number, y: number}>} itens  âncora em pixels da tela (centro da base da etiqueta)
 *        e o elemento; `el.textContent` já deve estar com o texto atual
 * @param {{largura?:number, evitar?:HTMLElement[]}} op  largura da tela em px (0 = sem limite lateral) e os elementos
 *        (placar, título) sob os quais a etiqueta fica apagada
 */
export function empilharEtiquetas(itens, { largura = 0, evitar = [] } = {}) {
  const H = 24, GAP = 3, TOPO = 58;
  const caixas = [];
  const retangulos = retangulosDe(evitar);
  // De baixo para cima na tela (y maior primeiro): quem está mais perto da câmera fica no lugar; os outros sobem.
  const ordem = [...itens].sort((a, b) => b.y - a.y);
  for (const it of ordem) {
    const w = it.el.textContent.length * 6.7 + 38;
    // dentro da tela na horizontal (se a etiqueta for mais larga que a tela, fica centrada)
    const x = largura > w + 12 ? Math.min(largura - w / 2 - 6, Math.max(w / 2 + 6, it.x)) : it.x;
    let y = Math.max(it.y, TOPO + H);
    for (let tentativa = 0; tentativa < itens.length + 1; tentativa++) {
      const bate = caixas.find((c) => Math.abs(c.x - x) < (c.w + w) / 2 && y > c.y - c.h - GAP && y - H < c.y + GAP);
      if (!bate) break;
      y = bate.y - bate.h - GAP;    // logo acima da que atrapalha
    }
    caixas.push({ x, y, w, h: H });
    it.el.style.transform = `translate(${x}px, ${y}px) translate(-50%, -100%)`;
    // sob o placar ou o título: quase invisível (e volta ao normal ao sair de lá)
    const cruza = retangulos.some((r) => x + w / 2 > r.left && x - w / 2 < r.right && y > r.top && y - H < r.bottom);
    it.el.style.opacity = cruza ? '0.15' : '';
  }
}

// Retângulos dos elementos a evitar, remedidos a cada 300 ms (o placar muda de tamanho raramente; medir todo quadro
// forçaria o navegador a recalcular o layout).
let _cache = { t: -1e9, el: null, r: [] };
function retangulosDe(evitar) {
  const agora = performance.now();
  if (_cache.el !== evitar || agora - _cache.t > 300) {
    const r = [];
    for (const el of evitar) {
      if (!el || el.hidden || el.classList.contains('hidden')) continue;
      const b = el.getBoundingClientRect();
      if (b.width > 0 && b.height > 0) r.push({ left: b.left - 4, right: b.right + 4, top: b.top - 4, bottom: b.bottom + 4 });
    }
    _cache = { t: agora, el: evitar, r };
  }
  return _cache.r;
}
