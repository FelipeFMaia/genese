// =============================================================================
// ciencia.js — Monta a página Ciência a partir de data/ciencia.json
// -----------------------------------------------------------------------------
// A página não tem nenhum número escrito aqui: tudo vem do JSON (cópias dos relatórios em docs/, verificadas por
// analysis/verificar_ciencia.py). Este arquivo só transforma o JSON em HTML e gráficos SVG (charts.js), liga o
// índice lateral e anima os gráficos quando entram na tela.
// (Havia uma busca opcional por data/ciencia_terreno.json, para o resultado da campanha do terreno entrar sem código novo.
// A campanha terminou e os resultados já estão em ciencia.json; a busca só gerava um 404 no console e foi removida.)
// =============================================================================
import { mountNav } from '../shared/nav.js';
import { CHARTS } from './charts.js';

mountNav('ciencia', '../');
const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;');

async function getJSON(url) {
  const r = await fetch(url);
  if (!r.ok) throw new Error(`${url}: ${r.status}`);
  return await r.json();
}

function fonte(f) { return `Fonte: docs/${f.doc}${f.secao ? ' ' + (f.secao.startsWith('§') ? f.secao : '(' + f.secao + ')') : ''}`; }

function painel(p) {
  const fig = document.createElement('figure');
  fig.className = 'panel glass';
  fig.innerHTML = `<div class="ph"><h4>${esc(p.titulo)}</h4>${p.rotulo_teste ? `<span class="tag">${esc(p.rotulo_teste)}</span>` : ''}</div>` +
    (p.descricao ? `<p class="desc">${esc(p.descricao)}</p>` : '');
  // O SVG vai numa caixa rolável: no celular ele tem largura mínima (ver ciencia.css) para o texto continuar legível, em vez de
  // encolher junto com o viewBox de 720 (texto de ~5 px); a caixa rola na horizontal.
  const box = document.createElement('div');
  box.className = 'chartbox';
  const svg = CHARTS[p.tipo](p);
  box.appendChild(svg);
  fig.appendChild(box);
  if (!svg.classList.contains('compacto')) fig.insertAdjacentHTML('beforeend', '<div class="dica-rolagem">deslize o gráfico para os lados →</div>');   // o layout estreito cabe sem rolar
  if (p.estatistica) fig.insertAdjacentHTML('beforeend', `<div class="stat">${esc(p.estatistica)}</div>`);
  fig.insertAdjacentHTML('beforeend', `<div class="src">${esc(fonte(p.fonte))}</div>`);
  return fig;
}

function secao(s) {
  const sec = document.createElement('section');
  sec.className = 'sec';
  sec.id = s.id;
  sec.innerHTML = `<h2>${esc(s.titulo)}</h2>` + (s.lead ? `<p class="lead">${esc(s.lead)}</p>` : '');
  for (const sub of s.subsecoes ?? []) {
    sec.insertAdjacentHTML('beforeend', `<div class="sub"><h3>${esc(sub.titulo)}</h3><p>${esc(sub.texto)}</p>` +
      (sub.estatistica ? `<div class="stat">${esc(sub.estatistica)}</div>` : '') + `<div class="src">${esc(fonte(sub.fonte))}</div></div>`);
  }
  if (s.paineis?.length) {
    const box = document.createElement('div');
    box.className = 'paineis';
    s.paineis.forEach((p) => box.appendChild(painel(p)));
    sec.appendChild(box);
  }
  if (s.subpaineis?.length) {
    sec.insertAdjacentHTML('beforeend', `<h3 class="subtitulo">${esc(s.subpaineis_titulo ?? '')}</h3><p class="sublead">${esc(s.subpaineis_lead ?? '')}</p>`);
    const box = document.createElement('div');
    box.className = 'paineis tres';
    s.subpaineis.forEach((p) => box.appendChild(painel(p)));
    sec.appendChild(box);
  }
  if (s.leitura) sec.insertAdjacentHTML('beforeend', `<div class="leitura"><b>Leitura.</b> ${esc(s.leitura)}${s.fonte_leitura ? `<div class="src">${esc(fonte(s.fonte_leitura))}</div>` : ''}</div>`);
  return sec;
}

