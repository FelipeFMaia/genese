// =============================================================================
// sim_client.js — Lado da tela de UMA simulação rodando num Web Worker
// -----------------------------------------------------------------------------
// Cada SimClient cria um worker (sim_worker.js), guarda os quadros que chegam (30 por segundo simulado) e
// responde "onde estavam os pontos no instante t?" interpolando entre dois quadros. Serve à corrida (vários
// SimClient ao mesmo tempo) e à abertura.
//
// Como a simulação costuma andar mais rápido que o tempo real (um bicho de ~150 voxels: ~3× em WebAssembly),
// a tela toca os quadros que JÁ chegaram: `simTime` é até onde a simulação foi, e `rate()` mede a velocidade
// dela (segundos simulados por segundo de relógio) para a corrida saber quando pode largar sem engasgar.
// =============================================================================

export class SimClient {
  /**
   * @param {object} spec  {genome, resolution, duration, trackSeed, trackSpec, speedRule, tag}
   *                       genome: objeto (do campeoes.json) ou texto JSON; ou `name` de uma criatura feita à mão
   * @param {function} onEvent  chamada com ('header' | 'frames' | 'done' | 'error', cliente)
   */
  constructor(spec, onEvent = () => {}) {
    this.spec = spec;
    this.onEvent = onEvent;
    this.header = null;
    this.times = [];
    this.frames = [];
    this.simTime = 0;       // até onde a simulação já chegou [s simulados]
    this.done = false;
    this.result = null;
    this.error = null;
    this.t0 = performance.now();
    this._samples = [];     // (relógio, simTime) para a taxa recente
    this.worker = new Worker(new URL('./sim_worker.js', import.meta.url), { type: 'module' });
    this.worker.onmessage = (e) => this._onMessage(e.data);
    this.worker.onerror = (e) => { this.error = e.message || 'erro no worker'; this.onEvent('error', this); };
    this.worker.postMessage({
      source: spec.genome ? (typeof spec.genome === 'string' ? spec.genome : JSON.stringify(spec.genome)) : spec.name,
      resolution: spec.resolution ?? 10,
      duration: spec.duration ?? 20,
      trackSeed: spec.trackSeed ?? 0,
      trackSpec: spec.trackSpec ?? 'padrao',
      speedRule: spec.speedRule ?? 'legacy',
    });
  }

  _onMessage(m) {
    if (m.type === 'header') {
      this.header = m.header;
      this.onEvent('header', this);
    } else if (m.type === 'frames') {
      for (let i = 0; i < m.times.length; i++) { this.times.push(m.times[i]); this.frames.push(m.frames[i]); }
      this.simTime = this.times[this.times.length - 1];
      const now = performance.now();
      this._samples.push([now, this.simTime]);
      while (this._samples.length > 2 && now - this._samples[0][0] > 2500) this._samples.shift();  // janela de ~2,5 s
      this.onEvent('frames', this);
    } else if (m.type === 'done') {
      this.done = true;
      this.result = m.result;
      this.onEvent('done', this);
    } else if (m.type === 'error') {
      this.error = m.message;
      this.onEvent('error', this);
    }
  }

  /** Velocidade recente da simulação [s simulados por s de relógio]; usa a média desde o início se for pouca amostra. */
  rate() {
    if (this.done) return Infinity;
    const s = this._samples;
    if (s.length >= 2 && s[s.length - 1][0] - s[0][0] > 400) {
      return (s[s.length - 1][1] - s[0][1]) / ((s[s.length - 1][0] - s[0][0]) / 1000);
    }
    return this.simTime / Math.max((performance.now() - this.t0) / 1000, 1e-3);
  }

  /**
   * Preenche `out` com as posições (x,y,z de cada ponto) no instante t, interpolando linearmente os quadros
   * vizinhos; se t passar do que já foi simulado, usa o último quadro.
   */
  positionsAt(t, out) {
    const n = this.times.length;
    if (n === 0) return false;
    if (n === 1 || t <= 0) { out.set(this.frames[0]); return true; }
    const fps = this.header?.fps ?? 30;
    let k = Math.min(Math.floor(t * fps), n - 2);
    k = Math.max(k, 0);
    const a = this.frames[k], b = this.frames[k + 1];
    const u = Math.min(Math.max((t - this.times[k]) / (this.times[k + 1] - this.times[k]), 0), 1);
    for (let i = 0; i < out.length; i++) out[i] = a[i] + (b[i] - a[i]) * u;
    return true;
  }

  terminate() { this.worker.terminate(); }
}
