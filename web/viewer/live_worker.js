// =============================================================================
// live_worker.js — Simula uma criatura AO VIVO no navegador (Web Worker + WASM)
// -----------------------------------------------------------------------------
// Roda fora da thread da tela, para a animação não travar. Recebe o genoma (ou
// o nome de uma criatura feita à mão), cria um LiveCreature no módulo WASM
// (wasm/live.cpp, o MESMO código C++ da evolução) e devolve à tela:
//   {type:'header', header}           voxels, nº de pontos, ritmo dos músculos
//   {type:'frames', times, frames}    lotes de quadros (30 por segundo simulado)
//   {type:'done', result}             nota e métricas finais (iguais às da CPU)
//   {type:'error', message}
// Para trocar de criatura, a tela simplesmente encerra este worker e cria outro.
// =============================================================================
import init from './wasm/genese-live.mjs';

const ready = init();  // carrega e compila o .wasm uma vez

onmessage = async (e) => {
  const { source, resolution = 10, duration = 20 } = e.data;
  const M = await ready;
  const c = new M.LiveCreature(source, resolution, duration);
  if (!c.ok()) {
    postMessage({ type: 'error', message: c.error() });
    c.delete();
    return;
  }
  postMessage({ type: 'header', header: JSON.parse(c.header()) });

  // Quadro inicial (t = 0) e depois 1 a cada 2 passos de 1/60 s (= 30 fps), como
  // o gravador de replays (core/eval/evaluate.hpp, Recorder).
  let times = [0], frames = [c.positions().slice()];
  let lastPost = performance.now();
  let more = true;
  while (more) {
    more = c.step(2);
    times.push(c.time());
    frames.push(c.positions().slice());  // cópia: a vista da memória do WASM muda no próximo passo
    // Envia em lotes de ~100 ms de trabalho: menos mensagens, e a tela recebe
    // quadros com folga. Os buffers são transferidos (sem cópia extra).
    if (!more || performance.now() - lastPost > 100) {
      postMessage({ type: 'frames', times, frames }, frames.map((f) => f.buffer));
      times = [];
      frames = [];
      lastPost = performance.now();
    }
  }
  postMessage({ type: 'done', result: JSON.parse(c.result()) });
  c.delete();
};
