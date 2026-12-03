// =============================================================================
// custo.js — Faixa "Quanto custou" da abertura
// -----------------------------------------------------------------------------
// Lê data/custo.json (gerado por `python3 analysis/custo_computacional.py`, que SOMA os runs/*/log.csv de todas as rodadas;
// nada é copiado à mão) e mostra o tamanho do trabalho: rodadas, gerações, avaliações, dias de máquina e dias de vida
// simulada, e o custo por família de experimento. Os números sobem de zero até o valor (contagem animada) quando a faixa
// aparece na tela.
// =============================================================================
const $ = (id) => document.getElementById(id);
const pt = (n, d = 0) => n.toLocaleString('pt-BR', { minimumFractionDigits: d, maximumFractionDigits: d });

async function init() {
  let c;
  try { c = await (await fetch('./data/custo.json')).json(); } catch { return; }
  const t = c.total;
  $('custo').hidden = false;
  $('custo-lead').innerHTML = `Cada avaliação é uma simulação física completa de 20 segundos. Somando todas as rodadas de ${c.periodo.de} a ${c.periodo.ate}, num ${c.hardware}:`;
  const itens = [
    [t.rodadas, 0, 'rodadas (evolução e zoológico)', ''],
    [t.geracoes, 0, 'gerações', ''],
    [t.avaliacoes, 0, 'simulações de 20 s', `${pt(t.avaliacoes / 1e6, 2)} milhões; o mesmo bicho é simulado várias vezes`],
    [t.dias_de_maquina, 1, 'dias de processamento', 'somados entre as rodadas (algumas rodavam em paralelo)'],
    [t.dias_de_vida_simulada, 0, 'dias de vida simulada', `${pt(t.anos_de_vida_simulada, 2)} anos de vida de bichos de gelatina`],
  ];
  $('custo-grid').innerHTML = itens.map(([v, d, rot, sub], i) =>
    `<div class="glass"><span class="big mono" data-v="${v}" data-d="${d}">0</span><span class="lab">${rot}</span><span class="sub">${sub}</span></div>`).join('');
  const maxS = Math.max(...c.familias.map((f) => f.segundos));
  $('custo-fams').innerHTML = '<h3>Onde o tempo foi</h3>' + c.familias.map((f) =>
    `<div class="fam"><span class="nm">${f.familia}</span><span class="bar"><i style="width:${(100 * f.segundos) / maxS}%"></i></span><span class="mono">${pt(f.dias_de_maquina, 1)} d · ${pt(f.avaliacoes)} sim.</span></div>`).join('');
  $('custo-foot').textContent = `Calculado em ${c.calculado_em} por analysis/custo_computacional.py a partir dos log.csv das rodadas` +
    (c.em_andamento.length ? ` (${c.em_andamento.length} ainda em andamento, contadas até agora)` : '') +
    '. "Dias de processamento" é tempo de relógio somado entre as rodadas, não o calendário. Contamos simulações, e não bichos distintos: o mesmo bicho é reavaliado em pistas diferentes.';

  const anima = () => document.querySelectorAll('#custo-grid .big').forEach((el) => {
    const alvo = Number(el.dataset.v), d = Number(el.dataset.d), t0 = performance.now();
    const passo = (now) => {
      const u = Math.min(1, (now - t0) / 1600), e = 1 - Math.pow(1 - u, 3);
      el.textContent = pt(alvo * e, d);
      if (u < 1) requestAnimationFrame(passo);
    };
    requestAnimationFrame(passo);
  });
  if ('IntersectionObserver' in window && !new URLSearchParams(location.search).has('t')) {
    const io = new IntersectionObserver((es) => { if (es[0].isIntersecting) { anima(); io.disconnect(); } }, { threshold: 0.3 });
    io.observe($('custo-grid'));
  } else {
    document.querySelectorAll('#custo-grid .big').forEach((el) => { el.textContent = pt(Number(el.dataset.v), Number(el.dataset.d)); });
  }
}
init();
