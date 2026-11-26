// =============================================================================
// varrer_pistas.mjs — Roda campeões em várias pistas (WASM, no Node) para ESCOLHER a pista da demonstração
// -----------------------------------------------------------------------------
//   node analysis/varrer_pistas.mjs web/data/campeoes_terreno.json --seeds 1:12 [--spec calibrada-espelhada]
//
// Para cada semente de pista e cada campeão, simula os 20 s com o MESMO código do site (web/viewer/wasm) e imprime
// |dx|, obstáculos vencidos e a validade. Serve para escolher a semente que vai em `pista_sugerida` do manifesto
// (experiments/site_campeoes_terreno.json): uma pista em que os campeões do terreno se saem bem e a diferença
// entre TR e TR0 aparece. A escolha é editorial e deve ser declarada como tal (não é um resultado do experimento).
// Cada simulação leva ~6 s.
// =============================================================================
import init from '../web/viewer/wasm/genese-live.mjs';
import fs from 'fs';

const arq = process.argv[2];
const opt = (k, d) => { const i = process.argv.indexOf(k); return i >= 0 ? process.argv[i + 1] : d; };
const [lo, hi] = opt('--seeds', '1:12').split(':').map(Number);
const spec = opt('--spec', 'calibrada-espelhada');
const M = await init();
const d = JSON.parse(fs.readFileSync(arq, 'utf8'));
console.log(`pista ${spec}; sementes ${lo}..${hi}`);
console.log('semente  ' + d.campeoes.map((c) => c.chave.padEnd(30)).join(''));
for (let seed = lo; seed <= hi; seed++) {
  const cols = [];
  for (const c of d.campeoes) {
    const L = new M.LiveCreature(JSON.stringify(c.genoma), c.avaliacao.grade, c.avaliacao.duracao, seed, spec, c.avaliacao.regra_velocidade);
    if (!L.ok()) { cols.push(('erro').padEnd(30)); continue; }
    while (L.step(30)) {}
    const r = JSON.parse(L.result()); L.delete();
    cols.push((r.valid ? `${r.fitness.toFixed(2)} m, ${r.obstacles} obst.` : `invalido (${r.reason})`).padEnd(30));
  }
  console.log(String(seed).padEnd(9) + cols.join(''));
}
