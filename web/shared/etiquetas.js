// =============================================================================
// etiquetas.js — Posiciona as etiquetas flutuantes dos bichos sem deixar uma cobrir a outra
// -----------------------------------------------------------------------------
// Cada bicho tem uma etiqueta HTML ("2 Bolota · 1,2 m") ancorada na tela, um pouco acima do corpo. Na largada todos
// estão no mesmo x, e as etiquetas se encavalavam (inspeção de 03/12, I6). Aqui, depois de projetar as âncoras, as
// etiquetas são ordenadas de baixo para cima na tela e cada uma que bater numa já colocada é empurrada para cima,
// logo acima dela. Não há layout do navegador no meio (o tamanho vem de uma estimativa pelo número de caracteres:
// fonte monoespaçada de 11 px), então custa quase nada por quadro.
// =============================================================================

/**
 * @param {Array<{el: HTMLElement, x: number, y: number}>} itens  âncora em pixels da tela (centro da base da etiqueta)
 *        e o elemento; `el.textContent` já deve estar com o texto atual
 */
export function empilharEtiquetas(itens) {
  const H = 24, GAP = 3;
  const caixas = [];
  // De baixo para cima na tela (y maior primeiro): quem está mais perto da câmera fica no lugar; os outros sobem.
  const ordem = [...itens].sort((a, b) => b.y - a.y);
  for (const it of ordem) {
    const w = it.el.textContent.length * 6.7 + 24;
    let y = it.y;
    for (let tentativa = 0; tentativa < itens.length + 1; tentativa++) {
      const bate = caixas.find((c) => Math.abs(c.x - it.x) < (c.w + w) / 2 && y > c.y - c.h - GAP && y - H < c.y + GAP);
      if (!bate) break;
      y = bate.y - bate.h - GAP;    // logo acima da que atrapalha
    }
    caixas.push({ x: it.x, y, w, h: H });
    it.el.style.transform = `translate(${it.x}px, ${y}px) translate(-50%, -100%)`;
  }
}
