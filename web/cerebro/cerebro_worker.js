// =============================================================================
// cerebro_worker.js — Simula UM bicho com cérebro, COM FREIO, para a página "Cérebro"
// -----------------------------------------------------------------------------
// Diferença para o sim_worker.js da corrida: aquele simula o mais rápido possível (a tela toca os quadros prontos). Aqui a
// lesão (desligar o cérebro, tapar os olhos) precisa aparecer NA TELA logo depois do clique, então o worker só simula até o
// instante pedido pela página (`target` = instante exibido + uma folga curta). Assim o que está na tela está a menos de um
// segundo da simulação, e a lesão mexe no bicho que o público está vendo.
//
//   entrada : {type:'init', source, resolution, duration, trackSeed, trackSpec, speedRule}   cria a criatura
//             {type:'target', t}      simule até o instante t [s simulados]
//             {type:'lesion', mask}   1 = visão de pista plana ("olhos tapados"), 8 = δ = 0 ("cérebro desligado"), ...
//   saída   : {type:'header', header}
//             {type:'frames', times, frames, brain}   30 quadros por segundo simulado; brain = estado do cérebro por quadro
//                                                     [fx, fz, cmx, cmy, cmz, chão sob o CM, passo, nº de amostras, faixa, δ por voxel]
//             {type:'done', result}
//             {type:'error', message}
// O núcleo é o MESMO WebAssembly do resto do site (viewer/wasm/genese-live.mjs; wasm/live.cpp).
// =============================================================================
import init from '../viewer/wasm/genese-live.mjs';

const ready = init();
let creature = null, target = 0, pumping = false, mask = 0, finished = true;

async function pump() {
  if (pumping || !creature) return;
  pumping = true;
  let times = [], frames = [], brains = [];
  const flush = () => {
    if (!times.length) return;
    postMessage({ type: 'frames', times, frames, brain: brains }, [...frames.map((f) => f.buffer), ...brains.map((b) => b.buffer)]);
    times = []; frames = []; brains = [];
  };
  while (creature && !finished && creature.time() < target) {
    const more = creature.step(2);   // 2 passos de 1/60 s = 1 quadro de 30 fps (como o gravador de replays)
    times.push(creature.time());
    frames.push(creature.positions().slice());
    brains.push(creature.brainState().slice());
    if (!more) {
      finished = true;
      flush();
      postMessage({ type: 'done', result: JSON.parse(creature.result()) });
      break;
    }
    if (times.length >= 4) { flush(); await new Promise((r) => setTimeout(r, 0)); }   // cede a vez: lesões e novos alvos chegam
  }
  flush();
  pumping = false;
}

onmessage = async (e) => {
  const m = e.data;
  if (m.type === 'init') {
    const M = await ready;
    if (creature) { creature.delete(); creature = null; }
    const c = new M.LiveCreature(m.source, m.resolution ?? 10, m.duration ?? 30, m.trackSeed ?? 0, m.trackSpec ?? 'padrao', m.speedRule ?? 'legacy');
    if (!c.ok()) { postMessage({ type: 'error', message: c.error() }); c.delete(); return; }
    creature = c; finished = false; target = 0; mask = m.lesion ?? mask;
    if (c.hasBrain()) c.setLesion(mask);
    postMessage({ type: 'header', header: JSON.parse(c.header()) });
    // quadro inicial (t = 0)
    postMessage({ type: 'frames', times: [0], frames: [c.positions().slice()], brain: [c.brainState().slice()] });
  } else if (m.type === 'target') {
    target = m.t;
    pump();
  } else if (m.type === 'lesion') {
    mask = m.mask;
    if (creature && creature.hasBrain()) creature.setLesion(mask);   // vale a partir do próximo quadro simulado
  }
};
