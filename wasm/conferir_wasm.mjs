// =============================================================================
// conferir_wasm.mjs — Confere, no Node, que o genese-live.wasm do site reproduz as notas gravadas
// -----------------------------------------------------------------------------
// Usa o MESMO módulo que o navegador carrega (web/viewer/wasm/genese-live.mjs). Dois modos:
//
//  (1) campeões do site (planície, 20 s, regra de velocidade da rodada): compara a nota do WASM com a `nota_n0`
//      gravada em web/data/campeoes.json (reavaliação na CPU em double; tolerância 5e-7 = 6 casas decimais):
//        node wasm/conferir_wasm.mjs campeoes [chave1 chave2 ...]          (sem chaves = todos)
//
//  (2) um genoma de arquivo .jsonl (o formato das populações; uma linha com "id" e "genome"), numa pista de semente
//      pequena, com a TrackSpec e a regra da rodada (para genomas COM CÉREBRO o WASM monta o bicho pela mesma
//      fábrica da evolução). Imprime a nota com 17 dígitos, para comparar com a da CPU nativa
//      (analysis/terreno_cpu.cpp, mesma conta, mesma pista):
//        node wasm/conferir_wasm.mjs genoma arq.jsonl ID SEMENTE [espec=calibrada-espelhada] [regra=v2] [dur=20]
//      SEMENTE 0 = planície. A pista plana espelhada da rodada (`pistas plana` do terreno_cpu) NÃO é a planície: use
//      a semente da pista para comparar com `terreno_cpu --pistas seeds:S`.
// =============================================================================
import init from '../web/viewer/wasm/genese-live.mjs';
import fs from 'fs';
import path from 'path';
import { fileURLToPath } from 'url';

const aqui = path.dirname(fileURLToPath(import.meta.url));
const M = await init();

/** Simula até o fim e devolve {valid, reason, fitness, ...} (a mesma conta do worker do site). */
function simular(source, grade, dur, seed, spec, regra) {
  const L = new M.LiveCreature(source, grade, dur, seed, spec, regra);
  if (!L.ok()) { const e = L.error(); L.delete(); return { valid: false, reason: e, fitness: 0, brain: false }; }
  const brain = L.hasBrain();
  while (L.step(30)) { /* sem freio */ }
  const r = JSON.parse(L.result());
  L.delete();
  return { ...r, brain };
}

const [modo, ...rest] = process.argv.slice(2);
if (modo === 'campeoes') {
  const d = JSON.parse(fs.readFileSync(path.join(aqui, '../web/data/campeoes.json'), 'utf8'));
  const escolha = rest.length ? d.campeoes.filter((c) => rest.includes(c.chave)) : d.campeoes;
  let ok = 0, bad = 0;
  for (const c of escolha) {
    const r = simular(JSON.stringify(c.genoma), c.avaliacao.grade, c.avaliacao.duracao, 0, 'padrao', c.avaliacao.regra_velocidade);
    const igual = r.valid && Math.abs(r.fitness - c.nota_n0) < 5e-7;
    igual ? ok++ : bad++;
    console.log(`${igual ? 'OK ' : 'DIF'} ${c.chave.padEnd(16)} wasm ${r.fitness.toFixed(6)}  gravada ${c.nota_n0.toFixed(6)}  ${r.valid ? '' : r.reason}`);
  }
  console.log(`\n${ok} iguais, ${bad} diferentes (de ${escolha.length})`);
  process.exit(bad ? 1 : 0);
} else if (modo === 'genoma') {
  const [arq, id, seed, spec = 'calibrada-espelhada', regra = 'v2', dur = '20'] = rest;
  const linha = fs.readFileSync(arq, 'utf8').split('\n').find((l) => l.startsWith(`{"id":${id},`));
  if (!linha) { console.error('id não encontrado'); process.exit(2); }
  const genoma = JSON.parse(linha).genome;
  const r = simular(JSON.stringify(genoma), 10, Number(dur), Number(seed), spec, regra);
  console.log(`id ${id} pista ${seed} cérebro=${r.brain} válido=${r.valid} (${r.reason}) nota=${r.fitness.toPrecision(17)} obst=${r.obstacles} maxx=${r.maxComX.toPrecision(17)}`);
} else {
  console.error('uso: conferir_wasm.mjs campeoes [chaves...] | genoma arq.jsonl ID SEMENTE [espec] [regra] [dur]');
  process.exit(2);
}
