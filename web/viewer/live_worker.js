// =============================================================================
// live_worker.js — Simula uma criatura AO VIVO no navegador (Web Worker + WASM)
// -----------------------------------------------------------------------------
// Roda fora da thread da tela, para a animação não travar. Recebe o genoma (ou
// o nome de uma criatura feita à mão), cria um LiveCreature no módulo WASM
// (wasm/live.cpp, o MESMO código C++ da evolução) e devolve à tela:
//   {type:'header', header}           voxels, nº de pontos, ritmo dos músculos (e o terreno, se houver pista)
//   {type:'frames', times, frames, brain}    lotes de quadros (30 por segundo simulado); `brain` (só com cérebro) = um Float32Array
//                                     por quadro: [fx, fz, cmx, cmy, cmz, chão sob o CM, passo, nº de amostras, faixa de visão, δ por voxel]
//   {type:'done', result}             nota e métricas finais (iguais às da CPU)
//   {type:'error', message}
// Mensagem de entrada: {source, resolution, duration, trackSeed, trackSpec}. trackSeed = 0: planície;
// > 0: a pista com obstáculos dessa semente (a mesma da evolução; wasm/live.cpp). A queda radial do corpo
// já vem dentro do genoma (chave "falloff"): nada a configurar.
// Mensagem {type:'lesion', mask} (só com cérebro): lesões AO VIVO (1 = visão de pista plana, 2 = tato, 4 = mensagens, 8 = δ = 0).
// Para trocar de criatura, a tela simplesmente encerra este worker e cria outro.
// =============================================================================
import init from './wasm/genese-live.mjs';

const ready = init();  // carrega e compila o .wasm uma vez

let creature = null, pendingLesion = 0;

onmessage = async (e) => {
  if (e.data.type === 'lesion') {  // chega entre dois lotes (o laço abaixo cede a vez a cada lote)
    pendingLesion = e.data.mask;
    if (creature) creature.setLesion(pendingLesion);
    return;
  }
  const { source, resolution = 10, duration = 20, trackSeed = 0, trackSpec = 'padrao', speedRule = 'legacy', lesion = 0 } = e.data;
  const M = await ready;
  const c = new M.LiveCreature(source, resolution, duration, trackSeed, trackSpec, speedRule);
  if (!c.ok()) {
    postMessage({ type: 'error', message: c.error() });
    c.delete();
    return;
  }
  creature = c;
  const brain = c.hasBrain();
  if (brain) c.setLesion(pendingLesion || lesion);
  postMessage({ type: 'header', header: JSON.parse(c.header()) });

  // Quadro inicial (t = 0) e depois 1 a cada 2 passos de 1/60 s (= 30 fps), como
  // o gravador de replays (core/eval/evaluate.hpp, Recorder).
  let times = [0], frames = [c.positions().slice()];
  let brains = brain ? [c.brainState().slice()] : null;
  let lastPost = performance.now();
  let more = true;
  while (more) {
    more = c.step(2);
    times.push(c.time());
    frames.push(c.positions().slice());  // cópia: a vista da memória do WASM muda no próximo passo
    if (brain) brains.push(c.brainState().slice());
    // Envia em lotes de ~100 ms de trabalho: menos mensagens, e a tela recebe
    // quadros com folga. Os buffers são transferidos (sem cópia extra).
    if (!more || performance.now() - lastPost > 100) {
      postMessage({ type: 'frames', times, frames, brain: brains }, [...frames.map((f) => f.buffer), ...(brains ? brains.map((b) => b.buffer) : [])]);
      times = [];
      frames = [];
      if (brain) brains = [];
      lastPost = performance.now();
      await new Promise((r) => setTimeout(r, 0));  // cede a vez: assim a mensagem de lesão consegue chegar durante a simulação
    }
  }
  postMessage({ type: 'done', result: JSON.parse(c.result()) });
  creature = null;
  c.delete();
};