(async function init() {
  const dados = await getJSON('../data/ciencia.json');
  const secoes = dados.secoes;

  // Destaques
  $('destaques').innerHTML = dados.destaques.map((h) => `<div class="dest glass"><div class="v${h.valor.length > 8 ? ' long' : ''}">${esc(h.valor)}<small>${esc(h.unidade)}</small></div>` +
    `<div class="r">${esc(h.rotulo)}</div><div class="d">${esc(h.detalhe)}</div><div class="f">${esc(fonte(h.fonte))}</div></div>`).join('');

  // Seções + índice
  const main = $('conteudo');
  secoes.forEach((s) => main.appendChild(secao(s)));
  const como = document.createElement('section');
  como.className = 'sec'; como.id = 'como-ler';
  como.innerHTML = `<h2>Como ler esta página</h2><div class="glossario">${dados.como_ler.map((g) => `<div class="glass"><b>${esc(g.termo)}</b><p>${esc(g.texto)}</p></div>`).join('')}</div>`;
  main.appendChild(como);
  const toc = $('toc');
  [...secoes.map((s) => [s.id, s.titulo]), ['como-ler', 'Como ler esta página']].forEach(([id, t]) => {
    toc.insertAdjacentHTML('beforeend', `<a href="#${id}" data-id="${id}">${esc(t)}</a>`);
  });
  $('rodape').innerHTML = 'Todos os números desta página são cópias, como texto, dos relatórios em <code>docs/</code> (cada gráfico cita o seu), conferidas por <code>analysis/verificar_ciencia.py</code>. ' +
    'Os dados dos campeões e a corrida estão em <a href="../corrida/">Corrida</a>; o código e o diário de decisões, em <code>docs/DIARIO.md</code>.';

  // Animação de entrada dos gráficos e destaque da seção atual no índice.
  const io = new IntersectionObserver((es) => es.forEach((e) => { if (e.isIntersecting) { e.target.classList.add('in'); io.unobserve(e.target); } }), { threshold: 0.25 });
  document.querySelectorAll('svg[data-anim]').forEach((svg) => io.observe(svg));
  const so = new IntersectionObserver((es) => es.forEach((e) => {
    if (e.isIntersecting) document.querySelectorAll('.toc a').forEach((a) => a.classList.toggle('on', a.dataset.id === e.target.id));
  }), { rootMargin: '-30% 0px -60% 0px' });
  document.querySelectorAll('section.sec').forEach((s) => so.observe(s));
  // No celular os gráficos são mais largos que a caixa e abriam rolados para a ESQUERDA (só a coluna de rótulos à vista, o
  // dado principal fora; inspeção 03/12, N12): abre no meio, onde há rótulo e dado. Repete no resize (rotação do aparelho).
  const centrarGraficos = () => document.querySelectorAll('.chartbox').forEach((b) => { if (b._fixar && b.scrollWidth > b.clientWidth) b.scrollLeft = (b.scrollWidth - b.clientWidth) / 2; else b.scrollLeft = 0;   /* gráficos de barras (rótulo ao lado da barra) abrem na esquerda */ b._fixar?.(); });
  // Os rótulos de linha ('fixo') ficam presos à borda esquerda da caixa enquanto ela rola: o leitor vê o dado e sabe de quem é.
  document.querySelectorAll('.chartbox').forEach((b) => {
    const svg = b.querySelector('svg'), rot = [...b.querySelectorAll('.fixo')];
    if (!rot.length) return;
    const fixar = () => { const k = svg.getBoundingClientRect().width / svg.viewBox.baseVal.width; const dx = b.scrollLeft / k; rot.forEach((t) => t.setAttribute('transform', dx > 0 ? `translate(${dx},0)` : '')); };
    b.addEventListener('scroll', fixar, { passive: true });
    b._fixar = fixar;
  });
  centrarGraficos();
  let larguraAnterior = window.innerWidth;
  window.addEventListener('resize', () => { if (window.innerWidth !== larguraAnterior) { larguraAnterior = window.innerWidth; centrarGraficos(); } });   // a barra de endereço do celular muda só a altura
  window.__cienciaPronta = true;
})();
