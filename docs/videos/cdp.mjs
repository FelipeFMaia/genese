// =============================================================================
// cdp.mjs — Cliente mínimo do Chrome DevTools Protocol para o chrome-headless-shell do Playwright
// -----------------------------------------------------------------------------
// O Chrome completo trava no WSL (PROJETO_TECNICO §13), e o Playwright não está instalado como módulo; só o binário
// `chrome-headless-shell` (em ~/.cache/ms-playwright). Este arquivo o lança com a porta de depuração aberta e fala com ele
// pelo WebSocket nativo do Node 22: abrir página, rodar JavaScript, tirar foto (PNG/JPEG). É a base de `gravar.mjs` (vídeos)
// e do script de fotos usado nos testes visuais do site.
//   import { abrir } from './cdp.mjs';
//   const b = await abrir({ w: 1280, h: 720, mobile: false });
//   await b.ir('http://localhost:8765/duelo/?...'); await b.esperar('window.__duelo?.ready()'); const png = await b.foto();
//   await b.fechar();
// =============================================================================
import { spawn } from 'child_process';
import fs from 'fs';
import os from 'os';
import path from 'path';

function acharChrome() {
  const base = path.join(os.homedir(), '.cache/ms-playwright');
  const pasta = fs.readdirSync(base).filter((d) => d.startsWith('chromium_headless_shell')).sort().pop();
  return path.join(base, pasta, 'chrome-headless-shell-linux64', 'chrome-headless-shell');
}

export async function abrir({ w = 1280, h = 720, mobile = false, porta = 9333 + Math.floor(Math.random() * 500) } = {}) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'cdp-'));
  const proc = spawn(acharChrome(), ['--no-sandbox', '--password-store=basic', `--user-data-dir=${dir}`, '--use-angle=swiftshader', '--enable-unsafe-swiftshader',
    '--ignore-gpu-blocklist', `--remote-debugging-port=${porta}`, `--window-size=${w},${h}`, '--hide-scrollbars', 'about:blank'], { stdio: 'ignore' });
  let alvos = null;
  for (let i = 0; i < 60 && !alvos; i++) {
    await new Promise((r) => setTimeout(r, 250));
    try { alvos = await (await fetch(`http://127.0.0.1:${porta}/json`)).json(); } catch { /* ainda subindo */ }
  }
  if (!alvos) { proc.kill(); throw new Error('chrome-headless-shell não subiu'); }
  const ws = new WebSocket(alvos.find((t) => t.type === 'page').webSocketDebuggerUrl);
  await new Promise((r, j) => { ws.onopen = r; ws.onerror = j; });
  let id = 0;
  const pend = new Map();
  const logs = [];
  ws.onmessage = (e) => {
    const m = JSON.parse(e.data);
    if (m.id && pend.has(m.id)) { const { r, j } = pend.get(m.id); pend.delete(m.id); m.error ? j(new Error(JSON.stringify(m.error))) : r(m.result); }
    else if (m.method === 'Runtime.consoleAPICalled') logs.push(m.params.args.map((a) => a.value ?? a.description).join(' '));
    else if (m.method === 'Runtime.exceptionThrown') logs.push('EXCEÇÃO: ' + (m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text));
  };
  const cmd = (method, params = {}) => new Promise((r, j) => { const i = ++id; pend.set(i, { r, j }); ws.send(JSON.stringify({ id: i, method, params })); });
  await cmd('Page.enable'); await cmd('Runtime.enable');
  await cmd('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile });
  if (mobile) await cmd('Emulation.setTouchEmulationEnabled', { enabled: true });
  const avaliar = async (expr) => {
    const r = await cmd('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true });
    if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text);
    return r.result.value;
  };
  return {
    cmd, avaliar, logs,
    ir: async (url) => { await cmd('Page.navigate', { url }); await new Promise((r) => setTimeout(r, 600)); },
    /** Espera (até `limite` s) a expressão JS ficar verdadeira; devolve se ficou. */
    async esperar(expr, limite = 120) {
      const t0 = Date.now();
      while (Date.now() - t0 < limite * 1000) {
        try { if (await avaliar(`!!(${expr})`)) return true; } catch { /* página ainda carregando */ }
        await new Promise((r) => setTimeout(r, 400));
      }
      return false;
    },
    /** Foto da página; devolve um Buffer. */
    async foto(formato = 'png', qualidade = 90) {
      const r = await cmd('Page.captureScreenshot', { format: formato, ...(formato === 'jpeg' ? { quality: qualidade } : {}) });
      return Buffer.from(r.data, 'base64');
    },
    async fechar() {
      try { ws.close(); } catch { /* */ }
      const saiu = new Promise((r) => proc.once('exit', r));
      proc.kill('SIGKILL');
      await saiu;
      fs.rmSync(dir, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });   // o Chrome ainda pode estar fechando arquivos
    },
  };
}
