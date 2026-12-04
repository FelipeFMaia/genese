// =============================================================================
// nav.js — Barra de navegação das páginas do site
// -----------------------------------------------------------------------------
// Estrutura do site (PROJETO_TECNICO §11, adaptada ao que existe hoje):
//   /             Abertura: o recordista andando ao vivo + a trilha dos recordistas da evolução
//   /corrida/     Corrida de fantasmas: vários campeões na MESMA pista, simulados no navegador (WASM)
//   /ciencia/     Ciência: os resultados medidos (gráficos de dados versionados)
//   /viewer/      Replays e criaturas ao vivo, uma de cada vez (as feitas à mão, linhagens, zoológicos)
//   /gallery/     Galeria de corpos de CPPNs aleatórias (sem física)
// `root` é o caminho relativo da página até a pasta web/ ("./", "../").
// =============================================================================
export function mountNav(active, root = './') {
  const items = [
    ['inicio', 'Abertura', root],
    ['corrida', 'Corrida', root + 'corrida/'],
    ['duelo', 'Duelo', root + 'duelo/'],
    ['cerebro', 'Cérebro', root + 'cerebro/'],
    ['ciencia', 'Ciência', root + 'ciencia/'],
    ['viewer', 'Replays', root + 'viewer/'],
    ['gallery', 'Galeria', root + 'gallery/'],
  ];
  const nav = document.createElement('nav');
  nav.className = 'nav';
  nav.innerHTML = `<a class="brand" href="${root}">GÊNESE</a>` +
    items.map(([k, label, href]) => `<a class="item${k === active ? ' on' : ''}" href="${href}">${label}</a>`).join('');
  document.body.prepend(nav);
  // No celular a barra rola na horizontal: leva o item da página atual para o meio (antes ele podia ficar cortado na
  // borda, "Ga" em vez de "Galeria"; inspeção 03/12, N11). Repete quando as fontes chegam (a largura dos itens muda).
  const centrar = () => {
    const on = nav.querySelector('.item.on');
    if (on && nav.scrollWidth > nav.clientWidth) nav.scrollLeft = Math.max(0, on.offsetLeft - (nav.clientWidth - on.offsetWidth) / 2);
  };
  centrar();
  window.addEventListener('load', centrar);
  document.fonts?.ready.then(centrar);
}
