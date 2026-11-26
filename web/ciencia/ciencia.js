// =============================================================================
// ciencia.js — Monta a página Ciência a partir de data/ciencia.json (e, se existir, data/ciencia_terreno.json)
// -----------------------------------------------------------------------------
// A página não tem nenhum número escrito aqui: tudo vem do JSON (cópias dos relatórios em docs/, verificadas por
// analysis/verificar_ciencia.py). Este arquivo só transforma o JSON em HTML e gráficos SVG (charts.js), liga o
// índice lateral e anima os gráficos quando entram na tela.
// Resultado do terreno: se data/ciencia_terreno.json existir, as seções dele (mesmo formato, com `id`) SUBSTITUEM as
// de mesmo id (a seção "terreno" do ciencia.json é um relato do piloto) ou são acrescentadas ao fim.
// =============================================================================
import { mountNav } from '../shared/nav.js';
import { CHARTS } from './charts.js';

mountNav('ciencia', '../');
const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;');

async function getJSON(url, required) {
  try {
    const r = await fetch(url);
    if (!r.ok) throw new Error(r.status);
    return await r.json();
  } catch (e) {
    if (required) throw e;
    return null;  // o arquivo do terreno é opcional
  }
}

function fonte(f) { return `Fonte: docs/${f.doc}${f.secao ? ' ' + (f.secao.startsWith('§') ? f.secao : '(' + f.secao + ')') : ''}`; }

function painel(p) {
  const fig = document.createElement('figure');
  fig.className = 'panel glass';
  fig.innerHTML = `<div class="ph"><h4>${esc(p.titulo)}</h4>${p.rotulo_teste ? `<span class="tag">${esc(p.rotulo_teste)}</span>` : ''}</div>` +
    (p.descricao ? `<p class="desc">${esc(p.descricao)}</p>` : '');
  fig.appendChild(CHARTS[p.tipo](p));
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
  if (s.placeholder && !s._substituida) sec.insertAdjacentHTML('beforeend', `<div class="espera">Resultado da campanha ainda não publicado: assim que existir <code>${esc(s.placeholder)}</code>, ele substitui esta seção, sem mudar o código da página.</div>`);
  return sec;
}

(async function init() {
  const dados = await getJSON('../data/ciencia.json', true);
  const terreno = await getJSON('../data/ciencia_terreno.json', false);
  let secoes = dados.secoes;
  if (terreno) {
    for (const t of terreno.secoes) {
      const i = secoes.findIndex((s) => s.id === t.id);
      if (i >= 0) secoes[i] = { ...t, _substituida: true }; else secoes.push({ ...t, _substituida: true });
    }
  }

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
  window.__cienciaPronta = true;
})();
