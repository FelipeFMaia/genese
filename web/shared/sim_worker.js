// =============================================================================
// sim_worker.js — Web Worker que simula UMA criatura com o núcleo C++ em WebAssembly
// -----------------------------------------------------------------------------
// É o mesmo contrato do viewer/live_worker.js, com um parâmetro a mais (`speedRule`):
//
//   entrada : {source, resolution, duration, trackSeed, trackSpec, speedRule}
//             source     texto JSON do genoma (ou nome de uma criatura feita à mão)
//             trackSeed  0 = planície; > 0 = a pista com obstáculos dessa semente
//             trackSpec  "padrao" | "calibrada" | "espelhada" | "calibrada-espelhada" (wasm/live.cpp)
//             speedRule  "legacy" (rodadas até 22/11) ou "v2" (o detector de velocidade das rodadas do terreno):
//                        TEM de ser a regra da rodada que gerou o genoma, senão a nota do navegador diverge.
//   saída   : {type:'header', header}          voxels, nº de pontos, ritmo, terreno
//             {type:'frames', times, frames}   lotes de quadros (30 por segundo simulado)
//             {type:'done', result}            nota e métricas finais (as mesmas da CPU)
//             {type:'error', message}
//
// Roda fora da thread da tela (a animação não trava) e SEM freio: simula o mais rápido que a máquina deixar,
// e a tela decide quanto já pode mostrar (ver sim_client.js). O .wasm é o mesmo do visualizador (../viewer/wasm).
// =============================================================================
import init from '../viewer/wasm/genese-live.mjs';

const ready = init();  // carrega e compila o .wasm uma vez por worker

onmessage = async (e) => {
  const { source, resolution = 10, duration = 20, trackSeed = 0, trackSpec = 'padrao', speedRule = 'legacy' } = e.data;
  try {
    const M = await ready;
    const c = new M.LiveCreature(source, resolution, duration, trackSeed, trackSpec, speedRule);
    if (!c.ok()) {
      postMessage({ type: 'error', message: c.error() });
      c.delete();
      return;
    }
    postMessage({ type: 'header', header: JSON.parse(c.header()) });

    // Quadro inicial (t = 0) e depois 1 a cada 2 passos de 1/60 s (30 fps), como o gravador de replays.
    let times = [0], frames = [c.positions().slice()];
    let lastPost = performance.now();
    let more = true;
    while (more) {
      more = c.step(2);
      times.push(c.time());
      frames.push(c.positions().slice());  // cópia: a vista da memória do WASM muda no próximo passo
      // Lotes de ~100 ms de trabalho: poucas mensagens, buffers transferidos (sem cópia extra).
      if (!more || performance.now() - lastPost > 100) {
        postMessage({ type: 'frames', times, frames }, frames.map((f) => f.buffer));
        times = [];
        frames = [];
        lastPost = performance.now();
      }
    }
    postMessage({ type: 'done', result: JSON.parse(c.result()) });
    c.delete();
  } catch (err) {
    postMessage({ type: 'error', message: String(err && err.message ? err.message : err) });
  }
};
