// =============================================================================
// viewer_snap.mjs — Abre o visualizador num Chrome sem janela, espera e fotografa
// -----------------------------------------------------------------------------
// Para que serve: testar o visualizador de forma automática, inclusive o modo AO
// VIVO (WASM), que o --screenshot simples do Chrome não consegue esperar (a
// simulação roda num Web Worker e o Chrome "acha" que a página já terminou).
// Ele controla o chrome-headless-shell do Playwright pelo protocolo DevTools,
// espera o campo "fitness final" sair de "simulando…", imprime erros do console
// e salva uma captura. Com ?live=1, o texto final mostra "✓ igual ao gravado"
// quando a nota do navegador bate com a do replay (determinismo D7).
// Uso (servidor ligado: python3 -m http.server -d web 8765):
//   CH=~/.cache/ms-playwright/chromium_headless_shell-*/chrome-headless-shell-linux64/chrome-headless-shell \
//   node tests/viewer_snap.mjs "http://localhost:8765/viewer/?r=X.json&t=8&live=1" saida.png [timeout_s]
// =============================================================================
import { spawn } from 'child_process';
const [url, out, tmax = '120'] = process.argv.slice(2);
const CH = process.env.CH;
const chrome = spawn(CH, ['--no-sandbox', '--password-store=basic', `--user-data-dir=${process.env.TMPDIR ?? "/tmp"}/genese-snap-chrome`,
  '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--window-size=1280,720', '--remote-debugging-port=9333', 'about:blank'],
  { stdio: 'ignore' });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let tabs;
for (let i = 0; i < 50; i++) { try { tabs = await (await fetch('http://127.0.0.1:9333/json/list')).json(); break; } catch { await sleep(200); } }
const ws = new WebSocket(tabs.find((t) => t.type === 'page').webSocketDebuggerUrl);
await new Promise((r) => ws.addEventListener('open', r));
let id = 0; const pend = new Map();
ws.addEventListener('message', (e) => {
  const m = JSON.parse(e.data);
  if (m.id && pend.has(m.id)) { pend.get(m.id)(m.result); pend.delete(m.id); }
  if (m.method === 'Runtime.consoleAPICalled') console.log('console:', m.params.args.map((a) => a.value ?? a.description).join(' '));
  if (m.method === 'Runtime.exceptionThrown') console.log('EXCEÇÃO:', m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
});
const send = (method, params = {}) => new Promise((r) => { const i = ++id; pend.set(i, r); ws.send(JSON.stringify({ id: i, method, params })); });
await send('Runtime.enable'); await send('Page.enable');
await send('Page.navigate', { url });
const t0 = Date.now(); let fit = '';
while (Date.now() - t0 < tmax * 1000) {
  await sleep(1000);
  const r = await send('Runtime.evaluate', { expression: "document.getElementById('s-fit').textContent + ' | t=' + document.getElementById('time').textContent" });
  fit = r?.result?.value ?? '';
  if (fit && !fit.startsWith('simulando') && !fit.startsWith('—')) break;
}
await sleep(1500);
console.log(`após ${((Date.now() - t0) / 1000).toFixed(0)} s: ${fit}`);
const shot = await send('Page.captureScreenshot', { format: 'png' });
(await import('fs')).writeFileSync(out, Buffer.from(shot.data, 'base64'));
ws.close(); chrome.kill();
