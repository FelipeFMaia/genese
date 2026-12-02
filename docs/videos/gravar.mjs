// =============================================================================
// gravar.mjs — Grava os vídeos do site (MP4) quadro a quadro, com o chrome-headless-shell e o ffmpeg
// -----------------------------------------------------------------------------
//   source ~/.nvm/nvm.sh  (Node 22)   # com o servidor do site no ar:  python3 -m http.server -d web 8765
//   nice -n 10 node docs/videos/gravar.mjs <alvo> [--fps 24] [--w 1280] [--h 720] [--max N] [--out docs/videos/arquivo.mp4]
//
// Por que quadro a quadro: o headless usa SwiftShader (renderização por software), que não anda em tempo real. Então as páginas
// têm um MODO GRAVAÇÃO (?video=1) em que NADA anda sozinho: o gravador manda "avance 1/fps segundo" (window.__cerebro.advance,
// window.__duelo.seek, window.__inicio.seek) e depois tira a foto. O vídeo sai em tempo real a `fps` quadros por segundo, mesmo que
// cada quadro tenha levado segundos para ser desenhado. A simulação é a de verdade (WebAssembly), e não uma gravação de tela de
// um replay: o que está no vídeo é o que o navegador calcula.
//
// Alvos:
//   recordista   o campeão de 36,17 m (id 38418, geração 1.410) correndo 20 s na planície (página Duelo com um bicho só)
//   duelo        três bichos na pista com obstáculos nº 5: o do terreno, o que treinou no plano e o com cérebro
//   cerebro      o bicho com cérebro (página Cérebro): cérebro ligado → olhos tapados → cérebro desligado → ligado de novo
//   abertura     a abertura do site: o recordista correndo com a câmera girando
// =============================================================================
import { abrir } from './cdp.mjs';
import { spawn } from 'child_process';
import path from 'path';
import { fileURLToPath } from 'url';

const aqui = path.dirname(fileURLToPath(import.meta.url));
const arg = (k, d) => { const i = process.argv.indexOf(k); return i >= 0 ? process.argv[i + 1] : d; };
const alvo = process.argv[2];
const fps = Number(arg('--fps', 24)), W = Number(arg('--w', 1280)), H = Number(arg('--h', 720)), maxFrames = Number(arg('--max', 1e9));
const BASE = arg('--base', 'http://localhost:8765');

/** Cada alvo: url, expressão de "pronto", duração [s] e o roteiro: função (b, i, t) chamada antes de cada foto. */
const ALVOS = {
  recordista: {
    url: `${BASE}/duelo/?bichos=LG_lim_s17&auto=1&video=1&solo=1`, pronto: 'window.__duelo?.ready()', duracao: 23, saida: 'recordista.mp4',
    async quadro(b, i, t) { return duelo(b, t); },
  },
  duelo: {
    url: `${BASE}/duelo/?bichos=TR_s12_id6174,TR0_s12_id13024,CF_cerebro_s12_id10161&pista=5&auto=1&video=1`, pronto: 'window.__duelo?.ready()', duracao: 27, saida: 'duelo.mp4',
    async quadro(b, i, t) { return duelo(b, t); },
  },
  cerebro: {
    url: `${BASE}/cerebro/?bicho=CF_cerebro_s12_id10161&pista=5&video=1`, pronto: 'window.__cerebro?.ready()', duracao: 36, saida: 'cerebro.mp4',
    // roteiro: 0–9 s cérebro ligado · 9–18 s olhos tapados · 18–27 s cérebro desligado · 27–36 s ligado de novo
    async quadro(b, i, t) {
      const marcos = [[9, 1], [18, 8], [27, 0]];
      for (const [ts, mask] of marcos) if (i === Math.round(ts * fps)) await b.avaliar(`window.__cerebro.setMask(${mask})`);
      await b.avaliar(`window.__cerebro.advance(${1 / fps})`);
    },
  },
  abertura: {
    url: `${BASE}/?video=1`, pronto: 'window.__inicio?.ready()', duracao: 24, saida: 'abertura.mp4',
    async quadro(b, i, t) { await b.avaliar(`window.__inicio.advance(${1 / fps})`); },
  },
};

/** Roteiro comum da prova do Duelo: contagem regressiva (3 s) e depois a corrida, quadro a quadro. */
async function duelo(b, t) {
  const CONT = 3.0;   // contagem 3, 2, 1, VAI
  if (t < CONT) {
    const n = Math.ceil(CONT - t - 0.3);
    // só troca o HTML quando o número muda: reatribuir a cada quadro reiniciaria a animação CSS (o número ficaria sempre transparente)
    await b.avaliar(`window.__duelo.seek(0); if (window.__cnt !== ${n}) { window.__cnt = ${n}; document.getElementById('overlay').innerHTML = ${JSON.stringify(n > 0 ? `<div class="count">${n}</div>` : '<div class="count" style="font-size:90px">VAI!</div>')}; }`);
  } else {
    await b.avaliar(`(${t >= CONT + 0.7}) && (document.getElementById('overlay').innerHTML = ''); window.__duelo.seek(${t - CONT})`);
  }
}

const cfg = ALVOS[alvo];
if (!cfg) { console.error('alvos:', Object.keys(ALVOS).join(', ')); process.exit(2); }
const saida = arg('--out', path.join(aqui, cfg.saida));
const total = Math.min(Math.round(cfg.duracao * fps), maxFrames);

const b = await abrir({ w: W, h: H });
const ff = spawn('ffmpeg', ['-y', '-loglevel', 'error', '-f', 'image2pipe', '-framerate', String(fps), '-c:v', 'mjpeg', '-i', '-',
  '-c:v', 'libx264', '-preset', 'medium', '-crf', '20', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', saida], { stdio: ['pipe', 'inherit', 'inherit'] });
try {
  await b.ir(cfg.url);
  console.log('esperando a simulação ficar pronta…');
  if (!(await b.esperar(cfg.pronto, 900))) throw new Error('a página não ficou pronta: ' + b.logs.slice(-5).join(' | '));
  console.log(`gravando ${total} quadros (${(total / fps).toFixed(1)} s a ${fps} fps) → ${saida}`);
  const t0 = Date.now();
  for (let i = 0; i < total; i++) {
    await cfg.quadro(b, i, i / fps);
    const jpg = await b.foto('jpeg', 90);
    if (!ff.stdin.write(jpg)) await new Promise((r) => ff.stdin.once('drain', r));
    if (i % 24 === 0) console.log(`  quadro ${i}/${total}  (${((Date.now() - t0) / 1000 / (i + 1)).toFixed(2)} s por quadro)`);
  }
} finally {
  ff.stdin.end();
  await new Promise((r) => ff.on('close', r));
  if (b.logs.length) console.log('console da página:\n' + b.logs.slice(-6).join('\n'));
  await b.fechar();
}
console.log('pronto:', saida);
