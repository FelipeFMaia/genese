// =============================================================================
// miniatura.js — Retratos pequenos (PNG) de corpos de criaturas, desenhados fora da tela
// -----------------------------------------------------------------------------
// Dado o cabeçalho de uma simulação (voxels, pontos) e as posições dos pontos num instante, gera um retrato
// do corpo (a mesma pele de gelatina do visualizador, num fundo transparente, com uma sombra suave no chão)
// e o devolve como dataURL. Usa UM renderer pequeno, separado do palco principal, que é liberado em dispose().
// Serve à linha do tempo da abertura (um retrato por recordista), e pode servir a um futuro mosaico do zoológico.
// =============================================================================
import * as THREE from 'three';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { CreatureView } from './creature_view.js';

export class Miniaturas {
  constructor(size = 256) {
    this.size = size;
    this.renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true, preserveDrawingBuffer: true });
    this.renderer.setSize(size, size, false);
    this.renderer.setPixelRatio(1);
    this.renderer.setClearColor(0x000000, 0);
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.1;
    this.scene = new THREE.Scene();
    const pmrem = new THREE.PMREMGenerator(this.renderer);
    this.scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;
    this.scene.environmentIntensity = 0.55;
    this.scene.add(new THREE.HemisphereLight('#9fb7ff', '#10131f', 0.5));
    const key = new THREE.DirectionalLight('#fff4e8', 2.6);
    key.position.set(3, 5, 4);
    this.scene.add(key);
    const rim = new THREE.DirectionalLight('#5fe3d0', 1.6);
    rim.position.set(-4, 2.5, -3);
    this.scene.add(rim);
    this.camera = new THREE.PerspectiveCamera(30, 1, 0.05, 50);

    // Sombra no chão: um disco com gradiente radial (sem mapa de sombras, que seria exagero para um retrato).
    const c = document.createElement('canvas');
    c.width = c.height = 128;
    const g = c.getContext('2d');
    const grad = g.createRadialGradient(64, 64, 0, 64, 64, 64);
    grad.addColorStop(0, 'rgba(0,0,0,0.65)');
    grad.addColorStop(1, 'rgba(0,0,0,0)');
    g.fillStyle = grad;
    g.fillRect(0, 0, 128, 128);
    this.shadow = new THREE.Mesh(new THREE.PlaneGeometry(1, 1), new THREE.MeshBasicMaterial({ map: new THREE.CanvasTexture(c), transparent: true, depthWrite: false }));
    this.shadow.rotation.x = -Math.PI / 2;
    this.scene.add(this.shadow);
  }

  /**
   * Retrato do corpo com as posições `positions` (Float32Array de x,y,z por ponto) no instante t.
   * @returns {string} dataURL PNG
   */
  retrato(header, positions, t = 0.6) {
    const view = new CreatureView(header, { levels: 2, jelly: false });
    view.raw.set(positions);
    view.refresh(t);
    this.scene.add(view.mesh);

    // Enquadramento: caixa envolvente dos pontos; câmera em 3/4, a uma distância que cabe o corpo.
    const box = new THREE.Box3();
    const p = new THREE.Vector3();
    for (let i = 0; i < positions.length; i += 3) box.expandByPoint(p.set(positions[i], positions[i + 1], positions[i + 2]));
    const c = box.getCenter(new THREE.Vector3());
    const r = box.getSize(new THREE.Vector3()).length() / 2;
    const d = r / Math.tan((this.camera.fov * Math.PI) / 360) * 1.05;
    this.camera.position.set(c.x + d * 0.62, c.y + d * 0.42, c.z + d * 0.78);
    this.camera.lookAt(c);
    this.shadow.position.set(c.x, box.min.y + 0.003, c.z);
    this.shadow.scale.set(r * 2.6, r * 2.6, 1);

    this.renderer.render(this.scene, this.camera);
    const url = this.renderer.domElement.toDataURL('image/png');
    this.scene.remove(view.mesh);
    view.dispose();
    return url;
  }

  dispose() {
    this.renderer.dispose();
    this.renderer.forceContextLoss();
  }
}
