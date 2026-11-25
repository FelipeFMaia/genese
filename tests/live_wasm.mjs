// =============================================================================
// live_wasm.mjs — O modo AO VIVO do site (LiveCreature, wasm/live.cpp) dá a mesma nota que o nativo
// -----------------------------------------------------------------------------
// Carrega o MESMO módulo que o navegador usa (web/viewer/wasm/genese-live.mjs), simula cada genoma
// de um .jsonl até o fim, na planície ou numa pista de semente N, e imprime, no formato do
// `genese-detcheck`, "genoma i valido=V nota=N" com 17 dígitos. tests/determinism_wasm.sh compara
// com a saída nativa: qualquer diferença de 1 bit aparece. Confere também que, com pista, o
// cabeçalho traz o terreno (é o que o visualizador desenha).
// Uso: node tests/live_wasm.mjs arquivo.jsonl [máx=2] [duração=20] [semente da pista=0] [regra=legacy|v2] [TrackSpec=padrao|calibrada|espelhada|calibrada-espelhada]
// =============================================================================
import fs from 'node:fs';
import init from '../web/viewer/wasm/genese-live.mjs';

const [file, maxArg = '2', durArg = '20', trackArg = '0', rule = 'legacy', spec = 'padrao'] = process.argv.slice(2);
const max = Number(maxArg), duration = Number(durArg), track = Number(trackArg);
const M = await init();
let n = 0;
for (const line of fs.readFileSync(file, 'utf8').split('\n')) {
  if (n >= max || !line.trim()) continue;
  const i = line.indexOf('"genome":');
  if (i < 0) continue;
  // O texto do genoma é o resto da linha (como no leitor nativo); o JSON.parse/stringify garante que o
  // site, que faz o mesmo, recebe exatamente o mesmo genoma.
  const genome = JSON.parse(line.slice(i + 9).replace(/\}\s*$/, ''));
  const c = new M.LiveCreature(JSON.stringify(genome), 10, duration, track, spec, rule);
  if (!c.ok()) {
    // Corpo inviável (vazio ou sem músculo): o nativo (Evolution::evaluateOne) devolve inválido, nota 0.
    if (c.error() === 'corpo vazio' || c.error() === 'sem músculo') {
      console.log(`genoma ${n} valido=0 nota=0` + (track > 0 ? ' obst=0 maxx=0' : ''));
      c.delete(); n++; continue;
    }
    console.error('erro:', c.error()); process.exit(1);
  }
  const header = JSON.parse(c.header());
  if (track > 0 && !(header.terrain && header.terrain.height.length > 0 && header.terrain.seed === track)) {
    console.error('o cabeçalho ao vivo não traz o terreno da pista', track); process.exit(1);
  }
  while (c.step(60)) { /* simula até o fim */ }
  const r = JSON.parse(c.result());
  console.log(`genoma ${n} valido=${r.valid ? 1 : 0} nota=${fmt(r.fitness)}` + (track > 0 ? ` obst=${r.obstacles} maxx=${fmt(r.maxComX)}` : ''));  // na pista, também os obstáculos e o maior x
  c.delete();
  n++;
}
/// %.17g do C: até 17 dígitos significativos, sem zeros à direita, expoente como no printf.
function fmt(x) {
  if (x === 0) return '0';
  let s = Math.abs(x) < 1e-4 ? x.toExponential(16) : x.toPrecision(17);  // %g passa a notação científica abaixo de 1e-4
  if (s.includes('e')) {
    let [m, e] = s.split('e');
    if (m.includes('.')) m = m.replace(/0+$/, '').replace(/\.$/, '');
    const sign = e[0] === '-' ? '-' : '+';
    e = e.replace(/^[+-]/, '');
    return `${m}e${sign}${e.padStart(2, '0')}`;
  }
  if (s.includes('.')) s = s.replace(/0+$/, '').replace(/\.$/, '');
  return s;
}
